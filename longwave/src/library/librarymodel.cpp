// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "librarymodel.h"

#include <KLocalizedString>

#include <QUrl>
#include <QUuid>

LibraryModel::LibraryModel(QObject *parent)
    : QAbstractListModel(parent)
{
    if (!m_db.isValid()) {
        setError(i18n("Library database error: %1", m_db.lastError()));
    }
    reload();
}

int LibraryModel::count() const
{
    return static_cast<int>(m_stations.size());
}

QString LibraryModel::error() const
{
    return m_error;
}

int LibraryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_stations.size());
}

QVariant LibraryModel::data(const QModelIndex &index, int role) const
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
    case IsLocalRole:
        return station.isLocal();
    case IsFavoriteRole:
        return true; // alles in der Bibliothek ist ein Favorit
    }

    return {};
}

QHash<int, QByteArray> LibraryModel::roleNames() const
{
    return {
        {StationRole, QByteArrayLiteral("station")},
        {NameRole, QByteArrayLiteral("name")},
        {CountryRole, QByteArrayLiteral("country")},
        {LanguageRole, QByteArrayLiteral("language")},
        {TagsRole, QByteArrayLiteral("tags")},
        {VotesRole, QByteArrayLiteral("votes")},
        {BitrateRole, QByteArrayLiteral("bitrate")},
        {CodecRole, QByteArrayLiteral("codec")},
        {UrlRole, QByteArrayLiteral("url")},
        {UuidRole, QByteArrayLiteral("uuid")},
        {IsLocalRole, QByteArrayLiteral("isLocal")},
        {IsFavoriteRole, QByteArrayLiteral("isFavorite")},
    };
}

Station LibraryModel::stationAt(int row) const
{
    if (row < 0 || row >= static_cast<int>(m_stations.size())) {
        return {};
    }
    return m_stations.at(row);
}

Station LibraryModel::stationByUuid(const QString &uuid) const
{
    for (const Station &station : m_stations) {
        if (station.uuid == uuid) {
            return station;
        }
    }
    return {};
}

bool LibraryModel::isFavorite(const QString &uuid) const
{
    return m_db.isFavorite(uuid);
}

QSet<QString> LibraryModel::favoriteUuids() const
{
    return m_db.favoriteUuids();
}

void LibraryModel::addFavorite(const Station &station)
{
    if (station.uuid.isEmpty() || !m_db.addStation(station, false)) {
        setError(m_db.lastError());
        return;
    }
    reload();
    Q_EMIT favoritesChanged();
}

void LibraryModel::removeFavorite(const QString &uuid)
{
    if (!m_db.removeStation(uuid)) {
        setError(m_db.lastError());
        return;
    }
    reload();
    Q_EMIT favoritesChanged();
}

void LibraryModel::addLocalStation(const QString &name, const QString &url)
{
    const QUrl parsed = QUrl::fromUserInput(url);
    if (name.trimmed().isEmpty() || !parsed.isValid()
        || (parsed.scheme() != QLatin1String("http") && parsed.scheme() != QLatin1String("https"))) {
        setError(i18n("Invalid station: name and http(s) URL are required"));
        return;
    }

    Station station;
    station.uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    station.name = name.trimmed();
    station.url = parsed.toString();
    // Lokale Sender setzen bewusst KEIN url_resolved (Original-Semantik,
    // isLocal() leitet sich genau daraus ab).
    station.rawJson = QString::fromUtf8(QJsonDocument(station.toJson()).toJson(QJsonDocument::Compact));

    if (!m_db.addStation(station, true)) {
        setError(m_db.lastError());
        return;
    }
    reload();
    Q_EMIT favoritesChanged();
}

bool LibraryModel::isValid() const
{
    return m_db.isValid();
}

void LibraryModel::reload()
{
    beginResetModel();
    m_stations = m_db.stations();
    endResetModel();
    Q_EMIT countChanged();
}

void LibraryModel::setError(const QString &error)
{
    if (m_error == error) {
        return;
    }
    m_error = error;
    Q_EMIT errorChanged(m_error);
}
