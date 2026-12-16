// SPDX-License-Identifier: GPL-3.0-or-later
#include "LinuxVolumeSource.h"

#include "VolumeLog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSocketNotifier>

#include <cerrno>
#include <fcntl.h>
#include <libudev.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

namespace {

constexpr qsizetype kReadChunk = 64 * 1024;

QString udevProperty(udev_device *device, const char *name)
{
    const char *value = udev_device_get_property_value(device, name);
    return value != nullptr ? QString::fromUtf8(value) : QString();
}

bool blockDeviceNumber(const QString &path, quint64 &devNum)
{
    struct stat info{};
    if (::stat(QFile::encodeName(path).constData(), &info) != 0 || !S_ISBLK(info.st_mode)) {
        return false;
    }
    devNum = info.st_rdev;
    return true;
}

QString describe(const MountedVolume &volume)
{
    return QStringLiteral("%1 (%2, %3, uuid=%4, label=\"%5\")")
        .arg(volume.mountPoint, volume.fsType, volume.device, volume.uuid.isEmpty() ? QStringLiteral("-") : volume.uuid,
             volume.label);
}

} // namespace

LinuxVolumeSource::LinuxVolumeSource(QObject *parent)
    : LinuxVolumeSource(Options{}, parent)
{}

LinuxVolumeSource::LinuxVolumeSource(Options options, QObject *parent)
    : VolumeSource(parent)
    , m_options(std::move(options))
{
    if (m_options.useUdev && !m_options.identify) {
        m_udev = udev_new();
        if (m_udev == nullptr) {
            qCWarning(lcVolume) << "libudev is not available; disk UUIDs come from /dev/disk/by-uuid";
        }
    }

    m_fd = ::open(QFile::encodeName(m_options.mountInfoPath).constData(), O_RDONLY | O_CLOEXEC);
    if (m_fd >= 0) {
        // The kernel flags the open mount table with POLLPRI (and POLLERR) whenever the mount table changes.
        m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Exception, this);
        connect(m_notifier, &QSocketNotifier::activated, this, &LinuxVolumeSource::onMountTableEvent);
    } else {
        qCWarning(lcVolume) << "cannot open" << m_options.mountInfoPath << "-" << qt_error_string(errno)
                            << "; relying on periodic re-reads";
    }

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(m_options.debounce);
    connect(&m_debounce, &QTimer::timeout, this, [this] {
        refresh();
        if (m_notifier != nullptr) {
            m_notifier->setEnabled(true);
        }
    });
    m_poll.setInterval(m_options.pollInterval);
    connect(&m_poll, &QTimer::timeout, this, &LinuxVolumeSource::refresh);

    // First list without a signal: nobody can be connected yet.
    QByteArray table;
    if (readMountTable(table)) {
        m_lastTable = table;
        m_volumes = buildVolumes(table);
        for (const MountedVolume &volume : std::as_const(m_volumes)) {
            qCDebug(lcVolume).noquote() << "volume:" << describe(volume);
        }
    }
    if (m_options.pollInterval.count() > 0) {
        m_poll.start();
    }
}

LinuxVolumeSource::~LinuxVolumeSource()
{
    delete m_notifier;
    m_notifier = nullptr;
    if (m_fd >= 0) {
        ::close(m_fd);
    }
    if (m_udev != nullptr) {
        udev_unref(m_udev);
    }
}

QList<MountedVolume> LinuxVolumeSource::volumes() const
{
    return m_volumes;
}

bool LinuxVolumeSource::isTemporaryLocation(const QString &absPath) const
{
    return MountInfoParser::isTemporaryLocation(absPath, MountInfoParser::parse(QString::fromUtf8(m_lastTable)));
}

bool LinuxVolumeSource::isWatching() const
{
    return m_notifier != nullptr;
}

void LinuxVolumeSource::onMountTableEvent()
{
    // Quiet until the debounced re-read (a kernel that keeps the event pending until a read would otherwise spin).
    m_notifier->setEnabled(false);
    qCDebug(lcVolume) << "mount table event";
    scheduleRefresh();
}

void LinuxVolumeSource::scheduleRefresh()
{
    if (!m_debounce.isActive()) {
        m_debounce.start();
    }
}

