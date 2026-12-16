// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/VolumeSource.h"

#include <QList>
#include <QString>

// Scriptable VolumeSource for tests (ADR-006): the test sets the mounted volumes; changed() is emitted whenever the
// list actually changes, like LinuxVolumeSource does.
//
//     FakeVolumeSource volumes;
//     volumes.mount(FakeVolumeSource::volume("1111-AAAA", "/media/u/Arsiv", "Arsiv"));   // emits changed()
//     volumes.unmount("/media/u/Arsiv");                                                  // emits changed()
class FakeVolumeSource final : public VolumeSource
{
    Q_OBJECT

public:
    using VolumeSource::VolumeSource;

    [[nodiscard]] QList<MountedVolume> volumes() const override { return m_volumes; }

    [[nodiscard]] bool isTemporaryLocation(const QString &absPath) const override;

    // `absPath` and everything below it is on a file system that does not last ("" = nothing is; T-050).
    void setTemporaryPath(const QString &absPath) { m_temporaryPath = absPath; }

    // Replaces the whole list; emits changed() if it differs.
    void setVolumes(const QList<MountedVolume> &volumes);
    // Appends a mount (on top of any earlier mount on the same mount point); emits changed().
    void mount(const MountedVolume &volume);
    // Removes the topmost mount on `mountPoint`; emits changed() if there was one. Returns whether one was removed.
    bool unmount(const QString &mountPoint);
    // Removes every mount; emits changed() if there was one.
    void clear();

    // A block device file system: devNum is derived from the UUID unless given (same UUID = same device).
    [[nodiscard]] static MountedVolume volume(const QString &uuid, const QString &mountPoint, const QString &label = {},
                                              const QString &fsRoot = QStringLiteral("/"), quint64 devNum = 0);
    // A network share (no UUID).
    [[nodiscard]] static MountedVolume share(const QString &source, const QString &mountPoint,
                                             const QString &fsType = QStringLiteral("nfs4"));

private:
    QList<MountedVolume> m_volumes;
    QString m_temporaryPath;
};
