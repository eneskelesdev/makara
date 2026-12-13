// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QSet>
#include <QStringList>

#include <algorithm>

// Base of the list models whose rows are refreshed from a new query result (GridModel, RecentShelfModel): instead of
// a reset, updateRowsInPlace() turns the current rows into the new ones with removed / moved / inserted rows and
// dataChanged, so the views keep their scroll position, current item and focus (a poster that arrived, a renamed
// item, a new item in front).
class InPlaceListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    using QAbstractListModel::QAbstractListModel;

protected:
    // Above this share of inserted + removed rows (of the larger list) a refresh should reset the model instead.
    static constexpr double kResetShare = 0.5;

    // Brings `rows` (the model's storage, exposed by rowCount()/data()) to `next`. `keyOf(row)` is the identity of a
    // row across refreshes (QString; unique within one list). Returns false, leaving `rows` untouched, when more
    // than kResetShare of the rows would be inserted or removed: the caller resets the model then. The caller emits
    // its own count signal.
    template <typename T, typename KeyFn>
    [[nodiscard]] bool updateRowsInPlace(QList<T> &rows, const QList<T> &next, KeyFn keyOf)
    {
        QSet<QString> nextKeys;
        nextKeys.reserve(next.size());
        for (const T &row : next) {
            nextKeys.insert(keyOf(row));
        }
        QStringList keys;
        keys.reserve(rows.size());
        qsizetype removed = 0;
        for (const T &row : std::as_const(rows)) {
            keys.append(keyOf(row));
            removed += nextKeys.contains(keys.constLast()) ? 0 : 1;
        }
        const QSet<QString> currentKeys(keys.cbegin(), keys.cend());
        const qsizetype inserted =
            std::ranges::count_if(next, [&](const T &row) { return !currentKeys.contains(keyOf(row)); });
        const qsizetype largest = qMax(next.size(), rows.size());
        if (largest > 0 && static_cast<double>(removed + inserted) > kResetShare * static_cast<double>(largest)) {
            return false;
        }

        // 1. Rows that are gone, from the end so the indexes stay valid.
        for (auto row = static_cast<int>(rows.size()) - 1; row >= 0; --row) {
            if (!nextKeys.contains(keys.at(row))) {
                beginRemoveRows({}, row, row);
                rows.removeAt(row);
                keys.removeAt(row);
                endRemoveRows();
            }
        }
        // 2. Every target position: keep, move an existing row up, or insert a new one; then update its data.
        for (int row = 0; row < next.size(); ++row) {
            const T &target = next.at(row);
            const QString key = keyOf(target);
            if (row >= rows.size() || keys.at(row) != key) {
                const auto from = static_cast<int>(keys.indexOf(key, row + 1));
                if (from > row) {
                    beginMoveRows({}, from, from, {}, row);
                    rows.move(from, row);
                    keys.move(from, row);
                    endMoveRows();
                } else {
                    beginInsertRows({}, row, row);
                    rows.insert(row, target);
                    keys.insert(row, key);
                    endInsertRows();
                    continue;
                }
            }
            if (rows.at(row) != target) {
                rows[row] = target;
                const QModelIndex changed = index(row);
                emit dataChanged(changed, changed);
            }
        }
        return true;
    }
};
