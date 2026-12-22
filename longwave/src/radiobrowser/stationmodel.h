// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QAbstractListModel>
#include <QSet>
#include <QVector>

#include "station.h"

class StationModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles {
        StationRole = Qt::UserRole + 1,
        NameRole,
        CountryRole,
        CountryCodeRole,
        LanguageRole,
        TagsRole,
        VotesRole,
        BitrateRole,
        CodecRole,
        UrlRole,
        UuidRole,
        IsFavoriteRole,
    };

    explicit StationModel(QObject *parent = nullptr);

    [[nodiscard]] int count() const;
    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] const QVector<Station> &stations() const;
    [[nodiscard]] Station stationAt(int row) const;

    void setStations(const QVector<Station> &stations);

    // Favoriten-Spiegel (M3): UUIDs, die in der Bibliothek liegen –
    // für den Stern in den Suchergebnissen.
    void setFavoriteUuids(const QSet<QString> &uuids);

Q_SIGNALS:
    void countChanged();

private:
    QVector<Station> m_stations;
    QSet<QString> m_favoriteUuids;
};
