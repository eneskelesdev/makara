// SPDX-License-Identifier: GPL-3.0-or-later
// T-008: Router page stack (US-005, US-007): sections reset the stack onto Home, details and the player are pushed,
// back() pops, and the StackView is driven only by popRequested / pushRequested.
#include "ui/PlayRequest.h"
#include "ui/Router.h"

#include <QSignalSpy>
#include <QtTest>

namespace {

using Page = Router::Page;

QList<Page> pages(const Router &router)
{
    QList<Page> result;
    for (const Router::Entry &entry : router.stack()) {
        result.append(entry.page);
    }
    return result;
}

QString fileOf(const QUrl &url)
{
    return url.fileName();
}

} // namespace

class TestRouter : public QObject
{
    Q_OBJECT

private slots:
    void startsEmptyUntilStarted()
    {
        Router router;
        QCOMPARE(router.depth(), 0);
        QCOMPARE(router.currentPage(), Page::None);
        QVERIFY(!router.canGoBack());
        QVERIFY(!router.back());
    }

    void startPushesHome()
    {
        Router router;
        QSignalSpy pushes(&router, &Router::pushRequested);
        QSignalSpy pops(&router, &Router::popRequested);
        router.start();
        QCOMPARE(pages(router), QList<Page>{Page::Home});
        QCOMPARE(pushes.size(), 1);
        QCOMPARE(fileOf(pushes.at(0).at(0).toUrl()), QStringLiteral("HomePage.qml"));
        QCOMPARE(pops.size(), 0);
        QCOMPARE(router.activeTab(), QStringLiteral("home"));
        QVERIFY(router.topBarVisible());
    }

    // `makara <video>`: the player opens directly, on top of Home (back leads to Home).
    void startWithFileOpensThePlayerOnHome()
    {
        Router router;
        QSignalSpy pushes(&router, &Router::pushRequested);
        router.start(QStringLiteral("/x/film.mkv"));
        QCOMPARE(pages(router), (QList<Page>{Page::Home, Page::Player}));
        QCOMPARE(pushes.size(), 2);
        QCOMPARE(fileOf(pushes.at(1).at(0).toUrl()), QStringLiteral("PlayerScreen.qml"));
        QCOMPARE(pushes.at(1).at(1).toMap().value(QStringLiteral("filePath")).toString(),
                 QStringLiteral("/x/film.mkv"));
        QVERIFY(!router.topBarVisible());
        QCOMPARE(router.activeTab(), QString());
        QVERIFY(router.back());
        QCOMPARE(pages(router), QList<Page>{Page::Home});
        QVERIFY(router.topBarVisible());
    }

    void sectionsSitOnHome_data()
    {
        QTest::addColumn<QString>("action");
        QTest::addColumn<Page>("page");
        QTest::addColumn<QString>("tab");
        QTest::addColumn<QString>("file");
        QTest::newRow("movies") << "movies" << Page::Browse << "movies" << "BrowsePage.qml";
        QTest::newRow("series") << "series" << Page::Browse << "series" << "BrowsePage.qml";
        QTest::newRow("unmatched") << "unmatched" << Page::Unmatched << "unmatched" << "UnmatchedPage.qml";
        QTest::newRow("settings") << "settings" << Page::Settings << "settings" << "SettingsPage.qml";
    }

    void sectionsSitOnHome()
    {
        QFETCH(QString, action);
        QFETCH(Page, page);
        QFETCH(QString, tab);
        QFETCH(QString, file);
        Router router;
        router.start();
        QSignalSpy pushes(&router, &Router::pushRequested);
        QSignalSpy changed(&router, &Router::currentChanged);
        if (action == QLatin1String("unmatched")) {
            router.openUnmatched();
        } else if (action == QLatin1String("settings")) {
            router.openSettings();
        } else {
            QVERIFY(router.openBrowse(action));
        }
        QCOMPARE(pages(router), (QList<Page>{Page::Home, page}));
        QCOMPARE(router.activeTab(), tab);
        QCOMPARE(pushes.size(), 1);
        QCOMPARE(fileOf(pushes.at(0).at(0).toUrl()), file);
        QCOMPARE(changed.size(), 1);
        QVERIFY(router.canGoBack());
    }

    // Switching sections replaces the section page but keeps Home (and its scroll position) alive.
    void switchingSectionsKeepsHome()
    {
        Router router;
        router.start();
        router.openBrowse(QStringLiteral("movies"));
        QSignalSpy pushes(&router, &Router::pushRequested);
        QSignalSpy pops(&router, &Router::popRequested);
        router.openBrowse(QStringLiteral("series"));
        QCOMPARE(pops.size(), 1);
        QCOMPARE(pops.at(0).at(0).toInt(), 1);
        QCOMPARE(pushes.size(), 1);
        QCOMPARE(pushes.at(0).at(1).toMap().value(QStringLiteral("mode")).toString(), QStringLiteral("series"));
        QCOMPARE(router.depth(), 2);
    }

