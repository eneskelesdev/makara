// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>

#include <optional>

// Keeps the screen on and the system awake while a video plays (US-009). inhibit() and release() may be called in any
// order and repeatedly; only the last one counts. Tests use tests/support/FakeSleepInhibitor.
class SleepInhibitor
{
public:
    SleepInhibitor() = default;
    virtual ~SleepInhibitor() = default;
    SleepInhibitor(const SleepInhibitor &) = delete;
    SleepInhibitor &operator=(const SleepInhibitor &) = delete;

    virtual void inhibit() = 0;
    virtual void release() = 0;
};

// Session bus: the XDG desktop portal's Inhibit (suspend + idle); without a portal, org.freedesktop.ScreenSaver. All
// calls are asynchronous; a session without either only logs. The bus drops the inhibition if the process dies.
class DBusSleepInhibitor final : public QObject, public SleepInhibitor
{
    Q_OBJECT

public:
    explicit DBusSleepInhibitor(QObject *parent = nullptr);
    ~DBusSleepInhibitor() override;

    void inhibit() override;
    void release() override;

private:
    void requestFromPortal();
    void requestFromScreenSaver();
    void answered();

    bool m_wanted = false;
    bool m_pending = false;            // a request is on its way
    QString m_portalRequest;           // object path of the granted portal request
    std::optional<uint> m_screenSaver; // cookie of the granted ScreenSaver inhibition
};
