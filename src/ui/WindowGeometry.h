// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WindowGeometryPolicy.h"

#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QVariantMap>

class QWindow;

// Persists the main window's size, position and maximized state in the settings file (ADR-003, group "window") and
// restores them at start-up (NFR-14: never below the window's minimum size, 1024x640).
//
// QML (singleton `WindowGeometry`, qml/registration/UiRegistration.h):
//     Window { Component.onCompleted: { WindowGeometry.restore(root); root.visible = true; } }
//
// restore() applies the stored state before the window is shown and then follows the window: its normal (not
// maximized / full-screen) geometry is recorded on every change and written when the window is hidden (closed).
// Full screen is never stored; the maximized flag is the state the window had before going full screen.
class WindowGeometry : public QObject
{
    Q_OBJECT

public:
    // First start (nothing stored): the "intermediate" size of the design (docs/03-design.md), fitted to the screen.
    static constexpr QSize kDefaultSize{1440, 900};

    explicit WindowGeometry(QString settingsFile, QObject *parent = nullptr);
    ~WindowGeometry() override;

    WindowGeometry(const WindowGeometry &) = delete;
    WindowGeometry &operator=(const WindowGeometry &) = delete;

    // Raw stored state (invalid size if none).
    [[nodiscard]] WindowGeometryState load() const;
    void store(const WindowGeometryState &state) const;

    // Applies the stored state to `window` (fitted to its minimum size and screen) and starts following it.
    Q_INVOKABLE void restore(QWindow *window);
    // Writes the followed window's last normal geometry and maximized flag.
    Q_INVOKABLE void save();

    // Stored values, for QML tests and diagnostics: {width, height, x, y, hasPosition, maximized}.
    Q_INVOKABLE QVariantMap stored() const;

private:
    void track(QWindow *window);
    void record();

    QString m_settingsFile;
    QPointer<QWindow> m_window;
    WindowGeometryState m_current;
    QTimer m_recordTimer;
};
