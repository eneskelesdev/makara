// SPDX-License-Identifier: GPL-3.0-or-later
#include "MpvVideoItem.h"

#include "HwdecConfig.h"
#include "MpvEngine.h"

#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQmlEngine>

namespace {

QString glString(QOpenGLFunctions *functions, GLenum name)
{
    const auto *value = reinterpret_cast<const char *>(functions->glGetString(name));
    return value != nullptr ? QString::fromLatin1(value) : QString();
}

} // namespace

MpvVideoItem::MpvVideoItem(QQuickItem *parent)
    : MpvAbstractItem(parent)
    , m_engine(std::make_unique<MpvEngine>(mpvController()))
{
    QQmlEngine::setObjectOwnership(m_engine.get(), QQmlEngine::CppOwnership);
    // MpvQt emits `ready` once its render context exists (see MpvEngine::setRenderReady).
    m_engine->setRenderReady(false);
    connect(this, &MpvAbstractItem::ready, m_engine.get(), [engine = m_engine.get()] { engine->setRenderReady(true); });
    m_engine->applyOptions(MpvEngine::startupOptions(HwdecConfig::effective()));
}

MpvVideoItem::~MpvVideoItem() = default;

PlayerEngine *MpvVideoItem::engine() const
{
    return m_engine.get();
}

MpvEngine *MpvVideoItem::mpvEngine() const
{
    return m_engine.get();
}

QQuickFramebufferObject::Renderer *MpvVideoItem::createRenderer() const
{
    Renderer *mpvRenderer = MpvAbstractItem::createRenderer();
    QOpenGLContext *context = QOpenGLContext::currentContext();
    if (context != nullptr && !m_glInfoRead.exchange(true)) {
        QOpenGLFunctions *functions = context->functions();
        const QString glRenderer = glString(functions, GL_RENDERER);
        const QString glVendor = glString(functions, GL_VENDOR);
        // Back to the engine's (GUI) thread; Qt drops the call if the engine (the context object) is gone by then.
        MpvEngine *engine = m_engine.get();
        QMetaObject::invokeMethod(
            engine, [engine, glRenderer, glVendor] { engine->setGlInfo(glRenderer, glVendor); }, Qt::QueuedConnection);
    }
    return mpvRenderer;
}
