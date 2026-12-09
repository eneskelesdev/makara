// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/FolderInfo.h"

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>

// Library folders of Settings > Library (S-08, US-002, US-033), filled by FolderService (`Folders.model` in QML).
// setFolders() with the same folders in the same order only emits dataChanged for the rows that changed (status
// updates keep the view's scroll position and focus); any other change resets the model.
class FolderListModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)

public:
    enum Role {
        FolderIdRole = Qt::UserRole + 1,
        NameRole,
        DiskNameRole,
        AbsPathRole,
        StatusRole,       // "online" | "offline" | "missing" | "duplicate"
        IdentityModeRole, // "uuid" | "path"
        UuidRole,
        RelPathRole,
        MountPointRole,
        LabelRole,
        PreviousPathRole,
        LastScanAtRole, // epoch seconds, -1 = never scanned
        ItemCountRole,
    };
    Q_ENUM(Role)

    explicit FolderListModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void setFolders(const QList<FolderInfo> &folders);
    [[nodiscard]] const QList<FolderInfo> &folders() const;

    // Row of the folder, -1 if not listed.
    Q_INVOKABLE int indexOf(qint64 folderId) const;

    [[nodiscard]] static QString statusName(FolderStatus status);

signals:
    void countChanged();

private:
    QList<FolderInfo> m_folders;
};