    void sameSectionAgainDoesNothing()
    {
        Router router;
        router.start();
        router.openBrowse(QStringLiteral("movies"));
        QSignalSpy pushes(&router, &Router::pushRequested);
        QSignalSpy pops(&router, &Router::popRequested);
        QSignalSpy changed(&router, &Router::currentChanged);
        router.openBrowse(QStringLiteral("movies"));
        QCOMPARE(pushes.size() + pops.size() + changed.size(), 0);
    }

    void goHomePopsToTheRoot()
    {
        Router router;
        router.start();
        router.openBrowse(QStringLiteral("movies"));
        router.openMovie(7);
        QSignalSpy pushes(&router, &Router::pushRequested);
        QSignalSpy pops(&router, &Router::popRequested);
        router.goHome();
        QCOMPARE(pages(router), QList<Page>{Page::Home});
        QCOMPARE(pops.size(), 1);
        QCOMPARE(pops.at(0).at(0).toInt(), 1);
        QCOMPARE(pushes.size(), 0);
    }

    // A detail page opened from a grid is pushed on top of it; back returns to the grid (US-007).
    void detailsArePushedAndBackReturns()
    {
        Router router;
        router.start();
        router.openBrowse(QStringLiteral("movies"));
        QSignalSpy pushes(&router, &Router::pushRequested);
        QSignalSpy pops(&router, &Router::popRequested);
        router.openMovie(42);
        QCOMPARE(pages(router), (QList<Page>{Page::Home, Page::Browse, Page::Movie}));
        QCOMPARE(pushes.size(), 1);
        QCOMPARE(fileOf(pushes.at(0).at(0).toUrl()), QStringLiteral("MovieDetailPage.qml"));
        QCOMPARE(pushes.at(0).at(1).toMap().value(QStringLiteral("itemId")).toLongLong(), 42);
        QCOMPARE(pops.size(), 0);
        QCOMPARE(router.activeTab(), QStringLiteral("movies")); // the section it was opened from

        router.openSeries(9);
        QCOMPARE(router.currentPage(), Page::Series);
        QCOMPARE(router.currentProperties().value(QStringLiteral("itemId")).toLongLong(), 9);

        QVERIFY(router.back());
        QCOMPARE(pops.last().at(0).toInt(), 3);
        QVERIFY(router.back());
        QCOMPARE(router.currentPage(), Page::Browse);
        QCOMPARE(pops.last().at(0).toInt(), 2);
        QVERIFY(router.back());
        QCOMPARE(router.currentPage(), Page::Home);
        QVERIFY(!router.back()); // root: nothing happens
        QCOMPARE(router.depth(), 1);
    }

    void openingTheSameDetailTwiceDoesNothing()
    {
        Router router;
        router.start();
        router.openMovie(5);
        QSignalSpy pushes(&router, &Router::pushRequested);
        router.openMovie(5);
        QCOMPARE(pushes.size(), 0);
        router.openMovie(6);
        QCOMPARE(pushes.size(), 1);
        QCOMPARE(router.depth(), 3);
    }

    void detailWithoutStartGetsHomeBelow()
    {
        Router router;
        router.openMovie(1);
        QCOMPARE(pages(router), (QList<Page>{Page::Home, Page::Movie}));
    }

    void playerOnTopGoesOnWithAnotherFile()
    {
        Router router;
        router.start();
        router.openBrowse(QStringLiteral("movies"));
        router.playFile(QStringLiteral("/a.mkv"));
        QSignalSpy pushes(&router, &Router::pushRequested);
        QSignalSpy pops(&router, &Router::popRequested);
        QSignalSpy files(&router, &Router::playerFileChanged);
        router.playFile(QStringLiteral("/b.mkv"));
        router.playFile(QStringLiteral("/b.mkv")); // already there
        QCOMPARE(pages(router), (QList<Page>{Page::Home, Page::Browse, Page::Player}));
        QCOMPARE(pops.size(), 0);
        QCOMPARE(pushes.size(), 0);
        QCOMPARE(files.size(), 1);
        QCOMPARE(files.at(0).at(0).toMap().value(QStringLiteral("filePath")).toString(), QStringLiteral("/b.mkv"));
        QCOMPARE(router.currentProperties().value(QStringLiteral("filePath")).toString(), QStringLiteral("/b.mkv"));
        QVERIFY(router.back());
        QCOMPARE(router.currentPage(), Page::Browse);
    }

    // The player would go on playing below a detail page: it is replaced instead (T-022).
    void detailPageReplacesThePlayer()
    {
        Router router;
        router.start();
        router.openMovie(7);
        router.play({.filePath = QStringLiteral("/a.mkv"), .startSeconds = 12.5, .title = QStringLiteral("A")});
        QCOMPARE(router.currentProperties().value(QStringLiteral("startPosition")).toDouble(), 12.5);
        QCOMPARE(router.currentProperties().value(QStringLiteral("title")).toString(), QStringLiteral("A"));
        router.openSeries(3);
        QCOMPARE(pages(router), (QList<Page>{Page::Home, Page::Movie, Page::Series}));

        router.playFile(QStringLiteral("/b.mkv"));
        router.openSeries(3); // the page below the player: back to it, not a second one
        QCOMPARE(pages(router), (QList<Page>{Page::Home, Page::Movie, Page::Series}));
    }

