// SPDX-License-Identifier: GPL-3.0-or-later
// T-025 (US-015, US-013) on real libmpv (no screen) and a real database: an added subtitle is copied as UTF-8, listed,
// shown and found again; the archive is never written; sidecar files; the subtitle chosen when a file starts.
#include "Clock.h"
#include "Database.h"
#include "HeadlessMpv.h"
#include "LibraryFixtureBuilder.h"
#include "MediaFixtures.h"
#include "TempDataDir.h"
#include "player/ExternalSubtitleService.h"
#include "player/PlayerController.h"

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QUrl>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

const QString kTurkish = u"çğıİöşü"_s;

bool write(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class TestExternalSubtitles : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<ExternalSubtitleService> m_service;
    std::unique_ptr<HeadlessMpv> m_mpv;
    std::unique_ptr<PlayerController> m_player;
    QString m_archive;
    qint64 m_fileId = 0;

    [[nodiscard]] QString at(const QString &name) const { return QDir(m_dir->path()).filePath(name); }
    [[nodiscard]] QString settingsFile() const { return m_dir->configFilePath(u"makara.conf"_s); }

    void openVideo(const QString &path, qint64 fileId)
    {
        m_player->open(path, 1.2, fileId);
        QTRY_VERIFY_WITH_TIMEOUT(m_player->loaded() && !m_player->audioTracks().isEmpty(), 10000);
    }

    [[nodiscard]] const TrackInfo *external(const QString &fileName) const
    {
        static QList<TrackInfo> tracks;
        tracks = m_player->subtitleTracks();
        for (const TrackInfo &track : tracks) {
            if (track.external && track.externalPath.endsWith(QLatin1Char('/') + fileName)) {
                return &track;
            }
        }
        return nullptr;
    }

    [[nodiscard]] QString subText() const { return m_mpv->engine().property(u"sub-text"_s).toString(); }

private slots:
    void initTestCase() { MAKARA_REQUIRE_MEDIA_FIXTURES(); }

    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        auto database = Database::open(at(u"library.sqlite"_s));
        QVERIFY(database.has_value());
        m_database = std::move(*database);
        m_archive = at(u"arsiv"_s);
        QVERIFY(QDir().mkpath(m_archive));
        QVERIFY(QFile::copy(MediaFixtures::path(u"basic_h264_2audio_sub.mkv"_s), m_archive + u"/video.mkv"_s));
        LibraryFixtureBuilder builder(*m_database);
        const qint64 folder = builder.addFolder(m_archive);
        LibraryFixtureBuilder::File file;
        file.folderId = folder;
        file.relPath = u"video.mkv"_s;
        m_fileId = builder.addFile(file);
        QVERIFY(m_fileId > 0);
        m_service = std::make_unique<ExternalSubtitleService>(*m_database, m_clock, at(u"subtitles"_s));
        m_mpv = std::make_unique<HeadlessMpv>();
        m_player = std::make_unique<PlayerController>(settingsFile(), nullptr);
        m_player->setSubtitleService(m_service.get());
        m_player->attachEngine(&m_mpv->engine());
    }

    void cleanup()
    {
        m_player.reset();
        m_mpv.reset();
        m_service.reset();
        m_database.reset();
        m_dir.reset();
    }

    void addedSubtitleIsShownAndKept()
    {
        const QString source = at(u"Film.tr.srt"_s);
        QVERIFY(QFile::copy(MediaFixtures::path(u"sub_cp1254.srt"_s), source));
        const QStringList before = QDir(m_archive).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
        openVideo(m_archive + u"/video.mkv"_s, m_fileId);
        m_player->loadSubtitle(QUrl::fromLocalFile(source));
        QTRY_VERIFY_WITH_TIMEOUT(external(u"Film.tr.srt"_s) && external(u"Film.tr.srt"_s)->selected, 1000);
        QCOMPARE(m_player->subtitleTrack(), external(u"Film.tr.srt"_s)->id);
        QTRY_VERIFY_WITH_TIMEOUT(subText().contains(kTurkish), 2000);

        const QString copy = at(u"subtitles/%1/Film.tr.srt"_s.arg(m_fileId));
        QVERIFY(read(copy).contains(kTurkish.toUtf8()));
        const auto rows = SubtitleRepository(*m_database, m_clock).listForFile(m_fileId);
        QVERIFY(rows.has_value());
        QCOMPARE(rows->size(), 1);
        QCOMPARE(rows->constFirst().storedPath, u"subtitles/%1/Film.tr.srt"_s.arg(m_fileId));
        QCOMPARE(rows->constFirst().displayName, u"Film.tr.srt"_s);
        QCOMPARE(rows->constFirst().language, u"tr"_s);
        QCOMPARE(QDir(m_archive).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot), before);

        // The source is gone and the disk is mounted elsewhere: the copy belongs to the file's id.
        QVERIFY(QFile::remove(source));
        const QString moved = at(u"baska-yol"_s);
        QVERIFY(QDir().rename(m_archive, moved));
        openVideo(moved + u"/video.mkv"_s, m_fileId);
        QTRY_VERIFY_WITH_TIMEOUT(external(u"Film.tr.srt"_s) != nullptr, 2000);
        // Another file does not get it.
        openVideo(moved + u"/video.mkv"_s, 0);
        QTest::qWait(300);
        QVERIFY(external(u"Film.tr.srt"_s) == nullptr);
    }

    void sameNameAndSameContent()
    {
        const QString a = at(u"a"_s);
        const QString b = at(u"b"_s);
        QVERIFY(QDir().mkpath(a) && QDir().mkpath(b));
        QVERIFY(write(a + u"/x.tr.srt"_s, "1\n00:00:01,000 --> 00:00:02,000\nA\n"));
        QVERIFY(write(b + u"/x.tr.srt"_s, "1\n00:00:01,000 --> 00:00:02,000\nB\n"));
        const auto first = m_service->import(m_fileId, a + u"/x.tr.srt"_s);
        const auto again = m_service->import(m_fileId, a + u"/x.tr.srt"_s);
        const auto other = m_service->import(m_fileId, b + u"/x.tr.srt"_s);
        QVERIFY(first && again && other);
        QCOMPARE(*first, *again);
        QVERIFY(other->endsWith(u"/x-1.tr.srt"_s));
        QCOMPARE(m_service->pathsFor(m_fileId), (QStringList{*first, *other}));
    }

    void unreadableSubtitle_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QByteArray>("content");
        QTest::newRow("no subtitle text") << u"x.srt"_s << QByteArray("hello");
        QTest::newRow("another kind of file") << u"x.txt"_s << QByteArray("1\n00:00:01,000 --> 00:00:02,000\nA\n");
        QTest::newRow("refused by mpv") << u"x.ass"_s << QByteArray("\x01\x02 --> \x03");
        QTest::newRow("missing") << u"missing.srt"_s << QByteArray();
    }

    void unreadableSubtitle()
    {
        QFETCH(QString, name);
        QFETCH(QByteArray, content);
        const QString source = at(name);
        if (!content.isEmpty()) {
            QVERIFY(write(source, content));
        }
        openVideo(m_archive + u"/video.mkv"_s, m_fileId);
        const double position = m_player->position();
        QSignalSpy failed(m_player.get(), &PlayerController::subtitleLoadFailed);
        m_player->loadSubtitle(QUrl::fromLocalFile(source));
        QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, 3000);
        QCOMPARE(failed.constFirst().constFirst().toString(), name);
        QVERIFY(m_service->pathsFor(m_fileId).isEmpty());
        QVERIFY(!m_player->failed());
        QTRY_VERIFY_WITH_TIMEOUT(m_player->position() > position + 0.3, 5000); // playback goes on
    }

    void withoutAProfileTheFileItselfIsUsed()
    {
        const QString source = at(u"Film.tr.srt"_s);
        QVERIFY(QFile::copy(MediaFixtures::path(u"sub_cp1254.srt"_s), source));
        m_player->setSubtitleService(nullptr);
        QVERIFY(!m_player->persistent());
        openVideo(m_archive + u"/video.mkv"_s, 0);
        m_player->loadSubtitle(QUrl::fromLocalFile(source));
        QTRY_VERIFY_WITH_TIMEOUT(external(u"Film.tr.srt"_s) != nullptr, 2000);
        QCOMPARE(external(u"Film.tr.srt"_s)->externalPath, source);
        QTRY_VERIFY_WITH_TIMEOUT(subText().contains(kTurkish), 2000);
        QVERIFY(!QFile::exists(at(u"subtitles"_s)));
    }

    // Film.mkv + Film.tr.srt in Windows-1254 next to it.
    void sidecarSubtitle()
    {
        QVERIFY(QFile::copy(MediaFixtures::path(u"Film.mkv"_s), m_archive + u"/Film.mkv"_s));
        QVERIFY(QFile::copy(MediaFixtures::path(u"sub_cp1254.srt"_s), m_archive + u"/Film.tr.srt"_s));
        openVideo(m_archive + u"/Film.mkv"_s, 0);
        QTRY_VERIFY_WITH_TIMEOUT(external(u"Film.tr.srt"_s) != nullptr, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(m_player->subtitleTrack(), external(u"Film.tr.srt"_s)->id, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(subText().contains(kTurkish), 2000);
    }

    // Only an English sidecar: off with "tr", chosen with the default "tr, en".
    void preferredLanguages_data()
    {
        QTest::addColumn<QStringList>("languages");
        QTest::addColumn<bool>("shown");
        QTest::newRow("tr") << QStringList{u"tr"_s} << false;
        QTest::newRow("tr, en (default)") << QStringList{} << true;
    }

    void preferredLanguages()
    {
        QFETCH(QStringList, languages);
        QFETCH(bool, shown);
        if (!languages.isEmpty()) {
            m_player.reset();
            {
                QSettings settings(settingsFile(), QSettings::IniFormat);
                settings.setValue(u"subtitles/languages"_s, languages);
            }
            m_player = std::make_unique<PlayerController>(settingsFile(), nullptr);
            m_player->attachEngine(&m_mpv->engine());
        }
        QVERIFY(QFile::copy(MediaFixtures::path(u"short_5s.mp4"_s), m_archive + u"/short.mp4"_s));
        QVERIFY(write(m_archive + u"/short.eng.srt"_s, "1\n00:00:01,000 --> 00:00:04,000\nHello\n"));
        openVideo(m_archive + u"/short.mp4"_s, 0);
        QTRY_VERIFY_WITH_TIMEOUT(external(u"short.eng.srt"_s) != nullptr, 2000);
        QTest::qWait(300);
        QCOMPARE(m_player->subtitleTrack() != 0, shown);
        QVERIFY(m_player->audioTrack() != 0);
    }
};

QTEST_GUILESS_MAIN(TestExternalSubtitles)

#include "tst_external_subtitles.moc"
