// SPDX-License-Identifier: GPL-3.0-or-later
#include "GridModel.h"

#include "library/FolderService.h"
#include "platform/LanguageManager.h"
#include "ui/LibraryPresentation.h"
#include "ui/RecentShelfModel.h"
#include "ui/UiLog.h"

#include <QCollator>
#include <QSet>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

// Identity of a row across reloads: a matched movie / series by id, a pending movie by parsed title + year, a pending
// series by its group key.
QString itemKey(const ShelfItem &item)
{
    const bool series = item.kind == ShelfItem::Kind::Series;
    if (!item.pending) {
        return (series ? u"s:"_s : u"m:"_s) + QString::number(item.itemId);
    }
    if (series) {
        return u"ps:"_s + item.groupKey;
    }
    return u"pm:"_s + (item.year ? QString::number(*item.year) : QString()) + u'\x1f' + item.title;
}

// Tie-break of equal sort values, so every order is total and stable over reloads.
bool identityLess(const ShelfItem &a, const ShelfItem &b)
{
    if (a.pending != b.pending) {
        return !a.pending;
    }
    if (a.itemId != b.itemId) {
        return a.itemId < b.itemId;
    }
    return itemKey(a) < itemKey(b);
}

// Above this share of inserted / removed rows a reload resets the model instead of updating rows one by one.
constexpr double kResetShare = 0.5;

} // namespace

GridModel::GridModel(Database &database, FolderService &folders, QString imagesDir, QObject *parent)
    : QAbstractListModel(parent)
    , m_database(database)
    , m_folders(folders)
    , m_imagesDir(std::move(imagesDir))
{
    if (LanguageManager *languages = LanguageManager::current()) {
        m_collationLocale = languages->locale();
        connect(languages, &LanguageManager::effectiveLanguageChanged, this,
                [this, languages] { setCollationLocale(languages->locale()); });
    }
    connect(&folders, &FolderService::statusChanged, this,
            [this](qint64 folderId, FolderStatus /*status*/) { onFolderStatusChanged(folderId); });
}

int GridModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_items.size());
}

QVariant GridModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const GridItem &grid = m_items.at(index.row());
    switch (role) {
    case ItemIdRole:
        return grid.item.itemId;
    case KindRole:
        return RecentShelfModel::kindName(grid.item.kind);
    case Qt::DisplayRole:
    case TitleRole:
        return grid.item.title;
    case YearRole:
        return grid.item.year.value_or(0);
    case PosterUrlRole:
        return LibraryPresentation::imageUrl(m_imagesDir, grid.item.posterFile);
    case WatchedRole:
        return grid.watched;
    case ProgressRole:
        return grid.progress;
    case AvailableRole:
        return LibraryPresentation::anyOnline(m_folders, grid.folderIds);
    case MatchPendingRole:
        return grid.item.pending;
    default:
        return {};
    }
}

QHash<int, QByteArray> GridModel::roleNames() const
{
    return {
        {ItemIdRole, "itemId"},     {KindRole, "kind"},           {TitleRole, "title"},
        {YearRole, "year"},         {PosterUrlRole, "posterUrl"}, {WatchedRole, "watched"},
        {ProgressRole, "progress"}, {AvailableRole, "available"}, {MatchPendingRole, "matchPending"},
    };
}

void GridModel::setMode(Mode mode)
{
    if (mode == m_mode) {
        return;
    }
    m_mode = mode;
    emit modeChanged();
    if (auto items = query()) {
        sortItems(*items);
        resetTo(std::move(*items));
    } else {
        qCWarning(lcUi) << "grid: cannot read the library:" << items.error().detail;
        resetTo({});
    }
}

void GridModel::setSort(Sort sort)
{
    if (sort == m_sort) {
        return;
    }
    m_sort = sort;
    emit sortChanged();
    if (!m_loaded) {
        return; // the first reload() sorts
    }
    QList<GridItem> items = m_items;
    sortItems(items);
    resetTo(std::move(items));
}

void GridModel::setGenreId(int genreId)
{
    if (genreId == m_genreId) {
        return;
    }
    m_genreId = genreId;
    emit genreIdChanged();
    if (m_mode == Mode::Genre && m_loaded) {
        reload();
    }
}

void GridModel::setSearchText(const QString &text)
{
    if (text == m_searchText) {
        return;
    }
    m_searchText = text;
    emit searchTextChanged();
    if (m_mode == Mode::Search && m_loaded) {
        reload();
    }
}

void GridModel::setCollationLocale(const QLocale &locale)
{
    if (locale == m_collationLocale) {
        return;
    }
    m_collationLocale = locale;
    if (m_sort != Sort::ByRecent && !m_items.isEmpty()) {
        QList<GridItem> items = m_items;
        sortItems(items);
        resetTo(std::move(items));
    }
}

bool GridModel::reload()
{
    auto items = query();
    if (!items) {
        qCWarning(lcUi) << "grid: cannot read the library:" << items.error().detail;
        return false;
    }
    sortItems(*items);
    if (!m_loaded) {
        resetTo(std::move(*items));
    } else {
        updateTo(*items);
    }
    return true;
}

