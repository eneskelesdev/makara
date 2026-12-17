// SPDX-License-Identifier: GPL-3.0-or-later
#include "TrackListModel.h"

#include "platform/LanguageManager.h"
#include "player/TrackNames.h"

#include <QFileInfo>
#include <QtTranslation>

TrackListModel::TrackListModel(QObject *parent)
    : InPlaceListModel(parent)
{
    if (const LanguageManager *languages = LanguageManager::current()) {
        connect(languages, &LanguageManager::revisionChanged, this, &TrackListModel::refresh);
    }
}

PlayerController *TrackListModel::player() const
{
    return m_player;
}

void TrackListModel::setPlayer(PlayerController *player)
{
    if (m_player == player) {
        return;
    }
    if (m_player) {
        disconnect(m_player, nullptr, this, nullptr);
    }
    m_player = player;
    if (m_player) {
        connect(m_player, &PlayerController::tracksChanged, this, &TrackListModel::refresh);
    }
    emit playerChanged();
    refresh();
}

TrackListModel::Type TrackListModel::type() const
{
    return m_type;
}

void TrackListModel::setType(Type type)
{
    if (m_type != type) {
        m_type = type;
        emit typeChanged();
        refresh();
    }
}

int TrackListModel::count() const
{
    return static_cast<int>(m_rows.size());
}

void TrackListModel::refresh()
{
    QList<Row> next;
    if (m_player && m_type == Audio) {
        for (const TrackInfo &track : m_player->audioTracks()) {
            next.append({.id = track.id,
                         .name = TrackNames::name(track),
                         .detail = TrackNames::title(track),
                         .current = track.id == m_player->audioTrack()});
        }
    } else if (m_player) {
        //% "Off"
        next.append({.id = 0, .name = qtTrId("off"), .detail = QString(), .current = m_player->subtitleTrack() == 0});
        for (const TrackInfo &track : m_player->subtitleTracks()) {
            //% "External"
            const QString external = qtTrId("sub_external");
            //% "Embedded"
            const QString embedded = qtTrId("sub_embedded");
            //% "Downloaded"
            const QString downloaded = qtTrId("sub_downloaded");
            const QString own = track.external ? QFileInfo(track.externalPath).fileName() : TrackNames::title(track);
            QString detail = !track.external                                      ? embedded
                             : m_player->isDownloadedSubtitle(track.externalPath) ? downloaded
                                                                                  : external;
            if (!own.isEmpty()) {
                detail += QStringLiteral(" · ") + own;
            }
            next.append({.id = track.id,
                         .name = TrackNames::name(track),
                         .detail = detail,
                         .current = track.id == m_player->subtitleTrack()});
        }
    }
    const qsizetype before = m_rows.size();
    if (!updateRowsInPlace(m_rows, next, [](const Row &row) { return QString::number(row.id); })) {
        beginResetModel();
        m_rows = next;
        endResetModel();
    }
    if (m_rows.size() != before) {
        emit countChanged();
    }
}

int TrackListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant TrackListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case TrackIdRole:
        return row.id;
    case NameRole:
        return row.name;
    case DetailRole:
        return row.detail;
    case CurrentRole:
        return row.current;
    default:
        return {};
    }
}

QHash<int, QByteArray> TrackListModel::roleNames() const
{
    return {{TrackIdRole, "trackId"}, {NameRole, "name"}, {DetailRole, "detail"}, {CurrentRole, "current"}};
}