    void browseModes()
    {
        Router router;
        router.start();
        QVERIFY(router.openBrowse(QStringLiteral("search"), QStringLiteral("isik")));
        QCOMPARE(router.activeTab(), QString()); // search results: no tab selected (design assumption 7)
        QCOMPARE(router.currentProperties().value(QStringLiteral("argument")).toString(), QStringLiteral("isik"));
        QVERIFY(router.openBrowse(QStringLiteral("genre"), QStringLiteral("Drama")));
        QCOMPARE(router.activeTab(), QString());

        QSignalSpy changed(&router, &Router::currentChanged);
        QVERIFY(!router.openBrowse(QStringLiteral("nonsense")));
        QCOMPARE(changed.size(), 0);
        QCOMPARE(router.currentProperties().value(QStringLiteral("mode")).toString(), QStringLiteral("genre"));
    }

    // T-041: the results open on the current page and leave it as it was.
    void searchOpensOnTopOfThePage()
    {
        Router router;
        router.start();
        router.openBrowse(QStringLiteral("movies"));
        router.openMovie(1);
        QVERIFY(!router.closeSearch());
        router.openSearch();
        QCOMPARE(pages(router), (QList<Page>{Page::Home, Page::Browse, Page::Movie, Page::Browse}));
        QCOMPARE(router.activeTab(), QString());
        QSignalSpy changed(&router, &Router::currentChanged);
        router.openSearch(); // open already
        QCOMPARE(changed.size(), 0);

        router.openMovie(2); // a result
        router.openSearch(); // typed again: back to the results
        QCOMPARE(router.depth(), 4);
        router.openMovie(2);
        QVERIFY(router.closeSearch());
        QCOMPARE(pages(router), (QList<Page>{Page::Home, Page::Browse, Page::Movie}));
        QCOMPARE(router.activeTab(), QStringLiteral("movies"));
        QVERIFY(!router.searchOpen());
    }

    void settingsSections()
    {
        Router router;
        router.start();
        router.openSettings(QStringLiteral("tmdb"));
        QCOMPARE(router.currentProperties().value(QStringLiteral("section")).toString(), QStringLiteral("tmdb"));
        router.openSettings(QStringLiteral("bogus"));
        QCOMPARE(router.currentProperties().value(QStringLiteral("section")).toString(), QStringLiteral("general"));
        router.openSettings();
        QCOMPARE(router.currentProperties().value(QStringLiteral("section")).toString(), QStringLiteral("general"));
        QCOMPARE(router.depth(), 2);
    }

    // T-010: with Settings on top, openSettings(section) switches the section of the open page (no pop / push).
    void settingsSectionChangesInPlace()
    {
        Router router;
        router.start();
        router.openSettings(QStringLiteral("general"));
        QSignalSpy pushed(&router, &Router::pushRequested);
        QSignalSpy popped(&router, &Router::popRequested);
        QSignalSpy section(&router, &Router::settingsSectionChanged);
        QSignalSpy changed(&router, &Router::currentChanged);

        router.openSettings(QStringLiteral("library"));
        QCOMPARE(pushed.size(), 0);
        QCOMPARE(popped.size(), 0);
        QCOMPARE(section.size(), 1);
        QCOMPARE(section.at(0).at(0).toString(), QStringLiteral("library"));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(router.currentProperties().value(QStringLiteral("section")).toString(), QStringLiteral("library"));
        QCOMPARE(router.depth(), 2);
        QCOMPARE(router.activeTab(), QStringLiteral("settings"));

        router.openSettings(QStringLiteral("library")); // same section: nothing
        QCOMPARE(section.size(), 1);
        QCOMPARE(changed.size(), 1);

        // From a page above Settings (e.g. the player, "Go to Settings") the stack is rebuilt as before.
        router.playFile(QStringLiteral("/tmp/a.mkv"));
        router.openSettings(QStringLiteral("subtitles"));
        QCOMPARE(router.currentPage(), Page::Settings);
        QCOMPARE(router.currentProperties().value(QStringLiteral("section")).toString(), QStringLiteral("subtitles"));
        QCOMPARE(router.depth(), 2);
        QCOMPARE(section.size(), 1);
        QVERIFY(pushed.size() >= 1);
    }

    void pageUrlsPointIntoTheModule()
    {
        for (const Page page :
             {Page::Home, Page::Browse, Page::Movie, Page::Series, Page::Unmatched, Page::Settings, Page::Player}) {
            const QUrl url = Router::pageUrl(page);
            QCOMPARE(url.scheme(), QStringLiteral("qrc"));
            QVERIFY2(url.path().startsWith(QStringLiteral("/qt/qml/Makara/pages/")), qPrintable(url.toString()));
        }
        QVERIFY(Router::pageUrl(Page::None).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestRouter)
#include "tst_router.moc"
