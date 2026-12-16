// SPDX-License-Identifier: GPL-3.0-or-later
// T-016 performance (NFR-03): with a warm cache, opening Home on a 2,000-item library (1,700 movies + 300 series,
// 5,000 files) takes <= 2 s from building the application graph (Home's first query) and loading HomePage.qml until
// the "Recently added" shelf is filled. The second run is the measured one (warm SQLite page cache / QML type cache).
#include "AppContext.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "platform/LanguageManager.h"
#include "ui/HomeViewModel.h"
#include "ui/Router.h"

#include <QDir>
#include <QElapsedTimer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QtTest>

#include <memory>

Q_IMPORT_QML_PLUGIN(MakaraPlugin)

using namespace Qt::StringLiterals;

namespace {

constexpr int kMovies = 1'700;
constexpr int kSeries = 300;
constexpr int kFiles = 5'000;
constexpr qint64 kBudgetMs = 2'000;

} // namespace

class TestHomePerf : public QObject
{
    Q_OBJECT

private:
    TempDataDir m_dir;
    // The translations, as in the application (Home's texts are real ones).
    LanguageManager m_languages{LanguageManager::Options{.settingsFile = m_dir.configFilePath(u"makara.conf"_s)}};

    int m_banners = 0; // disk strips of the Home opened last

    QString databasePath() const { return m_dir.dataFilePath(u"library.sqlite"_s); }

    std::unique_ptr<AppContext> openContext()
    {
        auto database = Database::open(databasePath());
        if (!database) {
            return nullptr;
        }
        return std::make_unique<AppContext>(AppContext::Parts{
            .database = std::move(*database),
            .volumes = std::make_unique<FakeVolumeSource>(),
            .settingsFile = m_dir.configFilePath(u"makara.conf"_s),
            .subtitlesDir = m_dir.dataFilePath(u"subtitles"_s),
            .scanAddedFolders = false,
            .tmdbEndpoints = TmdbClient::Endpoints{.apiBase = QUrl(u"http://127.0.0.1:9/tmdb/3"_s),
                                                   .imageBase = QUrl(u"http://127.0.0.1:9/tmdb-img/"_s)},
            .secrets = std::make_unique<InMemorySecretStore>(),
            .tmdbEnvironmentKey = QString(),
            .imagesDir = m_dir.dataFilePath(u"images"_s),
            .metadataLanguage = [] { return u"en"_s; },
            .autoMatch = false,
        });
    }

    // Graph + HomePage.qml until the shelf has its 20 posters; returns the elapsed milliseconds (-1 on failure).
    qint64 openHome()
    {
        QElapsedTimer timer;
        timer.start();
        std::unique_ptr<AppContext> context = openContext();
        if (!context) {
            return -1;
        }
        AppContext::setCurrent(context.get());
        qint64 elapsed = -1;
        {
            QQmlEngine engine;
            QQmlComponent component(&engine, Router::pageUrl(Router::Page::Home));
            std::unique_ptr<QObject> page(component.create());
            if (!page) {
                qWarning() << component.errors();
            } else {
                QObject *shelf = page->property("recentShelf").value<QObject *>();
                if (shelf && QTest::qWaitFor([shelf] { return shelf->property("count").toInt() == 20; }, 10'000)) {
                    elapsed = timer.elapsed();
                }
                m_banners = context->home().banners()->rowCount();
                if (page->property("mode").toString() != u"home"_s) {
                    elapsed = -1;
                }
            }
        }
        AppContext::setCurrent(nullptr);
        return elapsed;
    }

private slots:
    void initTestCase()
    {
        LanguageManager::setCurrent(&m_languages);
        auto database = Database::open(databasePath());
        QVERIFY(database.has_value());
        LibraryFixtureBuilder fixture(**database);
        const QString folder = QDir(m_dir.path()).filePath(u"Arsiv"_s);
        QVERIFY(QDir().mkpath(folder));
        const qint64 folderId = fixture.addFolder(QFileInfo(folder).canonicalFilePath());
        QVERIFY(folderId > 0);
        QElapsedTimer build;
        build.start();
        QVERIFY(fixture.buildMatchedLibrary(folderId, kMovies, kSeries, kFiles, 1'700'000'000));
        qInfo() << "fixture: 2,000 items / 5,000 files written in" << build.elapsed() << "ms";
    }

    void homeOpensWithinTwoSeconds()
    {
        const qint64 cold = openHome();
        QVERIFY(cold >= 0);
        const qint64 warm = openHome();
        QVERIFY(warm >= 0);
        qInfo() << "Home open (graph + HomePage.qml until the shelf is filled): first" << cold << "ms, warm" << warm
                << "ms (budget" << kBudgetMs << "ms)";
        QVERIFY2(warm <= kBudgetMs, qPrintable(u"warm open took %1 ms"_s.arg(warm)));
    }

    // T-032 (US-021): the same library while its folder cannot be reached.
    void offlineHomeOpensWithinTwoSeconds()
    {
        const QString folder = QDir(m_dir.path()).filePath(u"Arsiv"_s);
        QVERIFY(QDir().rename(folder, folder + u"-away"_s));
        const auto back = qScopeGuard([&folder] { QDir().rename(folder + u"-away"_s, folder); });
        QVERIFY(openHome() >= 0);
        const qint64 warm = openHome();
        QVERIFY(warm >= 0);
        QCOMPARE(m_banners, 1);
        qInfo() << "Home open, disk not connected:" << warm << "ms";
        QVERIFY2(warm <= kBudgetMs, qPrintable(u"offline open took %1 ms"_s.arg(warm)));
    }

    // The queries alone, many times: what each library change costs while a scan or matching runs.
    void cleanupTestCase() { LanguageManager::setCurrent(nullptr); }

    void reloadCost()
    {
        std::unique_ptr<AppContext> context = openContext();
        QVERIFY(context);
        QElapsedTimer timer;
        timer.start();
        constexpr int kRounds = 20;
        for (int i = 0; i < kRounds; ++i) {
            context->home().refresh();
        }
        const qint64 each = timer.elapsed() / kRounds;
        QCOMPARE(context->home().itemCount(), kMovies + kSeries);
        QCOMPARE(context->home().recentModel()->rowCount(), 20);
        qInfo() << "Home reload:" << each << "ms";
        QVERIFY2(each <= 300, qPrintable(u"one reload took %1 ms"_s.arg(each)));
    }
};

QTEST_MAIN(TestHomePerf)
#include "tst_home_perf.moc"
