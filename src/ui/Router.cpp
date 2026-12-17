// SPDX-License-Identifier: GPL-3.0-or-later
#include "Router.h"

#include "PlayRequest.h"
#include "UiLog.h"

#include <QStringList>

#include <ranges>

namespace {

const QStringList kBrowseModes{QStringLiteral("movies"), QStringLiteral("series"), QStringLiteral("genre"),
                               QStringLiteral("search")};
const QStringList kSettingsSections{QStringLiteral("general"), QStringLiteral("library"), QStringLiteral("tmdb"),
                                    QStringLiteral("subtitles"), QStringLiteral("about")};

Router::Entry homeEntry()
{
    return {.page = Router::Page::Home, .properties = {}};
}

Router::Entry playerEntry(const PlayRequest &request)
{
    return {.page = Router::Page::Player,
            .properties = {{QStringLiteral("filePath"), request.filePath},
                           {QStringLiteral("startPosition"), request.startSeconds},
                           {QStringLiteral("title"), request.title},
                           {QStringLiteral("fileId"), request.fileId}}};
}

bool isSection(Router::Page page)
{
    switch (page) {
    case Router::Page::Home:
    case Router::Page::Browse:
    case Router::Page::Unmatched:
    case Router::Page::Settings:
        return true;
    default:
        return false;
    }
}

QString tabOf(const Router::Entry &entry)
{
    switch (entry.page) {
    case Router::Page::Home:
        return QStringLiteral("home");
    case Router::Page::Browse: {
        const QString mode = entry.properties.value(QStringLiteral("mode")).toString();
        return mode == QLatin1String("movies") || mode == QLatin1String("series") ? mode : QString();
    }
    case Router::Page::Unmatched:
        return QStringLiteral("unmatched");
    case Router::Page::Settings:
        return QStringLiteral("settings");
    default:
        return {};
    }
}

} // namespace

Router::Router(QObject *parent)
    : QObject(parent)
{}

Router::~Router() = default;

void Router::start(const QString &initialFile)
{
    QList<Entry> target{homeEntry()};
    if (!initialFile.isEmpty()) {
        target.append(playerEntry({.filePath = initialFile}));
    }
    setStack(target);
}

void Router::goHome()
{
    setStack({homeEntry()});
}

bool Router::openBrowse(const QString &mode, const QString &argument)
{
    if (!kBrowseModes.contains(mode)) {
        qCWarning(lcUi) << "openBrowse: unknown mode" << mode;
        return false;
    }
    setStack({homeEntry(),
              {.page = Page::Browse,
               .properties = {{QStringLiteral("mode"), mode}, {QStringLiteral("argument"), argument}}}});
    return true;
}

void Router::openMovie(qint64 id)
{
    pushDetail({.page = Page::Movie, .properties = {{QStringLiteral("itemId"), id}}});
}

void Router::openSeries(qint64 id)
{
    pushDetail({.page = Page::Series, .properties = {{QStringLiteral("itemId"), id}}});
}

void Router::replaceItem(qint64 id, bool series)
{
    QList<Entry> target = m_stack;
    if (currentPage() == Page::Movie || currentPage() == Page::Series) {
        target.removeLast();
    }
    target.append({.page = series ? Page::Series : Page::Movie, .properties = {{QStringLiteral("itemId"), id}}});
    setStack(target);
}

void Router::openUnmatched()
{
    setStack({homeEntry(), {.page = Page::Unmatched, .properties = {}}});
}

void Router::openSettings(const QString &section)
{
    const QString effective = kSettingsSections.contains(section) ? section : kSettingsSections.constFirst();
    if (currentPage() == Page::Settings) {
        // Section navigation inside the open settings page: the page stays (no push), only its section changes.
        const QString key = QStringLiteral("section");
        if (m_stack.last().properties.value(key).toString() != effective) {
            m_stack.last().properties.insert(key, effective);
            emit settingsSectionChanged(effective);
            emit currentChanged();
        }
        return;
    }
    setStack({homeEntry(), {.page = Page::Settings, .properties = {{QStringLiteral("section"), effective}}}});
}

void Router::play(const PlayRequest &request)
{
    const Entry entry = playerEntry(request);
    if (currentPage() == Page::Player && m_stack.constLast() != entry) {
        m_stack.last() = entry;
        emit playerFileChanged(entry.properties);
        emit currentChanged();
        return;
    }
    pushDetail(entry);
}

