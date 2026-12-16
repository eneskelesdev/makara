// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/InPlaceListModel.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>

class FolderService;

// Home's notices about library disks (S-02 #offline / #uuid; US-021, US-033; `Library.banners` in QML): one row for
// each disk whose ID is on several connected disks (`duplicate`, first), then one for each disk that is not connected.
// A disk with several folders has one row; a folder known by its path is named by that path
// (FolderInfo::diskName). A folder missing on a connected disk has none.
//
// The row of a disk that is not connected can be dismissed: it stays away until that disk was connected again, and only
// in this session (not stored, US-021). Follows FolderService::foldersChanged at once. Main thread only.
class BannerModel : public InPlaceListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)

public:
    struct Row
    {
        QString key; // identity of the notice; never shown
        bool duplicate = false;
        QString diskName;

        friend bool operator==(const Row &, const Row &) = default;
    };

    enum Role {
        DuplicateRole = Qt::UserRole + 1, // the disk's ID is on several disks; otherwise it is not connected
        DiskNameRole,
    };
    Q_ENUM(Role)

    explicit BannerModel(FolderService &folders, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    // Takes the row of a disk that is not connected away (see class comment); nothing for a duplicate.
    Q_INVOKABLE void dismiss(int row);

signals:
    void countChanged();

private:
    void refresh();

    FolderService &m_folders;
    QList<Row> m_rows;
    QSet<QString> m_dismissed; // keys of offline disks
};
