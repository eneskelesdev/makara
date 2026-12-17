// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QQuickItem>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>

class TestAppContext;

// Scripting hooks of the fake service graph for QML tests: `import MakaraTest` -> singleton `TestEnv`.
//     const dir = TestEnv.makeDir("arsiv/Filmler")          // real directory below the test profile
//     TestEnv.mount("1111-AAAA", TestEnv.path("arsiv"), "ARSIV") // FakeVolumeSource
class QmlTestEnvironment : public QObject
{
    Q_OBJECT

public:
    explicit QmlTestEnvironment(TestAppContext &context, QObject *parent = nullptr);

    // Canonical absolute path of `relative` below the test's scratch file system root (not created).
    Q_INVOKABLE QString path(const QString &relative) const;
    // Creates the directory (and parents) below the scratch root; returns its canonical absolute path.
    Q_INVOKABLE QString makeDir(const QString &relative) const;
    // Creates a file of `size` bytes (and parents) below the scratch root; returns its absolute path.
    Q_INVOKABLE QString makeFile(const QString &relative, qint64 size = 1) const;
    // Drags files from another program onto the middle of the item and drops them; false if nothing takes them.
    Q_INVOKABLE bool drop(QQuickItem *item, const QList<QUrl> &files) const;
    // Every file and directory below `absPath`, relative and sorted (NFR-08 before/after comparisons).
    Q_INVOKABLE QStringList listTree(const QString &absPath) const;
    // chmod 0000 / 0755 of a directory below the scratch root.
    Q_INVOKABLE bool setReadable(const QString &absPath, bool readable) const;
    // true if the process can read directories it has no permission for (root): unreadable-folder tests skip.
    Q_INVOKABLE bool ignoresPermissions() const;

    // FakeVolumeSource: mount a block device file system / remove the topmost mount on a mount point / remove all.
    Q_INVOKABLE void mount(const QString &uuid, const QString &mountPoint, const QString &label = {}) const;
    // A second device with the same UUID (a cloned disk, US-033).
    Q_INVOKABLE void mountClone(const QString &uuid, const QString &mountPoint, const QString &label = {}) const;
    Q_INVOKABLE bool unmount(const QString &mountPoint) const;
    Q_INVOKABLE void clearVolumes() const;
    // `absPath` and everything below it is on a file system that does not last ("" = nothing is; T-050).
    Q_INVOKABLE void setTemporaryPath(const QString &absPath) const;
    // Library files need not exist: "Play" finds them all, except those named here (absolute path; T-033).
    Q_INVOKABLE void setFileMissing(const QString &absPath, bool missing) const;

    // Inserts `count` media file rows into the folder (item count in the list and the remove dialog).
    Q_INVOKABLE bool addMediaFiles(qint64 folderId, int count) const;
    // Removes every library folder (test isolation between test functions).
    Q_INVOKABLE void clearLibrary() const;

    // Library rows for Home (T-016; LibraryFixtureBuilder). addLibraryFolder(): a path-mode folder row (the directory
    // is created) and FolderService picks it up; returns its id. addShelfItem(): kind "movie" | "series" (matched,
    // one file / one S01E01 file) | "pendingMovie" | "pendingSeries" | "unmatched" | "extra" | "missing" (a matched
    // movie whose file is missing), with the file added at `addedAt`; returns the movie / series id (matched kinds)
    // or the file id. `images` holds poster, backdrop and overview: { poster: "posters/a.png", backdrop: ..., overview:
    // ... }. refreshLibrary(): Library reloads at once (otherwise on its next event loop turn).
    Q_INVOKABLE qint64 addLibraryFolder(const QString &relative) const;
    Q_INVOKABLE qint64 addShelfItem(qint64 folderId, const QString &kind, const QString &title, int year,
                                    qint64 addedAt, const QVariantMap &images = {}) const;
    Q_INVOKABLE void refreshLibrary() const;
    // T-019 grids. addVolumeFolder(): a folder on a disk (FakeVolumeSource; mount it first) added through
    // FolderService, so unmounting the disk takes it offline; returns its id (0 on failure). buildLibrary(): a matched
    // library of `movies` movies and `series` series (one S01E01 file each) in one transaction
    // (LibraryFixtureBuilder::buildMatchedLibrary; "Movie 0", "Series 0", ...); every `posterEvery`-th movie has a
    // poster image on disk, the others none (placeholder; 0: no posters at all); false on failure. setMoviePlayback():
    // the saved playback state of every file of the movie (position / duration in seconds, watched).
    Q_INVOKABLE qint64 addVolumeFolder(const QString &relative) const;
    Q_INVOKABLE bool buildLibrary(qint64 folderId, int movies, int series, int posterEvery = 0) const;
    Q_INVOKABLE bool setMoviePlayback(qint64 movieId, double positionS, double durationS, bool watched) const;
    // Runs one SQL statement on the library database (T-020, T-021: metadata and playback rows the helpers above do not
    // cover); false on an error. refreshLibrary() shows the change.
    Q_INVOKABLE bool sql(const QString &statement) const;
    // Adds a matched episode file to the series; returns the file id (0 on failure).
    Q_INVOKABLE qint64 addEpisodeFile(qint64 folderId, qint64 seriesId, int season, int episode) const;
    // Writes a small PNG below the images directory ("posters/a.png"); returns its file:// URL.
    Q_INVOKABLE QString writeImage(const QString &relativePath) const;

    // TMDB key (T-014). setTmdbKeys(): the stored key ("" = none) and the MAKARA_TMDB_API_KEY value, then the key is
    // loaded again (asynchronous: wait for TmdbSettings.keySource); also resets the store's failure / storage and
    // TmdbSettings.state.
    Q_INVOKABLE void setTmdbKeys(const QString &stored, const QString &environment) const;
    Q_INVOKABLE bool storedTmdbKeyIs(const QString &key) const;
    Q_INVOKABLE bool hasStoredTmdbKey() const;
    // false: the store reports Storage::File (keychain unavailable notice).
    Q_INVOKABLE void setKeychainAvailable(bool available) const;
    Q_INVOKABLE void setSecretStoreFailing(bool failing) const;
    // FakeTmdbServer mode: "normal", "invalidKey", "slow".
    Q_INVOKABLE void setTmdbServerMode(const QString &mode) const;
    // false: the fake server stops (no network); true: it listens again on the same port.
    Q_INVOKABLE bool setTmdbOnline(bool online) const;
    // OpenSubtitles account (T-038). setOpenSubtitlesAccount(): the stored details ("" = none), loaded again
    // (asynchronous: wait for SubtitleSettings.hasAccount); also resets the store's failure and SubtitleSettings.state.
    Q_INVOKABLE void setOpenSubtitlesAccount(const QString &apiKey, const QString &username,
                                             const QString &password) const;
    // "key|user|password" as stored.
    Q_INVOKABLE QString storedOpenSubtitlesAccount() const;
    // FakeOpenSubtitlesServer mode: "normal", "badCredentials", "badApiKey", "offline" (the server stops),
    // "timeout", "empty" (nothing found), "quotaExceeded".
    Q_INVOKABLE bool setOpenSubtitlesMode(const QString &mode) const;
    // keyBecameValid() emissions since the environment was created.
    Q_INVOKABLE int keyBecameValidCount() const { return m_keyBecameValid; }

private:
    TestAppContext &m_context;
    QString m_root;
    int m_keyBecameValid = 0;
};
