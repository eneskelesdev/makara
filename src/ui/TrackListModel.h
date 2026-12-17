// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "player/PlayerController.h"
#include "player/PlayerEngine.h"
#include "ui/InPlaceListModel.h"

#include <QList>
#include <QPointer>
#include <QString>

// The audio or subtitle choices of the player's side panel (US-013): PlayerController's tracks with their display
// names in the interface language; the subtitle list starts with "Off" (trackId 0).
//     TrackListModel { player: Player; type: TrackListModel.Subtitle }
class TrackListModel : public InPlaceListModel
{
    Q_OBJECT
    Q_PROPERTY(PlayerController *player READ player WRITE setPlayer NOTIFY playerChanged FINAL)
    Q_PROPERTY(Type type READ type WRITE setType NOTIFY typeChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Type { Audio, Subtitle };
    Q_ENUM(Type)

    enum Role {
        TrackIdRole = Qt::UserRole + 1,
        NameRole,    // "Türkçe – AC3 5.1"
        DetailRole,  // audio: the title; subtitles: "Gömülü · SDH", "Harici · Film.tr.srt", "İndirildi · ..."; may be
                     // empty
        CurrentRole, // the selected one
    };

    explicit TrackListModel(QObject *parent = nullptr);

    [[nodiscard]] PlayerController *player() const;
    void setPlayer(PlayerController *player);
    [[nodiscard]] Type type() const;
    void setType(Type type);
    [[nodiscard]] int count() const;

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

signals:
    void playerChanged();
    void typeChanged();
    void countChanged();

private:
    struct Row
    {
        int id = 0;
        QString name;
        QString detail;
        bool current = false;

        friend bool operator==(const Row &, const Row &) = default;
    };

    void refresh();

    QPointer<PlayerController> m_player;
    Type m_type = Audio;
    QList<Row> m_rows;
};
