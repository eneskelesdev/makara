// SPDX-License-Identifier: GPL-3.0-or-later
#include "WindowGeometry.h"

#include "UiLog.h"

#include <QScreen>
#include <QSettings>
#include <QVariantMap>
#include <QWindow>

#include <utility>

namespace {

const QString kWidth = QStringLiteral("window/width");
const QString kHeight = QStringLiteral("window/height");
const QString kX = QStringLiteral("window/x");
const QString kY = QStringLiteral("window/y");
const QString kMaximized = QStringLiteral("window/maximized");

} // namespace

WindowGeometry::WindowGeometry(QString settingsFile, QObject *parent)
    : QObject(parent)
    , m_settingsFile(std::move(settingsFile))
{
    // Geometry and state changes arrive in either order (e.g. a resize just before "maximized"); the normal geometry
    // is recorded once the window has settled.
    m_recordTimer.setSingleShot(true);
    m_recordTimer.setInterval(0);
    connect(&m_recordTimer, &QTimer::timeout, this, &WindowGeometry::record);
}

WindowGeometry::~WindowGeometry() = default;

WindowGeometryState WindowGeometry::load() const
{
    const QSettings settings(m_settingsFile, QSettings::IniFormat);
    WindowGeometryState state;
    const int width = settings.value(kWidth, 0).toInt();
    const int height = settings.value(kHeight, 0).toInt();
    if (width > 0 && height > 0) {
        state.size = QSize(width, height);
    }
    if (settings.contains(kX) && settings.contains(kY)) {
        state.position = QPoint(settings.value(kX).toInt(), settings.value(kY).toInt());
    }
    state.maximized = settings.value(kMaximized, false).toBool();
    return state;
}

void WindowGeometry::store(const WindowGeometryState &state) const
{
    QSettings settings(m_settingsFile, QSettings::IniFormat);
    if (state.size.isValid()) {
        settings.setValue(kWidth, state.size.width());
        settings.setValue(kHeight, state.size.height());
    }
    if (state.position) {
        settings.setValue(kX, state.position->x());
        settings.setValue(kY, state.position->y());
    } else {
        settings.remove(kX);
        settings.remove(kY);
    }
    settings.setValue(kMaximized, state.maximized);
    settings.sync();
}

void WindowGeometry::restore(QWindow *window)
{
    if (window == nullptr) {
        return;
    }
    const QScreen *screen = window->screen();
    const QRect available = screen != nullptr ? screen->availableGeometry() : QRect();
    const WindowGeometryState state = fitWindowGeometry(load(), window->minimumSize(), kDefaultSize, available);

    window->resize(state.size);
    if (state.position) {
        window->setPosition(*state.position);
    }
    if (state.maximized) {
        window->setWindowStates(Qt::WindowMaximized);
    }
    qCInfo(lcUi) << "window geometry restored:" << state.size << (state.maximized ? "maximized" : "");
    m_current = state;
    track(window);
}

void WindowGeometry::track(QWindow *window)
{
    if (m_window != nullptr) {
        disconnect(m_window, nullptr, this, nullptr);
    }
    m_window = window;
    auto schedule = [this] { m_recordTimer.start(); };
    connect(window, &QWindow::widthChanged, this, schedule);
    connect(window, &QWindow::heightChanged, this, schedule);
    connect(window, &QWindow::xChanged, this, schedule);
    connect(window, &QWindow::yChanged, this, schedule);
    connect(window, &QWindow::windowStateChanged, this, schedule);
    connect(window, &QWindow::visibleChanged, this, [this](bool visible) {
        if (!visible) {
            save();
        }
    });
}

void WindowGeometry::record()
{
    if (m_window == nullptr) {
        return;
    }
    const Qt::WindowStates states = m_window->windowStates();
    if (states & (Qt::WindowFullScreen | Qt::WindowMinimized)) {
        return; // keep the state from before full screen / minimizing
    }
    m_current.maximized = (states & Qt::WindowMaximized) != 0;
    if (!m_current.maximized) {
        m_current.size = m_window->size();
        m_current.position = m_window->position();
    }
}

void WindowGeometry::save()
{
    if (m_window == nullptr) {
        return;
    }
    m_recordTimer.stop();
    record();
    store(m_current);
}

QVariantMap WindowGeometry::stored() const
{
    const WindowGeometryState state = load();
    return {
        {QStringLiteral("width"), state.size.width()},
        {QStringLiteral("height"), state.size.height()},
        {QStringLiteral("x"), state.position ? state.position->x() : 0},
        {QStringLiteral("y"), state.position ? state.position->y() : 0},
        {QStringLiteral("hasPosition"), state.position.has_value()},
        {QStringLiteral("maximized"), state.maximized},
    };
}
