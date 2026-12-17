// SPDX-License-Identifier: GPL-3.0-or-later
#include "QmlTestEnvironment.h"

#include "AppContext.h"
#include "Clock.h"
#include "Database.h"
#include "FakeOpenSubtitlesServer.h"
#include "FakeTmdbServer.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TestAppContext.h"
#include "library/FolderService.h"
#include "library/OpenSubtitlesAccountService.h"
#include "library/TmdbKeyProvider.h"
#include "net/ImageCache.h"
#include "repositories/MediaFileRepository.h"
#include "ui/BrowseViewModel.h"
#include "ui/DetailsViewModel.h"
#include "ui/HomeViewModel.h"
#include "ui/SubtitleSettingsViewModel.h"
#include "ui/TmdbSettingsViewModel.h"
#include "ui/UnmatchedModel.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QMimeData>
#include <QQuickWindow>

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

QString QmlTestEnvironment::makeFile(const QString &relative, qint64 size) const
{
    const QString file = path(relative);
    QDir().mkpath(QFileInfo(file).absolutePath());
    QFile out(file);
    if (out.open(QIODevice::WriteOnly)) {
        out.write(QByteArray(size, 'x'));
    }
    return file;
}

bool QmlTestEnvironment::drop(QQuickItem *item, const QList<QUrl> &files) const
{
    QMimeData data;
    data.setUrls(files);
    const QPointF at = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
    QDragEnterEvent enter(at.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(item->window(), &enter);
    if (!enter.isAccepted()) {
        QDragLeaveEvent leave;
        QCoreApplication::sendEvent(item->window(), &leave);
        return false;
    }
    QDropEvent dropped(at, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(item->window(), &dropped);
    return dropped.isAccepted();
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

void QmlTestEnvironment::mountClone(const QString &uuid, const QString &mountPoint, const QString &label) const
{
    MountedVolume clone = FakeVolumeSource::volume(uuid, mountPoint, label);
    ++clone.devNum;
    m_context.volumes().mount(clone);
}

void QmlTestEnvironment::setTemporaryPath(const QString &absPath) const
{
    m_context.volumes().setTemporaryPath(absPath);
}

void QmlTestEnvironment::setFileMissing(const QString &absPath, bool missing) const
{
    if (missing) {
        m_context.files().missing.insert(absPath);
    } else {
        m_context.files().missing.remove(absPath);
    }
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

qint64 QmlTestEnvironment::addLibraryFolder(const QString &relative) const
{
    const qint64 id = LibraryFixtureBuilder(m_context.appContext().database()).addFolder(makeDir(relative));
    m_context.appContext().folders().refresh();
    return id;
}

qint64 QmlTestEnvironment::addShelfItem(qint64 folderId, const QString &kind, const QString &title, int year,
                                        qint64 addedAt, const QVariantMap &images) const
{
    LibraryFixtureBuilder builder(m_context.appContext().database());
    const std::optional<int> parsedYear = year > 0 ? std::optional<int>(year) : std::nullopt;
    const QString poster = images.value(QStringLiteral("poster")).toString();
    const QString backdrop = images.value(QStringLiteral("backdrop")).toString();
    const QString overview = images.value(QStringLiteral("overview")).toString();
    const QString relPath = QStringLiteral("%1/%2-%3.mkv").arg(kind, title).arg(addedAt);
    LibraryFixtureBuilder::File file;
    file.folderId = folderId;
    file.relPath = relPath;
    file.addedAt = addedAt;
    file.parsedTitle = title;
    file.parsedYear = parsedYear;
    if (kind == QLatin1String("series")) {
        const qint64 series = builder.addSeries(title, parsedYear, poster, backdrop, overview);
        file.matchState = QStringLiteral("matched");
        file.parsedKind = QStringLiteral("episode");
        file.parsedSeason = 1;
        file.parsedEpisode = 1;
        file.seriesGroupKey = title.toLower();
        file.episodeId = builder.addEpisode(series, 1, 1);
        return builder.addFile(file) != 0 ? series : 0;
    }
    if (kind == QLatin1String("pendingSeries")) {
        file.parsedKind = QStringLiteral("episode");
        file.parsedSeason = 1;
        file.parsedEpisode = 1;
        file.seriesGroupKey = title.toLower();
        return builder.addFile(file);
    }
    if (kind == QLatin1String("pendingMovie")) {
        return builder.addFile(file);
    }
    if (kind == QLatin1String("unmatched")) {
        file.matchState = QStringLiteral("unmatched");
        return builder.addFile(file);
    }
    const qint64 movie = builder.addMovie(title, parsedYear, poster, backdrop, overview);
    file.matchState = QStringLiteral("matched");
    file.movieId = movie;
    file.isExtra = kind == QLatin1String("extra");
    file.missing = kind == QLatin1String("missing");
    return builder.addFile(file) != 0 ? movie : 0;
}

void QmlTestEnvironment::refreshLibrary() const
{
    m_context.appContext().folders().refresh(); // file counts
    m_context.appContext().home().refresh();
    m_context.appContext().browse().refresh();
    m_context.appContext().details().refresh();
    m_context.appContext().unmatched().refresh();
}

qint64 QmlTestEnvironment::addVolumeFolder(const QString &relative) const
{
    const auto added = m_context.appContext().folders().addFolder(makeDir(relative));
    return added ? added->id : 0;
}

bool QmlTestEnvironment::buildLibrary(qint64 folderId, int movies, int series, int posterEvery) const
{
    Database &database = m_context.appContext().database();
    if (!LibraryFixtureBuilder(database).buildMatchedLibrary(folderId, movies, series, movies + series, 1'000)) {
        return false;
    }
    // The fixture names images that do not exist: keep only every posterEvery-th movie poster, written to disk.
    if (!database.execute(QStringLiteral("UPDATE series SET poster_file = NULL, backdrop_file = NULL"))) {
        return false;
    }
    auto query = database.prepare(QStringLiteral("SELECT id, poster_file FROM movies ORDER BY id"));
    if (!query || !Database::exec(*query)) {
        return false;
    }
    const QString source = writeImage(QStringLiteral("posters/fixture.png"));
    const QString sourceFile = QUrl(source).toLocalFile();
    const QDir images(m_context.appContext().images().imagesDir());
    QList<qint64> withoutPoster;
    for (int row = 0; query->next(); ++row) {
        const QString file = query->value(1).toString();
        if (posterEvery > 0 && row % posterEvery == 0 && !file.isEmpty()) {
            if (!images.exists(file) && !QFile::copy(sourceFile, images.filePath(file))) {
                return false;
            }
        } else {
            withoutPoster.append(query->value(0).toLongLong());
        }
    }
    return database
        .transaction([&]() -> std::expected<void, Error> {
            for (const qint64 id : withoutPoster) {
                auto update = database.prepare(
                    QStringLiteral("UPDATE movies SET poster_file = NULL, backdrop_file = NULL WHERE id = ?"));
                if (!update) {
                    return std::unexpected(update.error());
                }
                update->addBindValue(id);
                if (auto done = Database::exec(*update); !done) {
                    return done;
                }
            }
            return {};
        })
        .has_value();
}

bool QmlTestEnvironment::setMoviePlayback(qint64 movieId, double positionS, double durationS, bool watched) const
{
    auto query = m_context.appContext().database().prepare(
        QStringLiteral("INSERT OR REPLACE INTO playback_state (file_id, position_s, duration_s, watched)"
                       " SELECT id, ?, ?, ? FROM media_files WHERE movie_id = ?"));
    if (!query) {
        return false;
    }
    query->addBindValue(positionS);
    query->addBindValue(durationS);
    query->addBindValue(watched ? 1 : 0);
    query->addBindValue(movieId);
    return Database::exec(*query).has_value();
}

bool QmlTestEnvironment::sql(const QString &statement) const
{
    return m_context.appContext().database().execute(statement).has_value();
}

qint64 QmlTestEnvironment::addEpisodeFile(qint64 folderId, qint64 seriesId, int season, int episode) const
{
    LibraryFixtureBuilder builder(m_context.appContext().database());
    LibraryFixtureBuilder::File file;
    file.folderId = folderId;
    file.relPath = QStringLiteral("show%1/S%2E%3.mkv").arg(seriesId).arg(season).arg(episode);
    file.addedAt = 1;
    file.matchState = QStringLiteral("matched");
    file.parsedKind = QStringLiteral("episode");
    file.parsedSeason = season;
    file.parsedEpisode = episode;
    file.episodeId = builder.addEpisode(seriesId, season, episode);
    return builder.addFile(file);
}

QString QmlTestEnvironment::writeImage(const QString &relativePath) const
{
    const QString file = QDir(m_context.appContext().images().imagesDir()).filePath(relativePath);
    QDir().mkpath(QFileInfo(file).absolutePath());
    QImage image(8, 12, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    return image.save(file, "PNG") ? QUrl::fromLocalFile(file).toString() : QString();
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

void QmlTestEnvironment::setOpenSubtitlesAccount(const QString &apiKey, const QString &username,
                                                 const QString &password) const
{
    InMemorySecretStore &secrets = m_context.secrets();
    secrets.setFailing(false);
    QHash<QString, QString> values = secrets.values();
    const auto set = [&values](QStringView key, const QString &value) {
        values.remove(key.toString());
        if (!value.isEmpty()) {
            values.insert(key.toString(), value);
        }
    };
    set(SecretStore::kOpenSubtitlesApiKey, apiKey);
    set(SecretStore::kOpenSubtitlesUsername, username);
    set(SecretStore::kOpenSubtitlesPassword, password);
    secrets.setValues(values);
    m_context.appContext().openSubtitlesAccount().load();
    m_context.appContext().subtitleSettings().resetState();
}

QString QmlTestEnvironment::storedOpenSubtitlesAccount() const
{
    const QHash<QString, QString> values = m_context.secrets().values();
    return QStringList{values.value(SecretStore::kOpenSubtitlesApiKey.toString()),
                       values.value(SecretStore::kOpenSubtitlesUsername.toString()),
                       values.value(SecretStore::kOpenSubtitlesPassword.toString())}
        .join(QLatin1Char('|'));
}

bool QmlTestEnvironment::setOpenSubtitlesMode(const QString &mode) const
{
    if (!m_context.setOpenSubtitlesOnline(mode != QLatin1String("offline"))) {
        return false;
    }
    if (FakeOpenSubtitlesServer *server = m_context.openSubtitlesServer()) {
        using Mode = FakeOpenSubtitlesServer::Mode;
        server->setMode(mode == QLatin1String("badCredentials")  ? Mode::BadCredentials
                        : mode == QLatin1String("badApiKey")     ? Mode::BadApiKey
                        : mode == QLatin1String("timeout")       ? Mode::Timeout
                        : mode == QLatin1String("empty")         ? Mode::Empty
                        : mode == QLatin1String("quotaExceeded") ? Mode::QuotaExceeded
                                                                 : Mode::Normal);
    }
    return true;
}
