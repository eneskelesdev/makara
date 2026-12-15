// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"
#include "ui/InPlaceListModel.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QTimer>

class Database;
class FolderService;
class MatchService;
class Router;
class ScanService;

// The Unmatched page (S-07, US-019; QML singleton `Unmatched`): every file on disk without a movie or series, by
// folder and path. Extras (trailers, ...) are not counted and sit at the end behind a group row, closed at first.
//
// The page asks for the rows with load(); from then on the model follows the library like Home (folders, scans,
// matching) and is updated in place. Main thread only.
class UnmatchedModel : public InPlaceListModel
{
    Q_OBJECT

    // Files without the extras: the number on the page and on the top bar's tab (Library.unmatchedCount).
    Q_PROPERTY(int fileCount READ fileCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(int extraCount READ extraCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(bool extrasShown READ extrasShown WRITE setExtrasShown NOTIFY extrasShownChanged FINAL)

public:
    struct Row
    {
        UnmatchedFile file; // fileId 0: the extras' group row
        QString folderPath; // absolute path of the directory the file is in
        bool available = true;

        friend bool operator==(const Row &, const Row &) = default;
    };

    enum Role {
        FileIdRole = Qt::UserRole + 1,
        FileNameRole,
        FolderPathRole,
        ReasonRole,        // "unparsed" | "noresult" | "ambiguous"; "" for an extra
        EpisodeRole,       // the name was read as an episode
        SavedPositionRole, // seconds; 0 = from the beginning
        AvailableRole,
        ExtrasHeaderRole, // the extras' group row; every other role is empty
    };
    Q_ENUM(Role)

    UnmatchedModel(Database &database, FolderService &folders, ScanService &scans, MatchService &matches,
                   Router &router, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int fileCount() const { return static_cast<int>(m_files.size()); }
    [[nodiscard]] int extraCount() const { return static_cast<int>(m_extras.size()); }
    [[nodiscard]] bool extrasShown() const { return m_extrasShown; }
    void setExtrasShown(bool shown);

    // Reads the rows now, and again after every library change from here on.
    Q_INVOKABLE void load();
    // Plays the file without a match, from its saved position if it was left half-way. false if the file is not in
    // the list or its disk is not connected (T-033 asks for the disk).
    Q_INVOKABLE bool play(qint64 fileId);

    void refresh();
    // Reloads on the next event loop turn, once for several calls; nothing before load().
    void scheduleRefresh();

signals:
    void countsChanged();
    void extrasShownChanged();

private:
    [[nodiscard]] QList<Row> visibleRows() const;

    FolderService &m_folders;
    Router &m_router;
    LibraryQueries m_queries;
    QTimer m_refreshTimer;
    QList<Row> m_files;
    QList<Row> m_extras;
    QList<Row> m_rows; // what the view shows
    bool m_extrasShown = false;
    bool m_loaded = false;
};
