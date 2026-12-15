// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QAbstractListModel>
#include <QHash>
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
    // More moved rows than this (titles in another language in a large grid) are slower one by one than a reset.
    static constexpr qsizetype kMaxMoves = 200;

    // Brings `rows` (the model's storage, exposed by rowCount()/data()) to `next`. `keyOf(row)` is the identity of a
    // row across refreshes (QString; unique within one list). Returns false, leaving `rows` untouched, when more
    // than kResetShare of the rows would be inserted or removed, or more than kMaxMoves moved: the caller resets the
    // model then. The caller emits its own count signal.
    template <typename T, typename KeyFn>
    [[nodiscard]] bool updateRowsInPlace(QList<T> &rows, const QList<T> &next, KeyFn keyOf)
    {
        QHash<QString, int> nextKeys; // key -> place in `next`
        nextKeys.reserve(next.size());
        for (const T &row : next) {
            nextKeys.insert(keyOf(row), static_cast<int>(nextKeys.size()));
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
        QList<int> places; // of the rows that stay, in the current order
        places.reserve(keys.size());
        for (const QString &key : std::as_const(keys)) {
            if (const auto it = nextKeys.constFind(key); it != nextKeys.cend()) {
                places.append(*it);
            }
        }
        QList<bool> stays = longestInOrder(places);
        if (stays.count(false) > kMaxMoves) {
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
        // 2. Every target position: move the rows that are in the way and do not belong here down to their place, then
        // keep, move up or insert the row wanted here and update its data. No row moves twice; `places` and `stays`
        // follow the rows.
        const auto moveRow = [&](int from, int to) {
            beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
            rows.move(from, to);
            places.move(from, to);
            stays.move(from, to);
            stays[to] = true;
            endMoveRows();
        };
        for (int row = 0; row < next.size(); ++row) {
            const T &target = next.at(row);
            while (row < rows.size() && places.at(row) != row && !stays.at(row)) {
                int to = row;
                while (to + 1 < rows.size() && !(stays.at(to + 1) && places.at(to + 1) > places.at(row))) {
                    ++to;
                }
                if (to == row) {
                    stays[row] = true; // right before the row it belongs before
                } else {
                    moveRow(row, to);
                }
            }
            if (row >= rows.size() || places.at(row) != row) {
                const auto from = static_cast<int>(places.indexOf(row, row + 1));
                if (from > row) {
                    moveRow(from, row);
                } else {
                    beginInsertRows({}, row, row);
                    rows.insert(row, target);
                    places.insert(row, row);
                    stays.insert(row, true);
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

private:
    // Which rows can stay where they are while the others move: a longest increasing run of `places` (the rows' places
    // in the new list, all different).
    [[nodiscard]] static QList<bool> longestInOrder(const QList<int> &places)
    {
        QList<int> tails; // index of the smallest last row of a run of length i + 1
        QList<int> previous(places.size(), -1);
        for (int row = 0; row < places.size(); ++row) {
            const auto it =
                std::ranges::lower_bound(tails, places.at(row), {}, [&](int tail) { return places.at(tail); });
            previous[row] = it == tails.begin() ? -1 : *std::prev(it);
            if (it == tails.end()) {
                tails.append(row);
            } else {
                *it = row;
            }
        }
        QList<bool> stays(places.size(), false);
        for (int row = tails.isEmpty() ? -1 : tails.constLast(); row >= 0; row = previous.at(row)) {
            stays[row] = true;
        }
        return stays;
    }
};
