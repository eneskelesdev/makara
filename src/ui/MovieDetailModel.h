// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryQueries.h"

#include <QObject>
#include <QString>
#include <QStringList>

class Database;
class FolderService;

// Data of the movie detail page (S-04, US-007; T-020 MovieDetailPage): metadata, images, the file "Play" opens
// (the movie's largest present file, online folders first), its disk and folder state, saved position and watched mark.
// `resolution` stays empty until it is read from the file. diskName / folderStatus / available follow
// FolderService::statusChanged. Main thread only.
class MovieDetailModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool valid READ valid NOTIFY detailChanged FINAL)
    Q_PROPERTY(qint64 movieId READ movieId NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString title READ title NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString originalTitle READ originalTitle NOTIFY detailChanged FINAL)
    Q_PROPERTY(int year READ year NOTIFY detailChanged FINAL)             // 0 = unknown
    Q_PROPERTY(int runtimeMin READ runtimeMin NOTIFY detailChanged FINAL) // 0 = unknown
    Q_PROPERTY(QStringList genres READ genres NOTIFY detailChanged FINAL)
    Q_PROPERTY(double rating READ rating NOTIFY detailChanged FINAL) // 0 = none
    Q_PROPERTY(QString overview READ overview NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString posterUrl READ posterUrl NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString backdropUrl READ backdropUrl NOTIFY detailChanged FINAL)
    Q_PROPERTY(qint64 fileId READ fileId NOTIFY detailChanged FINAL) // 0 = no file on disk
    Q_PROPERTY(QString fileName READ fileName NOTIFY detailChanged FINAL)
    // Folder of the file on disk (current path, or the last known one while the disk is away).
    Q_PROPERTY(QString folderPath READ folderPath NOTIFY availabilityChanged FINAL)
    Q_PROPERTY(QString resolution READ resolution NOTIFY detailChanged FINAL)
    Q_PROPERTY(double savedPosition READ savedPosition NOTIFY detailChanged FINAL) // seconds; 0 = none
    Q_PROPERTY(double duration READ duration NOTIFY detailChanged FINAL)           // seconds; 0 = unknown
    Q_PROPERTY(bool watched READ watched NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString diskName READ diskName NOTIFY availabilityChanged FINAL)
    // "online" | "offline" | "missingOnDisk" | "duplicateUuid"; "" without a file.
    Q_PROPERTY(QString folderStatus READ folderStatus NOTIFY availabilityChanged FINAL)
    Q_PROPERTY(bool available READ available NOTIFY availabilityChanged FINAL)

public:
    MovieDetailModel(Database &database, FolderService &folders, QString imagesDir, QObject *parent = nullptr);

    // Shows the movie (invalid if there is no such movie). false after a database error.
    Q_INVOKABLE bool load(qint64 movieId);
    // The shown movie again (after a watch mark, a scan, matching).
    Q_INVOKABLE bool reload();

    [[nodiscard]] bool valid() const { return m_detail.has_value(); }
    [[nodiscard]] qint64 movieId() const { return m_movieId; }
    [[nodiscard]] QString title() const;
    [[nodiscard]] QString originalTitle() const;
    [[nodiscard]] int year() const;
    [[nodiscard]] int runtimeMin() const;
    [[nodiscard]] QStringList genres() const;
    [[nodiscard]] double rating() const;
    [[nodiscard]] QString overview() const;
    [[nodiscard]] QString posterUrl() const;
    [[nodiscard]] QString backdropUrl() const;
    [[nodiscard]] qint64 fileId() const;
    [[nodiscard]] QString fileName() const;
    [[nodiscard]] QString folderPath() const;
    [[nodiscard]] QString resolution() const { return {}; }
    [[nodiscard]] double savedPosition() const;
    [[nodiscard]] double duration() const;
    [[nodiscard]] bool watched() const;
    [[nodiscard]] QString diskName() const;
    [[nodiscard]] QString folderStatus() const;
    [[nodiscard]] bool available() const;

    [[nodiscard]] const std::optional<MovieDetail> &detail() const { return m_detail; }

signals:
    void detailChanged();
    void availabilityChanged();

private:
    [[nodiscard]] qint64 folderId() const;

    Database &m_database;
    FolderService &m_folders;
    QString m_imagesDir;
    qint64 m_movieId = 0;
    std::optional<MovieDetail> m_detail;
};
