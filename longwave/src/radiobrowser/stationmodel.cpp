// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "stationmodel.h"

StationModel::StationModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int StationModel::count() const
{
    return static_cast<int>(m_stations.size());
}

int StationModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_stations.size());
}

QVariant StationModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= static_cast<int>(m_stations.size())) {
        return {};
    }
    const Station &station = m_stations.at(index.row());

    switch (role) {
    case StationRole:
        return QVariant::fromValue(station);
    case NameRole:
        return station.name;
    case CountryRole:
        return station.country;
    case CountryCodeRole:
        return station.countryCode;
    case LanguageRole:
        return station.language;
    case TagsRole:
        return station.tags;
    case VotesRole:
        return station.votes;
    case BitrateRole:
        return station.bitrate;
    case CodecRole:
        return station.codec;
    case UrlRole:
        return station.streamUrl();
    case UuidRole:
        return station.uuid;
    case IsFavoriteRole:
        return m_favoriteUuids.contains(station.uuid);
    }

    return {};
}

QHash<int, QByteArray> StationModel::roleNames() const
{
    return {
        {StationRole, QByteArrayLiteral("station")},
        {NameRole, QByteArrayLiteral("name")},
        {CountryRole, QByteArrayLiteral("country")},
        {CountryCodeRole, QByteArrayLiteral("countryCode")},
        {LanguageRole, QByteArrayLiteral("language")},
        {TagsRole, QByteArrayLiteral("tags")},
        {VotesRole, QByteArrayLiteral("votes")},
        {BitrateRole, QByteArrayLiteral("bitrate")},
        {CodecRole, QByteArrayLiteral("codec")},
        {UrlRole, QByteArrayLiteral("url")},
        {UuidRole, QByteArrayLiteral("uuid")},
        {IsFavoriteRole, QByteArrayLiteral("isFavorite")},
    };
}

const QVector<Station> &StationModel::stations() const
{
    return m_stations;
}

Station StationModel::stationAt(int row) const
{
    if (row < 0 || row >= static_cast<int>(m_stations.size())) {
        return {};
    }
    return m_stations.at(row);
}

void StationModel::setStations(const QVector<Station> &stations)
{
    beginResetModel();
    m_stations = stations;
    endResetModel();
    Q_EMIT countChanged();
}

void StationModel::setFavoriteUuids(const QSet<QString> &uuids)
{
    if (m_favoriteUuids == uuids) {
        return;
    }
    m_favoriteUuids = uuids;
    if (!m_stations.isEmpty()) {
        const QModelIndex first = index(0, 0);
        const QModelIndex last = index(static_cast<int>(m_stations.size()) - 1, 0);
        Q_EMIT dataChanged(first, last, {IsFavoriteRole});
    }
}
