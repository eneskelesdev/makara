// SPDX-License-Identifier: GPL-3.0-or-later
// T-031 (US-034, US-004): after a change of the interface language the details of every matched movie, series and
// episode are fetched again, in the application graph (AppContext, LanguageManager) against the fake TMDB server: old
// texts until then, progress, manual matches and playback states kept, no network / no key, an interrupted refresh,
// back to the first language; 2,000 movies without one becoming unmatched or the main thread blocking.
#include "AppContext.h"
#include "Clock.h"
#include "Database.h"
#include "FakeTmdbServer.h"
#include "FakeVolumeSource.h"
#include "FutureWait.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "library/TmdbKeyProvider.h"
#include "net/HttpClient.h"
#include "net/ImageCache.h"
#include "net/TmdbClient.h"
#include "platform/LanguageManager.h"
#include "ui/InPlaceListModel.h"

#include <QAbstractItemModelTester>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QSettings>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QTimer>
#include <QtTest>

#include <algorithm>
#include <memory>
#include <numeric>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
const QString kKey = u"test-key-0000"_s;
constexpr int kWaitMs = 30'000;

class CannedReply : public QNetworkReply
{
public:
    CannedReply(const QNetworkRequest &request, int status, QByteArray body, QObject *parent)
        : QNetworkReply(parent)
        , m_body(std::move(body))
    {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
        setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
        if (status == 429) {
            setRawHeader("Retry-After", "1");
            setError(QNetworkReply::UnknownContentError, u"too many requests"_s);
        }
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(0, this, [this] {
            setFinished(true);
            emit finished();
        });
    }
    void abort() override {}
    [[nodiscard]] qint64 bytesAvailable() const override { return m_body.size() + QNetworkReply::bytesAvailable(); }
    [[nodiscard]] bool isSequential() const override { return true; }

protected:
    qint64 readData(char *data, qint64 maxSize) override
    {
        const qint64 size = std::min<qint64>(maxSize, m_body.size());
        std::copy_n(m_body.constData(), size, data);
        m_body.remove(0, size);
        return size;
    }

private:
    QByteArray m_body;
};

// TMDB without a server: any movie id and one genre; the 700th request answers 429.
class CannedNetwork : public QNetworkAccessManager
{
protected:
    QNetworkReply *createRequest(Operation /*operation*/, const QNetworkRequest &request, QIODevice * /*data*/) override
    {
        const QByteArray path = request.url().path().toUtf8();
        if (++m_requests == 700) {
            return new CannedReply(request, 429, "{}", this);
        }
        if (path.contains("/genre/")) {
            return new CannedReply(request, 200, R"({"genres":[{"id":28,"name":"Action"}]})", this);
        }
        const QByteArray id = path.mid(path.lastIndexOf('/') + 1);
        return new CannedReply(request, 200,
                               R"({"id":)" + id + R"(,"title":"Movie )" + id + R"(","original_title":"M",)" +
                                   R"("overview":"Text","genres":[{"id":28,"name":"Action"}]})",
                               this);
    }

private:
    int m_requests = 0;
};

class NumberModel : public InPlaceListModel
{
public:
    QList<int> rows;
    [[nodiscard]] int rowCount(const QModelIndex & /*parent*/ = {}) const override
    {
        return static_cast<int>(rows.size());
    }
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override
    {
        return role == Qt::DisplayRole ? QVariant(rows.at(index.row())) : QVariant();
    }
    bool update(const QList<int> &next)
    {
        return updateRowsInPlace(rows, next, [](int row) { return QString::number(row); });
    }
};
} // namespace