void Router::playFile(const QString &filePath)
{
    play({.filePath = filePath});
}

qsizetype Router::searchIndex() const
{
    for (qsizetype i = 0; i < m_stack.size(); ++i) {
        const Entry &entry = m_stack.at(i);
        if (entry.page == Page::Browse && entry.properties.value(QStringLiteral("mode")) == QLatin1String("search")) {
            return i;
        }
    }
    return -1;
}

void Router::openSearch()
{
    QList<Entry> target = m_stack.isEmpty() ? QList<Entry>{homeEntry()} : m_stack;
    if (const qsizetype open = searchIndex(); open >= 0) {
        target.resize(open + 1);
    } else {
        target.append({.page = Page::Browse,
                       .properties = {{QStringLiteral("mode"), QStringLiteral("search")},
                                      {QStringLiteral("argument"), QString()}}});
    }
    setStack(target);
}

bool Router::closeSearch()
{
    const qsizetype open = searchIndex();
    if (open <= 0) {
        return false;
    }
    setStack(m_stack.first(open));
    return true;
}

bool Router::back()
{
    if (m_stack.size() <= 1) {
        return false;
    }
    m_stack.removeLast();
    emit popRequested(static_cast<int>(m_stack.size()));
    emit currentChanged();
    return true;
}

QList<Router::Entry> Router::stack() const
{
    return m_stack;
}

Router::Page Router::currentPage() const
{
    return m_stack.isEmpty() ? Page::None : m_stack.constLast().page;
}

QVariantMap Router::currentProperties() const
{
    return m_stack.isEmpty() ? QVariantMap() : m_stack.constLast().properties;
}

QString Router::activeTab() const
{
    // The section the current page was opened from (a movie opened from the Movies grid keeps "movies").
    if (currentPage() == Page::Player) {
        return {};
    }
    for (const Entry &entry : std::views::reverse(m_stack)) {
        if (isSection(entry.page)) {
            return tabOf(entry);
        }
    }
    return {};
}

int Router::depth() const
{
    return static_cast<int>(m_stack.size());
}

bool Router::canGoBack() const
{
    return m_stack.size() > 1;
}

bool Router::topBarVisible() const
{
    return currentPage() != Page::Player;
}

QUrl Router::pageUrl(Page page)
{
    QString file;
    switch (page) {
    case Page::Home:
        file = QStringLiteral("HomePage.qml");
        break;
    case Page::Browse:
        file = QStringLiteral("BrowsePage.qml");
        break;
    case Page::Movie:
        file = QStringLiteral("MovieDetailPage.qml");
        break;
    case Page::Series:
        file = QStringLiteral("SeriesDetailPage.qml");
        break;
    case Page::Unmatched:
        file = QStringLiteral("UnmatchedPage.qml");
        break;
    case Page::Settings:
        file = QStringLiteral("SettingsPage.qml");
        break;
    case Page::Player:
        file = QStringLiteral("PlayerScreen.qml");
        break;
    case Page::None:
        return {};
    }
    return {QStringLiteral("qrc:/qt/qml/Makara/pages/") + file};
}

void Router::pushDetail(const Entry &entry)
{
    if (!m_stack.isEmpty() && m_stack.constLast() == entry) {
        return;
    }
    QList<Entry> target = m_stack.isEmpty() ? QList<Entry>{homeEntry()} : m_stack;
    if (target.constLast().page == Page::Player) {
        target.removeLast();
    }
    if (target.isEmpty() || target.constLast() != entry) {
        target.append(entry);
    }
    setStack(target);
}

void Router::setStack(const QList<Entry> &target)
{
    // Keep the common bottom of the stack alive (e.g. Home with its scroll position), replace the rest.
    qsizetype common = 0;
    while (common < m_stack.size() && common < target.size() && m_stack.at(common) == target.at(common)) {
        ++common;
    }
    if (common == m_stack.size() && common == target.size()) {
        return;
    }
    if (common < m_stack.size()) {
        m_stack.resize(common);
        emit popRequested(static_cast<int>(common));
    }
    for (qsizetype i = common; i < target.size(); ++i) {
        m_stack.append(target.at(i));
        emit pushRequested(pageUrl(target.at(i).page), target.at(i).properties);
    }
    qCDebug(lcUi) << "navigation: depth" << m_stack.size() << "page" << currentPage();
    emit currentChanged();
}
