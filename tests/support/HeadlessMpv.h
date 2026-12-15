// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "player/MpvEngine.h"

#include <MpvController>

#include <QMetaObject>
#include <QThread>

#include <memory>

#include <mpv/client.h>

// Real libmpv without a screen or sound card for integration tests (vo=null, ao=null; header only, link
// makara_services).
// MpvController on a worker thread (as MpvAbstractItem sets it up) + an MpvEngine bound to it.
class HeadlessMpv
{
public:
    HeadlessMpv()
    {
        m_controller = new MpvController;
        m_controller->moveToThread(&m_thread);
        m_thread.start();
        QMetaObject::invokeMethod(m_controller, &MpvController::init, Qt::BlockingQueuedConnection);
        m_engine = std::make_unique<MpvEngine>(m_controller);

        auto options = MpvEngine::startupOptions(QStringLiteral("no"));
        options.append({QStringLiteral("vo"), QStringLiteral("null")});
        options.append({QStringLiteral("ao"), QStringLiteral("null")});
        m_optionsApplied = m_engine->applyOptions(options);
    }

    // Same teardown order as ~MpvAbstractItem (MpvQt 1.1): engine first (it holds a libmpv client of the core), stop
    // the controller's wakeups, stop its thread, then terminate the core.
    ~HeadlessMpv()
    {
        m_engine.reset();
        mpv_handle *mpv = m_controller->mpv();
        mpv_set_wakeup_callback(mpv, nullptr, nullptr);
        m_thread.quit();
        m_thread.wait();
        mpv_terminate_destroy(mpv);
        // MpvController has no out-of-line destructor in its public header (unique_ptr to a private class), so delete
        // it through QObject's virtual destructor. Its thread has finished.
        delete static_cast<QObject *>(m_controller);
    }

    HeadlessMpv(const HeadlessMpv &) = delete;
    HeadlessMpv &operator=(const HeadlessMpv &) = delete;

    [[nodiscard]] MpvEngine &engine() const { return *m_engine; }
    [[nodiscard]] bool optionsApplied() const { return m_optionsApplied; }

private:
    QThread m_thread;
    MpvController *m_controller = nullptr;
    std::unique_ptr<MpvEngine> m_engine;
    bool m_optionsApplied = false;
};
