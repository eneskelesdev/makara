// SPDX-License-Identifier: GPL-3.0-or-later
#include "FakeVolumeSource.h"

#include <QHash>

bool FakeVolumeSource::isTemporaryLocation(const QString &absPath) const
{
    return !m_temporaryPath.isEmpty() &&
           (absPath == m_temporaryPath || absPath.startsWith(m_temporaryPath + QLatin1Char('/')));
}

void FakeVolumeSource::setVolumes(const QList<MountedVolume> &volumes)
{
    if (volumes == m_volumes) {
        return;
    }
    m_volumes = volumes;
    emit changed();
}

void FakeVolumeSource::mount(const MountedVolume &volume)
{
    m_volumes.append(volume);
    emit changed();
}

bool FakeVolumeSource::unmount(const QString &mountPoint)
{
    for (qsizetype i = m_volumes.size() - 1; i >= 0; --i) {
        if (m_volumes[i].mountPoint == mountPoint) {
            m_volumes.removeAt(i);
            emit changed();
            return true;
        }
    }
    return false;
}

void FakeVolumeSource::clear()
{
    setVolumes({});
}

MountedVolume FakeVolumeSource::volume(const QString &uuid, const QString &mountPoint, const QString &label,
                                       const QString &fsRoot, quint64 devNum)
{
    MountedVolume v;
    v.uuid = uuid;
    v.label = label;
    v.mountPoint = mountPoint;
    v.fsRoot = fsRoot;
    v.fsType = QStringLiteral("ext4");
    // 8:NN-like fake numbers; never 0 (0 means "unknown" to FolderLocator).
    v.devNum = devNum != 0 ? devNum : (qHash(uuid) | 0x800U);
    v.device = QStringLiteral("/dev/fake%1").arg(v.devNum);
    return v;
}

MountedVolume FakeVolumeSource::share(const QString &source, const QString &mountPoint, const QString &fsType)
{
    MountedVolume v;
    v.mountPoint = mountPoint;
    v.fsRoot = QStringLiteral("/");
    v.device = source;
    v.fsType = fsType;
    v.devNum = qHash(source) | 0x1000U;
    return v;
}