class TestMetadataRefresh : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<FakeTmdbServer> m_server;
    quint16 m_port = 0;
    ManualClock m_clock;
    std::unique_ptr<LanguageManager> m_languages;
    std::unique_ptr<AppContext> m_context;

    QString settingsFile() const { return m_dir->configFilePath(u"makara.conf"_s); }

    // Opens the application on the profile (again).
    void start(const QString &key = kKey)
    {
        stop();
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(database.has_value());
        auto secrets = std::make_unique<InMemorySecretStore>();
        if (!key.isEmpty()) {
            secrets->setValues({{SecretStore::kTmdbApiKey.toString(), key}});
        }
        m_context = std::make_unique<AppContext>(AppContext::Parts{
            .database = std::move(*database),
            .volumes = std::make_unique<FakeVolumeSource>(),
            .clock = &m_clock,
            .probe = nullptr,
            .settingsFile = settingsFile(),
            .subtitlesDir = m_dir->dataFilePath(u"subtitles"_s),
            .scanBatchSize = 50,
            .scanAddedFolders = true,
            .tmdbEndpoints = TmdbClient::Endpoints{.apiBase = QUrl(u"http://127.0.0.1:%1/tmdb/3"_s.arg(m_port)),
                                                   .imageBase = QUrl(u"http://127.0.0.1:%1/tmdb-img/"_s.arg(m_port))},
            .secrets = std::move(secrets),
            .tmdbEnvironmentKey = QString(),
            .imagesDir = m_dir->dataFilePath(u"images"_s),
            .metadataLanguage = {},
            .autoMatch = true,
        });
        QSignalSpy loaded(&m_context->tmdbKeys(), &TmdbKeyProvider::loadedChanged);
        m_context->tmdbKeys().load();
        QVERIFY(loaded.wait(5'000));
    }

    void stop() { m_context.reset(); }

    MatchService &matches() const { return m_context->matches(); }

    bool settle() const
    {
        return QTest::qWaitFor(
            [this] {
                if (!m_context->scans().isIdle() || !matches().isIdle()) {
                    return false;
                }
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
                return m_context->scans().isIdle() && matches().isIdle();
            },
            kWaitMs);
    }

    // Two movies and two episodes, matched in Turkish; Inception by hand, with a saved position.
    void fillLibrary()
    {
        const QString folder = m_dir->path() + u"/fs/Arsiv"_s;
        for (const QString &path : {u"Inception (2010).mkv"_s, u"The.Matrix.1999.mkv"_s, u"Breaking.Bad.S01E02.mkv"_s,
                                    u"Breaking.Bad.S01E03.mkv"_s}) {
            QDir().mkpath(folder);
            QFile file(folder + u"/"_s + path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QVERIFY(file.resize(5));
        }
        QVERIFY(m_context->folders().addFolder(QFileInfo(folder).canonicalFilePath()).has_value());
        QVERIFY(settle());
        QCOMPARE(value(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'matched'"_s), u"4"_s);
        QVERIFY(m_context->database().execute(
            u"UPDATE media_files SET manual_match = 1 WHERE rel_path LIKE 'Inception%'"_s));
        QVERIFY(m_context->database().execute(
            u"INSERT INTO playback_state (file_id, position_s, duration_s) SELECT id, 600, 8880 FROM media_files"_s));
        QCOMPARE(titles(), (QStringList{u"Başlangıç"_s, u"Matrix"_s}));
        QCOMPARE(episodes(), (QStringList{u"Kedi Çantada..."_s, u"...Ve Çanta Nehirde"_s}));
    }

    QStringList column(const QString &sql) const
    {
        QStringList values;
        auto query = m_context->database().execute(sql);
        while (query && query->next()) {
            values.append(query->value(0).toString());
        }
        return values;
    }
    QString value(const QString &sql) const { return column(sql).value(0); }
    QStringList titles() const { return column(u"SELECT title FROM movies ORDER BY tmdb_id DESC"_s); }
    QStringList episodes() const { return column(u"SELECT title FROM episodes ORDER BY season, episode"_s); }
    QStringList languages() const
    {
        return column(u"SELECT meta_language FROM movies UNION SELECT meta_language FROM series"_s);
    }
    QStringList genres() const
    {
        return column(u"SELECT DISTINCT g.name FROM genres g WHERE g.tmdb_id IN (SELECT genre_id FROM movie_genres "
                      u"UNION SELECT genre_id FROM series_genres) ORDER BY g.name"_s);
    }
    // Everything a refresh must not touch.
    QStringList untouched() const
    {
        return column(u"SELECT f.rel_path || '|' || f.match_state || '|' || f.manual_match || '|' || "
                      u"COALESCE(f.movie_id, '') || '|' || COALESCE(f.episode_id, '') || '|' || p.position_s || '|' || "
                      u"p.watched FROM media_files f JOIN playback_state p ON p.file_id = f.id ORDER BY f.id"_s);
    }

    void verifyEnglish() const
    {
        QCOMPARE(titles(), (QStringList{u"Inception"_s, u"The Matrix"_s}));
        QCOMPARE(episodes(), (QStringList{u"Cat's in the Bag..."_s, u"...And the Bag's in the River"_s}));
        QCOMPARE(languages(), QStringList{u"en-US"_s});
        QVERIFY(genres().contains(u"Action"_s));
        QVERIFY(genres().contains(u"Drama"_s));
        QVERIFY(!genres().contains(u"Aksiyon"_s));
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
        m_port = m_server->port();
        m_clock.set(1'700'000'000);
        m_languages = std::make_unique<LanguageManager>(
            LanguageManager::Options{.settingsFile = settingsFile(), .systemLocale = QLocale(u"en_US"_s)});
        LanguageManager::setCurrent(m_languages.get());
        m_languages->setLanguage(u"tr"_s);
    }

    void cleanup()
    {
        stop();
        LanguageManager::setCurrent(nullptr);
        m_languages.reset();
        m_server.reset();
        m_dir.reset();
    }

    void anotherLanguageRefreshesEverything()
    {
        start();
        fillLibrary();
        QSettings(settingsFile(), QSettings::IniFormat).setValue(u"subtitles/languages"_s, QStringList{u"tr"_s});
        const QStringList before = untouched();
        const QString overview = value(u"SELECT overview FROM movies WHERE tmdb_id = 27205"_s);
        QVERIFY(value(u"SELECT poster_file FROM movies WHERE tmdb_id = 27205"_s).contains(u"_tr"_s));

        QStringList steps;
        connect(&matches(), &MatchService::refreshStateChanged, this, [&] {
            const MatchProgress state = matches().refreshState();
            steps.append(u"%1 %2/%3"_s.arg(state.running).arg(state.done).arg(state.total));
            if (state.running && state.done == 0) {
                QCOMPARE(titles(), (QStringList{u"Başlangıç"_s, u"Matrix"_s})); // the old texts stay meanwhile
            }
        });
        m_languages->setLanguage(u"en"_s);
        QVERIFY(matches().refreshState().running);
        QVERIFY(settle());

        verifyEnglish();
        QCOMPARE(steps, (QStringList{u"1 0/3"_s, u"1 1/3"_s, u"1 2/3"_s, u"1 3/3"_s, u"0 3/3"_s}));
        QVERIFY(value(u"SELECT overview FROM movies WHERE tmdb_id = 27205"_s) != overview);
        QCOMPARE(value(u"SELECT poster_file FROM movies WHERE tmdb_id = 27205"_s),
                 u"posters/inception_poster_en.jpg"_s);
        QCOMPARE(value(u"SELECT poster_file FROM series"_s), u"posters/breaking_bad_poster_en.jpg"_s);
        QCOMPARE(untouched(), before);
        QCOMPARE(m_server->requestCount(u"/search/movie"_s), 2); // the first match only
        QCOMPARE(QSettings(settingsFile(), QSettings::IniFormat).value(u"subtitles/languages"_s).toStringList(),
                 QStringList{u"tr"_s});

        // Nothing left to do: no request at the next start.
        m_server->clearRequests();
        start();
        QVERIFY(settle());
        QCOMPARE(m_server->requestCount(), 0);
    }

    void withoutNetworkTheNextStartRefreshes()
    {
        start();
        fillLibrary();
        const QStringList before = untouched();
        m_server.reset();
        m_languages->setLanguage(u"en"_s);
        QVERIFY(settle());
        QVERIFY(!matches().refreshState().running);
        QCOMPARE(titles(), (QStringList{u"Başlangıç"_s, u"Matrix"_s}));
        QCOMPARE(languages(), QStringList{u"tr-TR"_s});
        QCOMPARE(untouched(), before);

        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
        m_port = m_server->port();
        start();
        QVERIFY(settle());
        verifyEnglish();
        QCOMPARE(untouched(), before);
    }

    void withoutKeyAValidKeyRefreshes()
    {
        start();
        fillLibrary();
        start(QString());
        m_languages->setLanguage(u"en"_s);
        QVERIFY(settle());
        QCOMPARE(titles(), (QStringList{u"Başlangıç"_s, u"Matrix"_s}));

        const auto outcome = awaitResult(m_context->tmdbKeys().saveAndTest(kKey));
        QCOMPARE(outcome, std::optional(TmdbKeyProvider::SaveOutcome::Verified));
        QVERIFY(QTest::qWaitFor([this] { return languages() == QStringList{u"en-US"_s}; }, kWaitMs));
        QVERIFY(settle());
        verifyEnglish();
    }

    void anInterruptedRefreshGoesOnWithTheRest()
    {
        start();
        fillLibrary();
        m_languages->setLanguage(u"en"_s);
        QVERIFY(QTest::qWaitFor([this] { return matches().refreshState().done == 1; }, kWaitMs));
        stop(); // the application closes
        m_server->clearRequests();
        start();
        QCOMPARE(languages(), (QStringList{u"en-US"_s, u"tr-TR"_s}));
        QVERIFY(settle());
        verifyEnglish();
        QCOMPARE(m_server->requestCount(u"/movie/27205"_s) + m_server->requestCount(u"/movie/603"_s), 1);
    }

    void backToTheFirstLanguageMeanwhile()
    {
        start();
        fillLibrary();
        const QStringList genresBefore = genres();
        m_languages->setLanguage(u"en"_s);
        QVERIFY(QTest::qWaitFor([this] { return matches().refreshState().done == 1; }, kWaitMs));
        m_languages->setLanguage(u"tr"_s);
        QVERIFY(settle());
        QCOMPARE(titles(), (QStringList{u"Başlangıç"_s, u"Matrix"_s}));
        QCOMPARE(languages(), QStringList{u"tr-TR"_s});
        QCOMPARE(genres(), genresBefore);
    }

    // T-017 review: a grid sorted by titles in another language is reset instead of moving its rows one by one.
    void manyMovedRowsResetTheModel()
    {
        NumberModel model;
        model.rows.resize(2'000);
        std::iota(model.rows.begin(), model.rows.end(), 0);
        QList<int> next = model.rows;
        std::ranges::reverse(next);
        const QList<int> before = model.rows;
        QVERIFY(!model.update(next));
        QCOMPARE(model.rows, before);

        next = before;
        next.move(1'500, 3);
        next.move(10, 1'999); // one move down, not 1,989 moves up
        next.removeAt(50);
        next.insert(700, 5'000);
        QSignalSpy moved(&model, &QAbstractItemModel::rowsMoved);
        QVERIFY(model.update(next));
        QCOMPARE(model.rows, next);
        QCOMPARE(moved.count(), 2);

        // Any order ends up right, with a tester watching the signals.
        const QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QRandomGenerator random(31);
        for (int round = 0; round < 50; ++round) {
            QList<int> shuffled = model.rows.first(std::min<qsizetype>(model.rows.size(), 60));
            std::shuffle(shuffled.begin(), shuffled.end(), random);
            shuffled.remove(0, 5);
            for (int i = 0; i < 5; ++i) {
                shuffled.insert(random.bounded(static_cast<int>(shuffled.size())), 10'000 + (round * 5) + i);
            }
            if (!model.update(shuffled)) {
                QCOMPARE(round, 0); // most of the rows went
                model.rows = shuffled;
            }
            QCOMPARE(model.rows, shuffled);
        }
    }

    void twoThousandMovies()
    {
        constexpr int kMovies = 2'000;
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(database.has_value());
        LibraryFixtureBuilder builder(**database);
        const qint64 folder = builder.addFolder(m_dir->path() + u"/fs"_s);
        QVERIFY((*database)->execute(u"BEGIN"_s));
        for (int i = 1; i <= kMovies; ++i) {
            LibraryFixtureBuilder::File file;
            file.folderId = folder;
            file.relPath = u"%1.mkv"_s.arg(i);
            file.matchState = u"matched"_s;
            file.movieId = builder.addMovie(u"Film %1"_s.arg(i), 2000);
            QVERIFY(builder.addFile(file) > 0);
        }
        QVERIFY((*database)->execute(u"UPDATE movies SET meta_language = 'tr-TR'"_s));
        QVERIFY((*database)->execute(u"COMMIT"_s));

        CannedNetwork network;
        const QString base = u"http://127.0.0.1:1"_s;
        HttpClient::Options options;
        options.retryAfterUnit = 20ms;
        HttpClient http(network, options);
        TmdbClient tmdb(http, TmdbClient::Endpoints{.apiBase = QUrl(base), .imageBase = QUrl(base + u"/img/"_s)},
                        nullptr, 10'000);
        InMemorySecretStore secrets;
        secrets.setValues({{SecretStore::kTmdbApiKey.toString(), kKey}});
        TmdbKeyProvider keys(secrets, tmdb, QString());
        ImageCache images(http, tmdb, m_dir->dataFilePath(u"images"_s));
        MatchService service(**database, tmdb, images, keys, nullptr, m_clock,
                             MatchService::Options{.language = [] { return u"en"_s; }, .followTriggers = true});

        // The longest time the event loop did not turn.
        QElapsedTimer sinceTick;
        qint64 longest = 0;
        QTimer ticker;
        connect(&ticker, &QTimer::timeout, this, [&] { longest = std::max(longest, sinceTick.restart()); });
        QSignalSpy finished(&service, &MatchService::runFinished);
        keys.load();
        sinceTick.start();
        ticker.start(5);
        QVERIFY(finished.wait(120'000)); // a real event loop: qWaitFor() sleeps 10 ms between two rounds
        ticker.stop();

        QVERIFY(finished.first().first().toBool());
        QCOMPARE(service.refreshState().done, kMovies);
        auto query = (*database)->execute(
            u"SELECT (SELECT COUNT(*) FROM movies WHERE meta_language = 'en-US' AND title LIKE 'Movie %'), "
            u"(SELECT COUNT(*) FROM media_files WHERE match_state = 'matched')"_s);
        QVERIFY(query && query->next());
        QCOMPARE(query->value(0).toInt(), kMovies);
        QCOMPARE(query->value(1).toInt(), kMovies);
        qInfo() << "longest gap of the event loop:" << longest << "ms";
        QVERIFY2(longest < 250, qPrintable(u"the main thread was blocked for %1 ms"_s.arg(longest)));
    }
};

QTEST_GUILESS_MAIN(TestMetadataRefresh)
#include "tst_metadata_refresh.moc"
