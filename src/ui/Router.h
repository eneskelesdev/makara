// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantMap>

struct PlayRequest;

// Page navigation of the application shell (US-005, US-007; architecture "Router"). The page stack is kept here, so
// navigation is testable without QML; Main.qml mirrors it in a StackView through two signals:
//
//     Connections { target: Router
//         function onPopRequested(depth) { ... pop until `depth` pages remain ... }
//         function onPushRequested(url, properties) { stack.push(url, properties) } }
//
// Pages below the top stay alive in the StackView, so back() returns to the previous page with its scroll position.
// Stack shape: Home is always the root; a top-level section (Browse, Unmatched, Settings) sits directly on Home;
// detail pages and the player are pushed on top of whatever is open. The player is never below another page (it would
// go on playing there): opening a detail page from the player replaces it.
class Router : public QObject
{
    Q_OBJECT

    // "home", "movies", "series", "unmatched", "settings" or "" (search / genre grid, player): the top bar's active
    // tab.
    Q_PROPERTY(QString activeTab READ activeTab NOTIFY currentChanged FINAL)
    Q_PROPERTY(Page currentPage READ currentPage NOTIFY currentChanged FINAL)
    Q_PROPERTY(int depth READ depth NOTIFY currentChanged FINAL)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY currentChanged FINAL)
    // false while the player covers the shell (docs/03-design.md: the player has no top bar).
    Q_PROPERTY(bool topBarVisible READ topBarVisible NOTIFY currentChanged FINAL)

public:
    enum class Page : quint8 {
        None,
        Home,
        Browse,    // properties: mode ("movies" | "series" | "genre" | "search"), argument
        Movie,     // itemId
        Series,    // itemId
        Unmatched, //
        Settings,  // section ("general" | "library" | "tmdb" | "subtitles" | "about")
        Player,    // filePath, startPosition (seconds), title (empty: the file name), fileId (0: no library file)
    };
    Q_ENUM(Page)

    struct Entry
    {
        Page page = Page::None;
        QVariantMap properties;

        friend bool operator==(const Entry &, const Entry &) = default;
    };

    explicit Router(QObject *parent = nullptr);
    ~Router() override;

    Router(const Router &) = delete;
    Router &operator=(const Router &) = delete;

    // Resets the stack to Home; with a file (command line) the player opens on top of it.
    Q_INVOKABLE void start(const QString &initialFile = {});

    Q_INVOKABLE void goHome();
    // Unknown modes are ignored (returns false).
    Q_INVOKABLE bool openBrowse(const QString &mode, const QString &argument = {});
    Q_INVOKABLE void openMovie(qint64 id);
    Q_INVOKABLE void openSeries(qint64 id);
    Q_INVOKABLE void openUnmatched();
    // The detail page on top makes way for the item its file belongs to now ("Fix match").
    void replaceItem(qint64 id, bool series);
    // Unknown or empty section = "general". With the settings page on top only its section changes (no new page):
    // settingsSectionChanged(section) tells the page to switch.
    Q_INVOKABLE void openSettings(const QString &section = {});
    // Opens a file in the player at the request's start position. A player on top stays and gets the file
    // (playerFileChanged), so it keeps its full screen.
    void play(const PlayRequest &request);
    // Plays a file that is not from the library ("Open file"), from the beginning.
    Q_INVOKABLE void playFile(const QString &filePath);
    // The search results (US-029) open on top of the current page, so leaving them returns to it; results that are open
    // already come back to the top. closeSearch(): pops them with everything above; false if there are none.
    void openSearch();
    bool closeSearch();
    [[nodiscard]] bool searchOpen() const { return searchIndex() >= 0; }
    // Pops the top page; false (nothing happens) on the root page.
    Q_INVOKABLE bool back();

    [[nodiscard]] QList<Entry> stack() const;
    [[nodiscard]] Page currentPage() const;
    [[nodiscard]] QVariantMap currentProperties() const;
    [[nodiscard]] QString activeTab() const;
    [[nodiscard]] int depth() const;
    [[nodiscard]] bool canGoBack() const;
    [[nodiscard]] bool topBarVisible() const;

    // QML file of a page inside the Makara module (qrc:/qt/qml/Makara/pages/...).
    [[nodiscard]] static QUrl pageUrl(Page page);

signals:
    // The StackView pops until `depth` pages remain (0 = empty).
    void popRequested(int depth);
    void pushRequested(const QUrl &url, const QVariantMap &properties);
    void currentChanged();
    // The open player page goes on with another file (play() while Player is the current page).
    void playerFileChanged(const QVariantMap &properties);
    // The open settings page switches to `section` (openSettings while Settings is the current page).
    void settingsSectionChanged(const QString &section);

private:
    void setStack(const QList<Entry> &target);
    void pushDetail(const Entry &entry);
    [[nodiscard]] qsizetype searchIndex() const; // in the stack; -1 = not open

    QList<Entry> m_stack;
};