std::expected<QList<GridItem>, Error> GridModel::query() const
{
    switch (m_mode) {
    case Mode::Movies:
        return LibraryQueries(m_database).gridItems(ShelfItem::Kind::Movie);
    case Mode::Series:
        return LibraryQueries(m_database).gridItems(ShelfItem::Kind::Series);
    case Mode::Genre:  // T-040
    case Mode::Search: // T-041
        break;
    }
    return QList<GridItem>();
}

void GridModel::sortItems(QList<GridItem> &items) const
{
    QCollator collator(m_collationLocale);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    const auto byTitle = [&collator](const ShelfItem &a, const ShelfItem &b) -> int {
        return collator.compare(a.title, b.title);
    };
    switch (m_sort) {
    case Sort::ByTitle:
        std::ranges::sort(items, [&](const GridItem &a, const GridItem &b) {
            if (const int order = byTitle(a.item, b.item); order != 0) {
                return order < 0;
            }
            if (a.item.year != b.item.year) {
                return a.item.year.value_or(0) < b.item.year.value_or(0);
            }
            return identityLess(a.item, b.item);
        });
        break;
    case Sort::ByRecent:
        std::ranges::sort(items, [](const GridItem &a, const GridItem &b) {
            if (a.item.addedAt != b.item.addedAt) {
                return a.item.addedAt > b.item.addedAt;
            }
            if (a.lastFileId != b.lastFileId) {
                return a.lastFileId > b.lastFileId;
            }
            return identityLess(a.item, b.item);
        });
        break;
    case Sort::ByYear:
        std::ranges::sort(items, [&](const GridItem &a, const GridItem &b) {
            if (a.item.year.has_value() != b.item.year.has_value()) {
                return a.item.year.has_value(); // unknown years last
            }
            if (a.item.year != b.item.year) {
                return *a.item.year > *b.item.year;
            }
            if (const int order = byTitle(a.item, b.item); order != 0) {
                return order < 0;
            }
            return identityLess(a.item, b.item);
        });
        break;
    }
}

void GridModel::resetTo(QList<GridItem> items)
{
    const qsizetype oldCount = m_items.size();
    beginResetModel();
    m_items = std::move(items);
    endResetModel();
    if (oldCount != m_items.size()) {
        emit countChanged();
    }
    setLoaded();
}

void GridModel::updateTo(const QList<GridItem> &items)
{
    QSet<QString> nextKeys;
    nextKeys.reserve(items.size());
    for (const GridItem &grid : items) {
        nextKeys.insert(itemKey(grid.item));
    }
    QStringList keys;
    keys.reserve(m_items.size());
    qsizetype removed = 0;
    for (const GridItem &grid : std::as_const(m_items)) {
        keys.append(itemKey(grid.item));
        removed += nextKeys.contains(keys.constLast()) ? 0 : 1;
    }
    const QSet<QString> currentKeys(keys.cbegin(), keys.cend());
    const qsizetype inserted = std::ranges::count_if(
        items, [&currentKeys](const GridItem &grid) { return !currentKeys.contains(itemKey(grid.item)); });
    const qsizetype largest = qMax(items.size(), m_items.size());
    if (largest > 0 && static_cast<double>(removed + inserted) > kResetShare * static_cast<double>(largest)) {
        resetTo(items);
        return;
    }

    const qsizetype oldCount = m_items.size();
    // 1. Rows that are gone, from the end so the indexes stay valid.
    for (auto row = static_cast<int>(m_items.size()) - 1; row >= 0; --row) {
        if (!nextKeys.contains(keys.at(row))) {
            beginRemoveRows({}, row, row);
            m_items.removeAt(row);
            keys.removeAt(row);
            endRemoveRows();
        }
    }
    // 2. Every target position: keep, move an existing row up, or insert a new one; then update its data.
    for (int row = 0; row < items.size(); ++row) {
        const GridItem &next = items.at(row);
        const QString key = itemKey(next.item);
        if (row >= m_items.size() || keys.at(row) != key) {
            const auto from = static_cast<int>(keys.indexOf(key, row + 1));
            if (from > row) {
                beginMoveRows({}, from, from, {}, row);
                m_items.move(from, row);
                keys.move(from, row);
                endMoveRows();
            } else {
                beginInsertRows({}, row, row);
                m_items.insert(row, next);
                keys.insert(row, key);
                endInsertRows();
                continue;
            }
        }
        if (m_items.at(row) != next) {
            m_items[row] = next;
            const QModelIndex changed = index(row);
            emit dataChanged(changed, changed);
        }
    }
    if (oldCount != m_items.size()) {
        emit countChanged();
    }
}

void GridModel::onFolderStatusChanged(qint64 folderId)
{
    // Contiguous runs of affected rows share one dataChanged.
    int first = -1;
    const auto flush = [this, &first](int last) {
        if (first >= 0) {
            emit dataChanged(index(first), index(last), {AvailableRole});
            first = -1;
        }
    };
    for (int row = 0; row < m_items.size(); ++row) {
        if (m_items.at(row).folderIds.contains(folderId)) {
            if (first < 0) {
                first = row;
            }
        } else {
            flush(row - 1);
        }
    }
    flush(static_cast<int>(m_items.size()) - 1);
}

void GridModel::setLoaded()
{
    if (!m_loaded) {
        m_loaded = true;
        emit loadedChanged();
    }
}