bool LinuxVolumeSource::readMountTable(QByteArray &out) const
{
    out.clear();
    if (m_fd < 0) {
        QFile file(m_options.mountInfoPath);
        if (!file.open(QIODevice::ReadOnly)) {
            return false;
        }
        out = file.readAll();
        return true;
    }
    if (::lseek(m_fd, 0, SEEK_SET) < 0) {
        return false;
    }
    QByteArray chunk(kReadChunk, Qt::Uninitialized);
    for (;;) {
        const ssize_t got = ::read(m_fd, chunk.data(), chunk.size());
        if (got < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (got == 0) {
            return true;
        }
        out.append(chunk.constData(), got);
    }
}

void LinuxVolumeSource::refresh()
{
    QByteArray table;
    if (!readMountTable(table)) {
        if (!m_readFailureLogged) {
            qCWarning(lcVolume) << "cannot read" << m_options.mountInfoPath << "-" << qt_error_string(errno);
            m_readFailureLogged = true;
        }
        return; // keep the last known list
    }
    m_readFailureLogged = false;
    if (table == m_lastTable) {
        return;
    }
    m_lastTable = table;

    const QList<MountedVolume> volumes = buildVolumes(table);
    if (volumes == m_volumes) {
        return;
    }

    for (const MountedVolume &volume : std::as_const(m_volumes)) {
        if (!volumes.contains(volume)) {
            qCDebug(lcVolume).noquote() << "volume gone:" << describe(volume);
        }
    }
    for (const MountedVolume &volume : std::as_const(volumes)) {
        if (!m_volumes.contains(volume)) {
            qCDebug(lcVolume).noquote() << "volume mounted:" << describe(volume);
        }
    }
    m_volumes = volumes;
    emit changed();
}

QList<MountedVolume> LinuxVolumeSource::buildVolumes(const QByteArray &table) const
{
    QList<MountedVolume> volumes;
    const QList<MountInfoEntry> entries = MountInfoParser::userMounts(MountInfoParser::parse(QString::fromUtf8(table)));
    for (const MountInfoEntry &entry : entries) {
        volumes.append(m_options.identify ? m_options.identify(entry) : identifyDevice(entry));
    }
    return volumes;
}

MountedVolume LinuxVolumeSource::identifyDevice(const MountInfoEntry &entry) const
{
    MountedVolume volume;
    volume.mountPoint = entry.mountPoint;
    volume.fsRoot = entry.root;
    volume.device = entry.source;
    volume.fsType = entry.fsType;
    volume.devNum = makedev(entry.major, entry.minor);

    if (MountInfoParser::isNetworkFsType(entry.fsType) || !entry.source.startsWith(QLatin1String("/dev/"))) {
        return volume; // recognised by path
    }
    quint64 devNum = 0;
    if (!blockDeviceNumber(entry.source, devNum)) {
        return volume;
    }
    volume.devNum = devNum;

    if (m_udev != nullptr) {
        udev_device *device = udev_device_new_from_devnum(m_udev, 'b', static_cast<dev_t>(devNum));
        if (device != nullptr) {
            volume.uuid = udevProperty(device, "ID_FS_UUID");
            // ID_FS_LABEL replaces spaces and other "unsafe" characters with '_'; the _ENC form keeps them escaped.
            const QString encodedLabel = udevProperty(device, "ID_FS_LABEL_ENC");
            volume.label =
                encodedLabel.isEmpty() ? udevProperty(device, "ID_FS_LABEL") : decodeUdevString(encodedLabel);
            udev_device_unref(device);
        }
    }
    if (volume.uuid.isEmpty()) {
        volume.uuid = findSymlinkName(m_options.byUuidDir, devNum);
    }
    if (volume.label.isEmpty()) {
        volume.label = decodeUdevString(findSymlinkName(m_options.byLabelDir, devNum));
    }
    return volume;
}

QString LinuxVolumeSource::findSymlinkName(const QString &dir, quint64 devNum) const
{
    const QFileInfoList links = QDir(dir).entryInfoList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot);
    for (const QFileInfo &link : links) {
        quint64 target = 0;
        if (blockDeviceNumber(link.absoluteFilePath(), target) && target == devNum) {
            return link.fileName();
        }
    }
    return {};
}

QString LinuxVolumeSource::decodeUdevString(const QString &encoded)
{
    if (!encoded.contains(QLatin1String("\\x"))) {
        return encoded;
    }
    const QByteArray in = encoded.toUtf8();
    QByteArray out;
    out.reserve(in.size());
    for (qsizetype i = 0; i < in.size(); ++i) {
        if (in[i] == '\\' && i + 3 < in.size() && in[i + 1] == 'x') {
            bool ok = false;
            const int value = in.mid(i + 2, 2).toInt(&ok, 16);
            if (ok) {
                out.append(static_cast<char>(value));
                i += 3;
                continue;
            }
        }
        out.append(in[i]);
    }
    return QString::fromUtf8(out);
}
