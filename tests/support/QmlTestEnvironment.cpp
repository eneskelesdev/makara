// SPDX-License-Identifier: GPL-3.0-or-later
#include "QmlTestEnvironment.h"

#include "AppContext.h"
#include "Clock.h"
#include "FakeTmdbServer.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "TestAppContext.h"
#include "library/FolderService.h"
#include "library/TmdbKeyProvider.h"
#include "repositories/MediaFileRepository.h"
#include "ui/TmdbSettingsViewModel.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

#include <unistd.h>

QmlTestEnvironment::QmlTestEnvironment(TestAppContext &context, QObject *parent)
    : QObject(parent)
    , m_context(context)
{
    const QString root = context.dataDir().path() + QStringLiteral("/fs");
    QDir().mkpath(root);
    m_root = QFileInfo(root).canonicalFilePath();
    connect(&context.appContext().tmdbKeys(), &TmdbKeyProvider::keyBecameValid, this, [this] { ++m_keyBecameValid; });
}

QString QmlTestEnvironment::path(const QString &relative) const
{
    return QDir::cleanPath(m_root + QLatin1Char('/') + relative);
}

QString QmlTestEnvironment::makeDir(const QString &relative) const
{
    const QString dir = path(relative);
    QDir().mkpath(dir);
    return QFileInfo(dir).canonicalFilePath();
}

QString QmlTestEnvironment::makeFile(const QString &relative) const
{
    const QString file = path(relative);
    QDir().mkpath(QFileInfo(file).absolutePath());
    QFile out(file);
    if (out.open(QIODevice::WriteOnly)) {
        out.write("x");
    }
    return file;
}

QStringList QmlTestEnvironment::listTree(const QString &absPath) const
{
    QStringList entries;
    QDirIterator it(absPath, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    const QDir base(absPath);
    while (it.hasNext()) {
        entries.append(base.relativeFilePath(it.next()));
    }
    entries.sort();
    return entries;
}

bool QmlTestEnvironment::setReadable(const QString &absPath, bool readable) const
{
    const QFileDevice::Permissions all = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
                                         QFileDevice::ReadGroup | QFileDevice::ExeGroup | QFileDevice::ReadOther |
                                         QFileDevice::ExeOther;
    return QFile::setPermissions(absPath, readable ? all : QFileDevice::Permissions());
}

bool QmlTestEnvironment::ignoresPermissions() const
{
    return ::geteuid() == 0;
}

void QmlTestEnvironment::mount(const QString &uuid, const QString &mountPoint, const QString &label) const
{
    m_context.volumes().mount(FakeVolumeSource::volume(uuid, mountPoint, label));
}

bool QmlTestEnvironment::unmount(const QString &mountPoint) const
{
    return m_context.volumes().unmount(mountPoint);
}

void QmlTestEnvironment::clearVolumes() const
{
    m_context.volumes().clear();
}

bool QmlTestEnvironment::addMediaFiles(qint64 folderId, int count) const
{
    QList<ScannedFile> files;
    for (int i = 0; i < count; ++i) {
        ScannedFile file;
        file.relPath = QStringLiteral("film-%1.mkv").arg(i);
        files.append(file);
    }
    const bool done = MediaFileRepository(m_context.appContext().database(), SystemClock::instance())
                          .upsertBatch(folderId, files)
                          .has_value();
    m_context.appContext().folders().refresh();
    return done;
}

void QmlTestEnvironment::clearLibrary() const
{
    FolderService &folders = m_context.appContext().folders();
    for (const FolderInfo &folder : folders.folders()) {
        (void)folders.removeFolder(folder.id);
    }
}

void QmlTestEnvironment::setTmdbKeys(const QString &stored, const QString &environment) const
{
    InMemorySecretStore &secrets = m_context.secrets();
    secrets.setFailing(false);
    secrets.setStorage(SecretStore::Storage::Memory);
    QHash<QString, QString> values;
    if (!stored.isEmpty()) {
        values.insert(SecretStore::kTmdbApiKey.toString(), stored);
    }
    secrets.setValues(values);
    TmdbKeyProvider &keys = m_context.appContext().tmdbKeys();
    keys.setEnvironmentKey(environment);
    keys.load();
    m_context.appContext().tmdbSettings().resetState();
}

bool QmlTestEnvironment::storedTmdbKeyIs(const QString &key) const
{
    return m_context.secrets().values().value(SecretStore::kTmdbApiKey.toString()) == key;
}

bool QmlTestEnvironment::hasStoredTmdbKey() const
{
    return m_context.secrets().values().contains(SecretStore::kTmdbApiKey.toString());
}

void QmlTestEnvironment::setKeychainAvailable(bool available) const
{
    m_context.secrets().setStorage(available ? SecretStore::Storage::Memory : SecretStore::Storage::File);
}

void QmlTestEnvironment::setSecretStoreFailing(bool failing) const
{
    m_context.secrets().setFailing(failing);
}

void QmlTestEnvironment::setTmdbServerMode(const QString &mode) const
{
    FakeTmdbServer *server = m_context.tmdbServer();
    if (!server) {
        return;
    }
    if (mode == QLatin1String("invalidKey")) {
        server->setMode(FakeTmdbServer::Mode::InvalidKey);
    } else if (mode == QLatin1String("slow")) {
        server->setMode(FakeTmdbServer::Mode::Slow);
    } else {
        server->setMode(FakeTmdbServer::Mode::Normal);
    }
}

bool QmlTestEnvironment::setTmdbOnline(bool online) const
{
    return m_context.setTmdbOnline(online);
}
