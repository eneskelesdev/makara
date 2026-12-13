// SPDX-License-Identifier: GPL-3.0-or-later
// T-012: ScanService (US-003, US-021, US-033) on a temporary database, real scratch directories and a FakeVolumeSource:
// first scan (states, extras, samples, hidden entries), offline protection (Offline / MissingOnDisk / DuplicateUuid:
// database dump unchanged), incremental second scan (every column of earlier rows, playback state, manual match kept),
// disk on another mount point (no duplicates), progress signals, queueing, cancellation (folder removed or unplugged),
// main thread responsiveness, archive untouched (NFR-08), last_scan_at and scanFinished.
#include "Clock.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "MediaNameParser.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/ScanService.h"
#include "platform/FileSystemProbe.h"
#include "repositories/FolderRepository.h"
#include "repositories/MediaFileRepository.h"
#include "repositories/MetadataRepository.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTimer>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

const QString kArsiv = u"7C1E4B2A-93F0-4D6E-B8A1-2F5C90D13E77"_s;
constexpr int kWaitMs = 20'000;

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

// Path, size and mtime (ms) of everything below `root`, hidden entries included.
QStringList snapshot(const QString &root)
{
    QStringList entries;
    QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo info = it.nextFileInfo();
        entries.append(QDir(root).relativeFilePath(info.filePath()) + u" "_s + QString::number(info.size()) + u" "_s +
                       QString::number(info.lastModified().toMSecsSinceEpoch()));
    }
    entries.sort();
    return entries;
}

} // namespace

