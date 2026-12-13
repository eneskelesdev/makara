// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "ui/InPlaceListModel.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QLocale>
#include <QString>

class Database;
class FolderService;

// Poster grid of the browsing pages (S-03, US-006; T-019 BrowsePage): every movie or every series (one row per
// series, not per episode), pending items included (`matchPending`, parsed title, placeholder poster). Unmatched,
// extra and missing files never appear (LibraryQueries).
//
//   mode: Movies | Series | Genre (genreId, T-040) | Search (searchText, T-041). Genre and Search stay empty until
//         those tasks fill them.
//   sort: ByTitle (default; QCollator of the interface language, case-insensitive, numbers by value, ties by year),
//         ByRecent (newest file's added_at, then newest file id), ByYear (newest first, unknown years last, ties by
//         title).
//
// The rows are cached: reload() queries the library again and updates the rows in place (dataChanged, inserted /
// removed / moved rows), so a poster that arrived keeps the grid's scroll position and focus. Only a mode or sort
// change (and a language change while sorting by title / year) resets the model. `available` follows
// FolderService::statusChanged with dataChanged on the affected rows. Main thread only.
class GridModel : public InPlaceListModel
{
    Q_OBJECT

    Q_PROPERTY(Mode mode READ mode WRITE setMode NOTIFY modeChanged FINAL)
    Q_PROPERTY(Sort sort READ sort WRITE setSort NOTIFY sortChanged FINAL)
    Q_PROPERTY(int genreId READ genreId WRITE setGenreId NOTIFY genreIdChanged FINAL)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged FINAL)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged FINAL)

public:
    enum class Mode { Movies, Series, Genre, Search };
    Q_ENUM(Mode)
    enum class Sort { ByTitle, ByRecent, ByYear };
    Q_ENUM(Sort)

    enum Role {
        ItemIdRole = Qt::UserRole + 1, // movies.id / series.id; 0 while pending
        KindRole,                      // "movie" | "series"
        TitleRole,
        YearRole,      // 0 = unknown
        PosterUrlRole, // file:// URL; "" = placeholder
        WatchedRole,
        ProgressRole,  // 0-1
        AvailableRole, // one of the item's folders is Online (US-021)
        MatchPendingRole,
    };
    Q_ENUM(Role)

    GridModel(Database &database, FolderService &folders, QString imagesDir, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] Mode mode() const { return m_mode; }
    void setMode(Mode mode);
    [[nodiscard]] Sort sort() const { return m_sort; }
    void setSort(Sort sort);
    [[nodiscard]] int genreId() const { return m_genreId; }
    void setGenreId(int genreId);
    [[nodiscard]] QString searchText() const { return m_searchText; }
    void setSearchText(const QString &text);
    [[nodiscard]] bool loaded() const { return m_loaded; }

    // Queries the library again (first fill, or after library changes). false after a database error (rows kept).
    Q_INVOKABLE bool reload();

    // Collation of the title sort; by default the interface language (LanguageManager::current(), followed on
    // changes), otherwise the default QLocale.
    void setCollationLocale(const QLocale &locale);

    [[nodiscard]] const QList<GridItem> &items() const { return m_items; }

signals:
    void modeChanged();
    void sortChanged();
    void genreIdChanged();
    void searchTextChanged();
    void countChanged();
    void loadedChanged();

private:
    [[nodiscard]] std::expected<QList<GridItem>, Error> query() const;
    void sortItems(QList<GridItem> &items) const;
    void resetTo(QList<GridItem> items);
    void updateTo(const QList<GridItem> &items);
    void onFolderStatusChanged(qint64 folderId);
    void setLoaded();

    Database &m_database;
    FolderService &m_folders;
    QString m_imagesDir;
    QLocale m_collationLocale;
    Mode m_mode = Mode::Movies;
    Sort m_sort = Sort::ByTitle;
    int m_genreId = 0;
    QString m_searchText;
    bool m_loaded = false;
    QList<GridItem> m_items;
};
