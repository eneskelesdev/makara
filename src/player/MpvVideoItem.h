// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "PlayerEngine.h"

#include <MpvAbstractItem>

#include <atomic>
#include <memory>

class MpvEngine;

// The video picture in QML (registered as `VideoSurface` in the Makara module, qml/registration). Owns an MpvEngine
// bound to MpvQt's controller; startup options (ADR-002, hwdec from HwdecConfig::effective()) are applied in the
// constructor, before any load.
//
//     VideoSurface { id: video; anchors.fill: parent }   // video.engine is the PlayerEngine
class MpvVideoItem : public MpvAbstractItem
{
    Q_OBJECT
    Q_PROPERTY(PlayerEngine *engine READ engine CONSTANT FINAL)

public:
    explicit MpvVideoItem(QQuickItem *parent = nullptr);
    ~MpvVideoItem() override;

    [[nodiscard]] PlayerEngine *engine() const;
    [[nodiscard]] MpvEngine *mpvEngine() const;

    // Render thread, GL context current: also reads GL_RENDERER / GL_VENDOR once for the diagnostics.
    Renderer *createRenderer() const override;

private:
    // Destroyed before ~MpvAbstractItem tears the controller down (MpvEngine holds a libmpv client of the core).
    std::unique_ptr<MpvEngine> m_engine;
    mutable std::atomic_bool m_glInfoRead{false};
};