class TestScanService : public QObject
{
    Q_OBJECT

private:
    QString fsPath(const QString &relative) const { return QDir::cleanPath(m_root + u"/"_s + relative); }
    QString makeDir(const QString &relative) const
    {
        QDir().mkpath(fsPath(relative));
        return QFileInfo(fsPath(relative)).canonicalFilePath();
    }
    void touch(const QString &relative, qint64 size = 5) const
    {
        QDir().mkpath(QFileInfo(fsPath(relative)).absolutePath());
        QFile file(fsPath(relative));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(size));
    }
    void mountArsiv(const QString &at = u"arsiv"_s, quint64 devNum = 0)
    {
        m_volumes->mount(FakeVolumeSource::volume(kArsiv, fsPath(at), u"ARSIV"_s, u"/"_s, devNum));
    }

    void build(int batchSize = 3)
    {
        m_folders = std::make_unique<FolderService>(*m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
                                                    FolderService::Options{});
        m_scans = std::make_unique<ScanService>(*m_database, *m_folders, m_clock,
                                                ScanService::Options{.batchSize = batchSize});
    }

    // Adds the folder (which requests its scan) and waits for the scan to end.
    qint64 addAndScan(const QString &path)
    {
        const auto added = m_folders->addFolder(path);
        if (!added) {
            qWarning() << "addFolder failed" << path;
            return 0;
        }
        if (!waitIdle()) {
            qWarning() << "scan did not end";
            return 0;
        }
        return added->id;
    }

    bool waitIdle()
    {
        QElapsedTimer timer;
        timer.start();
        while (!m_scans->isIdle() && timer.elapsed() < kWaitMs) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
        return m_scans->isIdle();
    }

    // Every row of Makara's tables (all columns), for before/after comparisons.
    QStringList dump() const
    {
        QStringList rows;
        for (const QString &table : {u"library_folders"_s, u"volumes"_s, u"media_files"_s, u"playback_state"_s,
                                     u"movies"_s, u"series"_s, u"episodes"_s, u"external_subtitles"_s}) {
            auto query = m_database->execute(u"SELECT * FROM "_s + table + u" ORDER BY 1"_s);
            if (!query) {
                rows.append(u"ERROR "_s + describe(query.error()));
                continue;
            }
            while (query->next()) {
                QStringList values{table};
                for (int i = 0; i < query->record().count(); ++i) {
                    const QVariant value = query->value(i);
                    values.append(value.isNull() ? u"NULL"_s : value.toString());
                }
                rows.append(values.join(u'|'));
            }
        }
        return rows;
    }

    QList<MediaFileRecord> files(qint64 folderId) const
    {
        auto listed = MediaFileRepository(*m_database, m_clock).listByFolder(folderId);
        return listed ? *listed : QList<MediaFileRecord>();
    }

    std::optional<MediaFileRecord> file(qint64 folderId, const QString &relPath) const
    {
        auto found = MediaFileRepository(*m_database, m_clock).findByPath(folderId, relPath);
        return found ? *found : std::nullopt;
    }

    int parserVersion(qint64 folderId) const
    {
        auto found = FolderRepository(*m_database, m_clock).find(folderId);
        return found && found->has_value() ? (*found)->parserVersion : -1;
    }

    bool execute(const QString &sql) const { return m_database->execute(sql).has_value(); }

    std::unique_ptr<TempDataDir> m_dir;
    QString m_root;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<FakeVolumeSource> m_volumes;
    ManualClock m_clock;
    std::unique_ptr<FolderService> m_folders;
    std::unique_ptr<ScanService> m_scans;

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
        QDir().mkpath(m_dir->path() + u"/fs"_s);
        m_root = QFileInfo(m_dir->path() + u"/fs"_s).canonicalFilePath();
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY2(database, database ? "" : qPrintable(describe(database.error())));
        m_database = std::move(*database);
        m_volumes = std::make_unique<FakeVolumeSource>();
        m_clock.set(1'700'000'000);
        build();
    }

    void cleanup()
    {
        m_scans.reset();
        m_folders.reset();
        m_volumes.reset();
        m_database.reset();
        m_dir.reset();
    }

    // AC 2, 3, 10: an added folder is scanned; recursion, hidden entries, extensions, samples; parse results and
    // initial states; extras kept as unmatched; last_scan_at, item count and scanFinished(folderId, addedCount).
    void addedFolderIsScanned()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        touch(u"arsiv/Filmler/Inception (2010)/Inception (2010).mkv"_s);
        touch(u"arsiv/Filmler/Inception (2010)/Trailers/Teaser.mkv"_s);          // extra
        touch(u"arsiv/Filmler/Inception (2010)/Inception (2010)-trailer.mp4"_s); // extra (Plex suffix)
        touch(u"arsiv/Filmler/Inception (2010)/Trailer.mkv"_s);                  // second file of the same film
        touch(u"arsiv/Filmler/Breaking.Bad.S01E02.720p.mkv"_s);
        touch(u"arsiv/Filmler/Ezel/Ezel 45. Bölüm.mkv"_s);               // season assumed
        touch(u"arsiv/Filmler/rastgele_video_final2.mp4"_s);             // cannot be parsed
        touch(u"arsiv/Filmler/The.Matrix.1999.Sample.mkv"_s);            // sample: skipped
        touch(u"arsiv/Filmler/.gizli/Gizli (2001).mkv"_s);               // hidden folder: skipped
        touch(u"arsiv/Filmler/.Gizli (2002).mkv"_s);                     // hidden file: skipped
        touch(u"arsiv/Filmler/Inception (2010)/Inception (2010).srt"_s); // not a video
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);

        m_clock.set(1'700'000'500);
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(0).toLongLong(), id);
        QCOMPARE(finished.first().at(1).toInt(), 7);

        const QList<MediaFileRecord> rows = files(id);
        QCOMPARE(rows.size(), 7);

        const auto inception = file(id, u"Inception (2010)/Inception (2010).mkv"_s);
        QVERIFY(inception);
        QCOMPARE(inception->parsedKind, ParsedKind::Movie);
        QCOMPARE(inception->parsedTitle, u"Inception"_s);
        QCOMPARE(inception->parsedYear, std::optional<int>(2010));
        QCOMPARE(inception->matchState, MatchState::Pending);
        QCOMPARE(inception->sizeBytes, std::optional<qint64>(5));
        QCOMPARE(
            inception->mtime,
            std::optional<qint64>(
                QFileInfo(filmler + u"/Inception (2010)/Inception (2010).mkv"_s).lastModified().toSecsSinceEpoch()));
        QCOMPARE(inception->addedAt, 1'700'000'500);
        QCOMPARE(inception->presence, FilePresence::Present);
        QVERIFY(!inception->isExtra);

        // Several files of one film: each keeps its own row with the same parse (one card, T-017).
        const auto trailer = file(id, u"Inception (2010)/Trailer.mkv"_s);
        QVERIFY(trailer);
        QCOMPARE(trailer->parsedKind, ParsedKind::Movie);
        QCOMPARE(trailer->parsedTitle, u"Inception"_s);
        QCOMPARE(trailer->parsedYear, std::optional<int>(2010));

        for (const QString &extra :
             {u"Inception (2010)/Trailers/Teaser.mkv"_s, u"Inception (2010)/Inception (2010)-trailer.mp4"_s}) {
            const auto row = file(id, extra);
            QVERIFY2(row, qPrintable(extra));
            QVERIFY(row->isExtra);
            QCOMPARE(row->parsedKind, ParsedKind::Unknown);
            QCOMPARE(row->matchState, MatchState::Unmatched);
            QCOMPARE(row->unmatchedReason, UnmatchedReason::ParseFailed);
        }

        const auto episode = file(id, u"Breaking.Bad.S01E02.720p.mkv"_s);
        QVERIFY(episode);
        QCOMPARE(episode->parsedKind, ParsedKind::Episode);
        QCOMPARE(episode->parsedTitle, u"Breaking Bad"_s);
        QCOMPARE(episode->parsedSeason, std::optional<int>(1));
        QCOMPARE(episode->parsedEpisode, std::optional<int>(2));
        QVERIFY(!episode->seriesGroupKey.isEmpty());
        QVERIFY(!episode->parsedSeasonAssumed);

        const auto ezel = file(id, u"Ezel/Ezel 45. Bölüm.mkv"_s);
        QVERIFY(ezel);
        QCOMPARE(ezel->parsedKind, ParsedKind::Episode);
        QCOMPARE(ezel->parsedEpisode, std::optional<int>(45));
        QVERIFY(ezel->parsedSeasonAssumed);

        const auto unknown = file(id, u"rastgele_video_final2.mp4"_s);
        QVERIFY(unknown);
        QCOMPARE(unknown->matchState, MatchState::Unmatched);
        QCOMPARE(unknown->unmatchedReason, UnmatchedReason::ParseFailed);
        QVERIFY(!unknown->isExtra);

        auto folder = FolderRepository(*m_database, m_clock).find(id);
        QVERIFY(folder && folder->has_value());
        QCOMPARE((*folder)->lastScanAt, std::optional<qint64>(1'700'000'500));
        QCOMPARE(m_folders->folder(id)->itemCount, 7);
        QCOMPARE(m_folders->folder(id)->lastScanAt, std::optional<qint64>(1'700'000'500));
        QVERIFY(!m_scans->scanState().running);
    }

    // AC 1 (US-021, US-030, US-033): a folder that is not Online is not scanned: nothing added, changed or deleted.
    void folderThatIsNotOnlineIsLeftAlone_data()
    {
        QTest::addColumn<QString>("state");
        QTest::newRow("offline") << u"offline"_s;
        QTest::newRow("missing on disk") << u"missing"_s;
        QTest::newRow("duplicate uuid") << u"duplicate"_s;
    }

    void folderThatIsNotOnlineIsLeftAlone()
    {
        QFETCH(QString, state);
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        touch(u"arsiv/Filmler/Film (2020).mkv"_s);
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        QCOMPARE(files(id).size(), 1);
        QVERIFY(
            m_database->execute(u"INSERT INTO playback_state (file_id, position_s, watched) VALUES (%1, 42.5, 0)"_s.arg(
                files(id).first().id)));
        touch(u"arsiv/Filmler/Yeni (2021).mkv"_s); // a new file the scan must not see

        if (state == u"offline"_s) {
            QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        } else if (state == u"missing"_s) {
            // The disk is there but the folder is not (renamed); no volume change tells FolderService.
            QVERIFY(QDir().rename(fsPath(u"arsiv/Filmler"_s), fsPath(u"arsiv/Filmler-tasindi"_s)));
        } else {
            mountArsiv(u"klon"_s, 99); // another device with the same UUID
        }
        // T-051: an outdated parser version does not make a folder that is not Online scanned either.
        QVERIFY(m_database->execute(u"UPDATE library_folders SET parser_version = 0"_s));
        const QStringList before = dump();
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);

        m_clock.advance(3600);
        m_scans->scanFolder(id);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 0);
        QCOMPARE(dump(), before);
        const FolderStatus expected = state == u"offline"_s   ? FolderStatus::Offline
                                      : state == u"missing"_s ? FolderStatus::MissingOnDisk
                                                              : FolderStatus::DuplicateUuid;
        QCOMPARE(m_folders->folder(id)->status, expected);
    }

    // AC 3 (US-003): the second scan adds only new files; earlier rows (every column), playback state, manual and
    // automatic matches stay exactly as they were.
    void secondScanKeepsEarlierRows()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        touch(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        touch(u"arsiv/Filmler/Elle (2016).mkv"_s);
        touch(u"arsiv/Filmler/rastgele.mp4"_s);
        touch(u"arsiv/Filmler/Dark/Season 1/Dark - S01E01.mkv"_s);
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        QCOMPARE(files(id).size(), 4);

        MetadataRepository metadata(*m_database, m_clock);
        const auto matrix =
            metadata.upsertMovie(MovieRecord{.tmdbId = 603, .title = u"Matrix"_s, .metaLanguage = u"tr"_s});
        QVERIFY(matrix);
        const auto elle = metadata.upsertMovie(MovieRecord{.tmdbId = 337, .title = u"Elle"_s, .metaLanguage = u"tr"_s});
        QVERIFY(elle);
        MediaFileRepository repository(*m_database, m_clock);
        QVERIFY(repository.setMatch(file(id, u"Matrix (1999).mkv"_s)->id,
                                    MatchUpdate{.state = MatchState::Matched, .movieId = *matrix}));
        // Fixed by hand (US-020): the unparsable file is Elle.
        QVERIFY(repository.setMatch(file(id, u"rastgele.mp4"_s)->id,
                                    MatchUpdate{.state = MatchState::Matched, .movieId = *elle, .manual = true}));
        QVERIFY(repository.setMatch(file(id, u"Elle (2016).mkv"_s)->id,
                                    MatchUpdate{.state = MatchState::Unmatched, .reason = UnmatchedReason::NoResult}));
        QVERIFY(m_database->execute(
            u"INSERT INTO playback_state (file_id, position_s, duration_s, watched, last_played_at, audio_track, "
            u"subtitle_track, sub_delay_ms) VALUES (%1, 600.0, 7200.0, 0, 1700000100, 'aid:2', 'sid:1', 250)"_s.arg(
                file(id, u"Matrix (1999).mkv"_s)->id)));
        const QStringList before = dump();

        touch(u"arsiv/Filmler/Yeni Film (2024).mkv"_s);
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_clock.advance(86'400);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), 1);

        QStringList after = dump();
        const auto added = file(id, u"Yeni Film (2024).mkv"_s);
        QVERIFY(added);
        QCOMPARE(added->matchState, MatchState::Pending);
        QCOMPARE(added->addedAt, 1'700'000'000 + 86'400);
        // Only the new row and the folder's last_scan_at differ.
        QStringList expected = before;
        expected.removeIf([](const QString &row) { return row.startsWith(u"library_folders|"_s); });
        after.removeIf([](const QString &row) { return row.startsWith(u"library_folders|"_s); });
        after.removeIf([&added](const QString &row) {
            return row.startsWith(u"media_files|"_s + QString::number(added->id) + u"|"_s);
        });
        QCOMPARE(after, expected);
        QCOMPARE(files(id).size(), 5);
    }

    // A replaced file (other size / mtime) and a row marked missing are written again; the match survives a same-name
    // replacement because the parse is the same.
    void changedFileIsUpdatedInPlace()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        touch(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        const qint64 id = addAndScan(filmler);
        const auto row = file(id, u"Matrix (1999).mkv"_s);
        QVERIFY(row);
        const auto matrix = MetadataRepository(*m_database, m_clock)
                                .upsertMovie(MovieRecord{.tmdbId = 603, .title = u"Matrix"_s, .metaLanguage = u"tr"_s});
        QVERIFY(matrix);
        MediaFileRepository repository(*m_database, m_clock);
        QVERIFY(repository.setMatch(row->id, MatchUpdate{.state = MatchState::Matched, .movieId = *matrix}));
        QVERIFY(repository.setPresence({row->id}, FilePresence::Missing));

        touch(u"arsiv/Filmler/Matrix (1999).mkv"_s, 77);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        const auto again = file(id, u"Matrix (1999).mkv"_s);
        QCOMPARE(again->id, row->id);
        QCOMPARE(again->sizeBytes, std::optional<qint64>(77));
        QCOMPARE(again->presence, FilePresence::Present);
        QCOMPARE(again->matchState, MatchState::Matched);
        QCOMPARE(again->movieId, std::optional<qint64>(*matrix));
        QCOMPARE(again->addedAt, row->addedAt);
    }

    // AC 4 (US-033): the disk comes back at another mount point: same rows, no duplicates.
    void diskOnAnotherMountPointCreatesNoDuplicates()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        touch(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        touch(u"arsiv/Filmler/Dark/Season 1/Dark - S01E01.mkv"_s);
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        const QList<MediaFileRecord> first = files(id);
        QCOMPARE(first.size(), 2);

        // Unplugged, then mounted at /…/arsiv1 (the directory moves with it in this scratch file system).
        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        QVERIFY(QDir().rename(fsPath(u"arsiv"_s), fsPath(u"arsiv1"_s)));
        mountArsiv(u"arsiv1"_s);
        QCOMPARE(m_folders->folder(id)->status, FolderStatus::Online);
        QCOMPARE(m_folders->folder(id)->absPath, fsPath(u"arsiv1/Filmler"_s));

        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), 0);
        QCOMPARE(files(id), first);
        QCOMPARE(m_folders->folders().size(), 1);
        QCOMPARE(m_folders->folder(id)->itemCount, 2);
    }

    // T-051: a folder scanned with an older parser (parser_version below kMediaNameParserVersion) has its unchanged
    // files parsed again once: a changed parse goes back to pending (added_at, id, playback kept), an unchanged parse
    // keeps its match, a manual match is not touched, addedCount counts new files only, parser_version is updated. With
    // the version current, unchanged files are skipped again.
    void outdatedParserVersionParsesUnchangedFilesAgain()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString ultraPath = u"Ultra 4K (2019)/Ultra 4K (2019).mkv"_s;
        touch(u"arsiv/Filmler/"_s + ultraPath);
        touch(u"arsiv/Filmler/Matrix (1999).mkv"_s);
        touch(u"arsiv/Filmler/rastgele.mp4"_s);
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        QCOMPARE(parserVersion(id), kMediaNameParserVersion);
        QCOMPARE(file(id, ultraPath)->parsedYear, std::optional<int>(2019));

        MetadataRepository metadata(*m_database, m_clock);
        const auto wrong = metadata.upsertMovie(
            MovieRecord{.tmdbId = 990001, .title = u"Ultra"_s, .year = 2008, .metaLanguage = u"tr"_s});
        QVERIFY(wrong);
        const auto matrix =
            metadata.upsertMovie(MovieRecord{.tmdbId = 603, .title = u"Matrix"_s, .metaLanguage = u"tr"_s});
        QVERIFY(matrix);
        MediaFileRepository repository(*m_database, m_clock);
        const qint64 ultraId = file(id, ultraPath)->id;
        // What the old parser left: "Ultra" without a year, bound to the wrong film; a manual match with an old parse.
        QVERIFY(execute(u"UPDATE media_files SET parsed_year = NULL WHERE id = %1"_s.arg(ultraId)));
        QVERIFY(repository.setMatch(ultraId, MatchUpdate{.state = MatchState::Matched, .movieId = *wrong}));
        QVERIFY(repository.setMatch(file(id, u"Matrix (1999).mkv"_s)->id,
                                    MatchUpdate{.state = MatchState::Matched, .movieId = *matrix}));
        const qint64 manualId = file(id, u"rastgele.mp4"_s)->id;
        QVERIFY(execute(u"UPDATE media_files SET parsed_title = 'Eski' WHERE id = %1"_s.arg(manualId)));
        QVERIFY(repository.setMatch(manualId,
                                    MatchUpdate{.state = MatchState::Matched, .movieId = *matrix, .manual = true}));
        QVERIFY(
            execute(u"INSERT INTO playback_state (file_id, position_s, watched) VALUES (%1, 42.5, 0)"_s.arg(ultraId)));
        QVERIFY(execute(u"UPDATE library_folders SET parser_version = 0"_s));
        const QStringList before = dump();
        const QString ultraBefore = before.filter(u"media_files|"_s + QString::number(ultraId) + u"|"_s).value(0);
        QVERIFY(!ultraBefore.isEmpty());

        touch(u"arsiv/Filmler/Yeni (2024).mkv"_s);
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_clock.advance(86'400);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), 1); // the new file only
        QCOMPARE(parserVersion(id), kMediaNameParserVersion);

        const auto ultra = file(id, ultraPath);
        QCOMPARE(ultra->id, ultraId);
        QCOMPARE(ultra->parsedTitle, u"Ultra"_s);
        QCOMPARE(ultra->parsedYear, std::optional<int>(2019));
        QCOMPARE(ultra->matchState, MatchState::Pending);
        QCOMPARE(ultra->movieId, std::nullopt);
        QCOMPARE(ultra->addedAt, 1'700'000'000);
        // Everything else is as it was: the same parse keeps its match, the manual row keeps even its old parse,
        // playback state stays.
        const qint64 newId = file(id, u"Yeni (2024).mkv"_s)->id;
        QStringList after = dump();
        QStringList expected = before;
        for (QStringList *rows : {&after, &expected}) {
            rows->removeIf([&](const QString &row) {
                return row.startsWith(u"library_folders|"_s) ||
                       row.startsWith(u"media_files|"_s + QString::number(ultraId) + u"|"_s) ||
                       row.startsWith(u"media_files|"_s + QString::number(newId) + u"|"_s);
            });
        }
        QCOMPARE(after, expected);
        QCOMPARE(file(id, u"rastgele.mp4"_s)->parsedTitle, u"Eski"_s);

        // Version current: unchanged rows are skipped again (a stale parse stays as it is).
        QVERIFY(execute(u"UPDATE media_files SET parsed_title = 'Bozuk' WHERE id = %1"_s.arg(ultraId)));
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(file(id, ultraPath)->parsedTitle, u"Bozuk"_s);
    }

    // T-051: a cancelled scan (disk unplugged) keeps the old parser_version; the folder is parsed again (and the
    // version stored) once the disk is back.
    void cancelledScanKeepsTheParserVersion()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString ultraPath = u"Ultra 4K (2019)/Ultra 4K (2019).mkv"_s;
        touch(u"arsiv/Filmler/"_s + ultraPath);
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);
        const qint64 ultraId = file(id, ultraPath)->id;
        QVERIFY(execute(u"UPDATE media_files SET parsed_year = NULL WHERE id = %1"_s.arg(ultraId)));
        QVERIFY(execute(u"UPDATE library_folders SET parser_version = 0"_s));
        for (int i = 0; i < 200; ++i) {
            touch(u"arsiv/Filmler/Film %1 (2001).mkv"_s.arg(i));
        }
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->scanFolder(id);
        QVERIFY(m_scans->scanState().running);
        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 0);
        QCOMPARE(parserVersion(id), 0);

        // Offline: not scanned, the old row stays as it is.
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(parserVersion(id), 0);
        QCOMPARE(file(id, ultraPath)->parsedYear, std::nullopt);

        mountArsiv();
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(parserVersion(id), kMediaNameParserVersion);
        QCOMPARE(file(id, ultraPath)->parsedYear, std::optional<int>(2019));
    }

    // AC 6: scanState { running, folderName, done, total }: total first (file count), done grows to total.
    void progressIsPublished()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        for (int i = 0; i < 10; ++i) {
            touch(u"arsiv/Filmler/Film %1 (20%2).mkv"_s.arg(i).arg(10 + i));
        }
        QList<ScanState> states;
        connect(m_scans.get(), &ScanService::scanStateChanged, this,
                [&states, this] { states.append(m_scans->scanState()); });
        const qint64 id = addAndScan(filmler);
        QVERIFY(id > 0);

        QVERIFY(states.size() >= 3);
        QVERIFY(states.first().running);
        QCOMPARE(states.first().folderId, id);
        QCOMPARE(states.first().folderName, u"Filmler"_s);
        QCOMPARE(states.first().done, 0);
        QCOMPARE(states.first().total, 0); // still listing
        int lastDone = 0;
        bool totalSeen = false;
        for (const ScanState &state : std::as_const(states).sliced(0, states.size() - 1)) {
            QVERIFY(state.running);
            QVERIFY(state.done >= lastDone);
            if (state.done > 0) {
                QVERIFY(totalSeen); // the total is known before any file is counted as done
            }
            if (state.total > 0) {
                QCOMPARE(state.total, 10);
                totalSeen = true;
            }
            lastDone = state.done;
        }
        QCOMPARE(lastDone, 10);
        // Batches of 3: done = 3, 6, 9, 10.
        QStringList doneSteps;
        for (const ScanState &state : std::as_const(states)) {
            if (state.running && state.done > 0) {
                doneSteps.append(QString::number(state.done));
            }
        }
        QCOMPARE(doneSteps, (QStringList{u"3"_s, u"6"_s, u"9"_s, u"10"_s}));
        QVERIFY(!states.last().running);
        QCOMPARE(m_scans->scanState(), ScanState{});
    }

    // AC 8: a second request for the same folder is queued (once), never run in parallel.
    void requestsForTheSameFolderAreQueued()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString diziler = makeDir(u"arsiv/Diziler"_s);
        touch(u"arsiv/Filmler/Film (2020).mkv"_s);
        touch(u"arsiv/Diziler/Dizi.S01E01.mkv"_s);
        const qint64 a = addAndScan(filmler);
        const qint64 b = addAndScan(diziler);
        QVERIFY(a > 0 && b > 0);

        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->scanFolder(a); // starts
        QCOMPARE(m_scans->scanState().folderId, a);
        m_scans->scanFolder(a); // queued behind the running one
        m_scans->scanFolder(a); // already queued: dropped
        m_scans->scanFolder(b);
        QCOMPARE(m_scans->scanState().queued, 2);
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 3);
        QCOMPARE(finished.at(0).at(0).toLongLong(), a);
        QCOMPARE(finished.at(1).at(0).toLongLong(), a);
        QCOMPARE(finished.at(2).at(0).toLongLong(), b);
        QCOMPARE(files(a).size(), 1);
        QCOMPARE(files(b).size(), 1);
    }

    // AC 8: rescanAll() takes the Online folders only.
    void rescanAllTakesOnlineFoldersOnly()
    {
        mountArsiv();
        m_volumes->mount(FakeVolumeSource::volume(u"2222-BBBB"_s, fsPath(u"usb"_s), u"USB"_s));
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const QString usb = makeDir(u"usb/Videolar"_s);
        const qint64 a = addAndScan(filmler);
        const qint64 b = addAndScan(usb);
        QVERIFY(a > 0 && b > 0);
        QVERIFY(m_volumes->unmount(fsPath(u"usb"_s)));

        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(0).toLongLong(), a);
    }

    // Removing the folder cancels its scan: no scanFinished, nothing written, the service goes idle.
    void removingTheFolderCancelsItsScan()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const qint64 id = addAndScan(filmler);
        for (int i = 0; i < 200; ++i) {
            touch(u"arsiv/Filmler/Film %1 (2001).mkv"_s.arg(i));
        }
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->scanFolder(id);
        QVERIFY(m_scans->scanState().running);
        QVERIFY(m_folders->removeFolder(id));
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 0);
        QCOMPARE(dump().filter(u"media_files|"_s).size(), 0);
        QCOMPARE(m_scans->scanState(), ScanState{});
    }

    // Unplugging the disk cancels its scan (statusChanged): no file of the scan is written.
    void unpluggingCancelsTheScan()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        const qint64 id = addAndScan(filmler);
        for (int i = 0; i < 200; ++i) {
            touch(u"arsiv/Filmler/Film %1 (2001).mkv"_s.arg(i));
        }
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->scanFolder(id);
        QVERIFY(m_scans->scanState().running);
        QVERIFY(m_volumes->unmount(fsPath(u"arsiv"_s)));
        QVERIFY(waitIdle());
        QCOMPARE(finished.count(), 0);
        QCOMPARE(files(id).size(), 0);
        QCOMPARE(m_folders->folder(id)->status, FolderStatus::Offline);
    }

    // AC 5: the walk and the parse run on a worker; the main thread keeps turning (no gap > 100 ms) while 1000 files
    // are scanned with the shipped batch size (200 rows per transaction).
    void mainThreadStaysResponsive()
    {
        m_scans.reset();
        m_folders.reset();
        build(200);
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        for (int i = 0; i < 1000; ++i) {
            touch(u"arsiv/Filmler/Dizi %1/Season %2/Dizi %1 - S%2E%3.mkv"_s.arg(i / 100)
                      .arg(i / 20 % 5 + 1)
                      .arg(i % 20 + 1));
        }
        QElapsedTimer sinceTick;
        qint64 longestGap = 0;
        QTimer ticker;
        ticker.setInterval(5);
        connect(&ticker, &QTimer::timeout, this, [&] { longestGap = std::max(longestGap, sinceTick.restart()); });
        sinceTick.start();
        ticker.start();
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        const auto added = m_folders->addFolder(filmler); // synchronous part: refresh + listing the known rows
        QVERIFY(added);
        sinceTick.restart();
        longestGap = 0;
        QVERIFY(waitIdle());
        ticker.stop();
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), 1000);
        qInfo() << "longest main thread gap during the scan:" << longestGap << "ms";
        QVERIFY2(longestGap <= 100, qPrintable(QString::number(longestGap)));
    }

    // AC 9 (NFR-08): the scanned directory looks exactly the same afterwards (names, sizes, mtimes).
    void scanningWritesNothingIntoTheArchive()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        touch(u"arsiv/Filmler/Film (2020).mkv"_s);
        touch(u"arsiv/Filmler/Dark/Season 1/Dark - S01E01.mkv"_s);
        touch(u"arsiv/Filmler/.gizli/a.mkv"_s);
        touch(u"arsiv/Filmler/notlar.txt"_s);
        const QStringList before = snapshot(fsPath(u"arsiv"_s));
        QVERIFY(addAndScan(filmler) > 0);
        m_scans->rescanAll();
        QVERIFY(waitIdle());
        QCOMPARE(snapshot(fsPath(u"arsiv"_s)), before);
    }

    // Destroying the service while a scan runs waits for the worker and does not crash.
    void destroyingWhileScanningIsSafe()
    {
        mountArsiv();
        const QString filmler = makeDir(u"arsiv/Filmler"_s);
        for (int i = 0; i < 100; ++i) {
            touch(u"arsiv/Filmler/Film %1 (2001).mkv"_s.arg(i));
        }
        QVERIFY(m_folders->addFolder(filmler));
        QVERIFY(m_scans->scanState().running);
        m_scans.reset();
        QCoreApplication::processEvents();
    }
};

QTEST_GUILESS_MAIN(TestScanService)
#include "tst_scan_service.moc"
