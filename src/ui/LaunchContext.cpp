// SPDX-License-Identifier: GPL-3.0-or-later
#include "LaunchContext.h"

#include "player/PlayerEngine.h"

#include <QFileInfo>

#include <utility>

namespace {

LaunchContext *s_current = nullptr;

} // namespace

LaunchContext::LaunchContext(QString initialFile, QObject *parent)
    : QObject(parent)
    , m_initialFile(std::move(initialFile))
{}

LaunchContext::~LaunchContext()
{
    if (s_current == this) {
        s_current = nullptr;
    }
}

QString LaunchContext::initialFile() const
{
    return m_initialFile;
}

QString LaunchContext::localFile(const QUrl &url)
{
    return url.isLocalFile() ? url.toLocalFile() : QString();
}

QUrl LaunchContext::folderUrl(const QString &filePath)
{
    return QUrl::fromLocalFile(QFileInfo(filePath).absolutePath());
}

void LaunchContext::attachPlayer(PlayerEngine *engine)
{
    if (engine != nullptr) {
        emit playerAttached(engine);
    }
}

LaunchContext *LaunchContext::current()
{
    return s_current;
}

void LaunchContext::setCurrent(LaunchContext *context)
{
    s_current = context;
}
