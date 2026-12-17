// SPDX-License-Identifier: GPL-3.0-or-later
// T-041 (US-029, NFR-13 i): LibraryQueries::searchItems (case, accents and Turkish letters make no difference, title
// and original title, pending items by their parsed title) and the search of BrowseViewModel: from 2 characters on the
// results open on the current page, an empty text or leaving them empties the field.
#include "AppContext.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/LibraryQueries.h"
#include "ui/BrowseViewModel.h"
#include "ui/GridModel.h"
#include "ui/Router.h"

#include <QDir>
#include <QFileInfo>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

class TestLibrarySearch : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<AppContext> m_context;
    qint64 m_folderId = 0;

    Database &database() const { return m_context->database(); }
    BrowseViewModel &browse() const { return m_context->browse(); }
    Router &router() const { return m_context->router(); }

    void addMovie(const QString &title, const QString &originalTitle = {}, bool pending = false, bool missing = false)
    {
        LibraryFixtureBuilder builder(database());
        LibraryFixtureBuilder::File file;
        file.folderId = m_folderId;
        file.relPath = title + u".mkv"_s;
        file.parsedTitle = title;
        file.missing = missing;
        if (!pending) {
            file.matchState = u"matched"_s;
            file.movieId = builder.addMovie(title, 2000);
            auto query = database().prepare(u"UPDATE movies SET original_title = ? WHERE id = ?"_s);
            QVERIFY(query.has_value());
            query->addBindValue(originalTitle);
            query->addBindValue(*file.movieId);
            QVERIFY(Database::exec(*query).has_value());
        }
        QVERIFY(builder.addFile(file) > 0);
    }

    void addSeries(const QString &title)
    {
        LibraryFixtureBuilder builder(database());
        LibraryFixtureBuilder::File file;
        file.folderId = m_folderId;
        file.relPath = title + u"/S01E01.mkv"_s;
        file.matchState = u"matched"_s;
        file.parsedKind = u"episode"_s;
        file.parsedTitle = title;
        file.seriesGroupKey = title;
        file.episodeId = builder.addEpisode(builder.addSeries(title, 2010), 1, 1);
        QVERIFY(builder.addFile(file) > 0);
    }

    static QStringList titles(const QList<GridItem> &items)
    {
        QStringList out;
        for (const GridItem &grid : items) {
            out.append(grid.item.title);
        }
        out.sort();
        return out;
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        auto opened = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(opened.has_value());
        m_context = std::make_unique<AppContext>(AppContext::Parts{
            .database = std::move(*opened),
            .volumes = std::make_unique<FakeVolumeSource>(),
            .settingsFile = m_dir->configFilePath(u"makara.conf"_s),
            .subtitlesDir = m_dir->dataFilePath(u"subtitles"_s),
            .scanAddedFolders = false,
            .tmdbEndpoints = TmdbClient::Endpoints{.apiBase = QUrl(u"http://127.0.0.1:9/tmdb/3"_s),
                                                   .imageBase = QUrl(u"http://127.0.0.1:9/tmdb-img/"_s)},
            .secrets = std::make_unique<InMemorySecretStore>(),
            .tmdbEnvironmentKey = QString(),
            .imagesDir = m_dir->dataFilePath(u"images"_s),
            .metadataLanguage = [] { return u"en"_s; },
            .autoMatch = false,
        });
        const QString folder = QDir(m_dir->path()).filePath(u"Arsiv"_s);
        QVERIFY(QDir().mkpath(folder));
        m_folderId = LibraryFixtureBuilder(database()).addFolder(QFileInfo(folder).canonicalFilePath());
        m_context->folders().refresh();
        m_context->router().start();
    }

    void cleanup()
    {
        m_context.reset();
        m_dir.reset();
    }

    void finds_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QStringList>("expected");
        QTest::newRow("case") << u"inception"_s << QStringList{u"Inception"_s};
        QTest::newRow("Turkish letters") << u"isik"_s << QStringList{u"ışık"_s};
        QTest::newRow("Turkish capitals") << u"IŞIK"_s << QStringList{u"ışık"_s};
        QTest::newRow("original title") << u"spirited"_s << QStringList{u"Ruhların Kaçışı"_s};
        QTest::newRow("movie and series, pending")
            << u"dune"_s << QStringList{u"Dune"_s, u"Dune Pending"_s, u"Dune: Prophecy"_s};
        QTest::newRow("missing file") << u"gone"_s << QStringList{};
        QTest::newRow("no wildcards") << u"%"_s << QStringList{};
        QTest::newRow("blank") << u"  "_s << QStringList{};
    }

    void finds()
    {
        QFETCH(QString, text);
        QFETCH(QStringList, expected);
        addMovie(u"Inception"_s);
        addMovie(u"Kuzey Işığı"_s);
        addMovie(u"ışık"_s);
        addMovie(u"Ruhların Kaçışı"_s, u"Spirited Away"_s);
        addMovie(u"Dune"_s);
        addMovie(u"Dune Pending"_s, {}, true);
        addSeries(u"Dune: Prophecy"_s);
        addMovie(u"Gone"_s, {}, false, true);
        const auto items = LibraryQueries(database()).searchItems(text);
        QVERIFY2(items.has_value(), items ? "" : qPrintable(items.error().detail));
        expected.sort();
        QCOMPARE(titles(*items), expected);
    }

    void searchFollowsTheText()
    {
        addMovie(u"Alpha"_s);
        addMovie(u"Alpine"_s);
        router().openBrowse(u"movies"_s);
        browse().search(u"a"_s); // too short
        QCOMPARE(browse().searchText(), u"a"_s);
        QVERIFY(!router().searchOpen());
        browse().search(u"al"_s);
        QVERIFY(router().searchOpen());
        QCOMPARE(browse().searchQuery(), u"al"_s);
        QCOMPARE(browse().results()->rowCount(), 2);
        browse().search(u"alpi "_s);
        QCOMPARE(browse().searchQuery(), u"alpi"_s);
        QCOMPARE(browse().searchText(), u"alpi "_s);
        QCOMPARE(browse().results()->rowCount(), 1);
        browse().search(u"a"_s); // the last results stay
        QCOMPARE(browse().results()->rowCount(), 1);
        browse().search({});
        QVERIFY(!router().searchOpen());
        QCOMPARE(router().activeTab(), u"movies"_s);
        QCOMPARE(browse().searchQuery(), QString());

        // The results follow the library, and the text goes when they are left.
        browse().search(u"al"_s);
        addMovie(u"Alps"_s);
        browse().refresh();
        QCOMPARE(browse().results()->rowCount(), 3);
        QVERIFY(browse().open(u"search"_s, 0));
        QCOMPARE(router().currentPage(), Router::Page::Movie);
        QCOMPARE(browse().searchText(), u"al"_s);
        QVERIFY(router().back());
        QVERIFY(router().searchOpen());
        router().goHome();
        QCOMPARE(browse().searchText(), QString());
        browse().search(u"a"_s);
        browse().closeSearch();
        QCOMPARE(browse().searchText(), QString());
    }
};

QTEST_MAIN(TestLibrarySearch)
#include "tst_library_search.moc"
