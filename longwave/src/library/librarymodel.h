// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QAbstractListModel>
#include <QSet>
#include <QVector>

#include "../radiobrowser/station.h"
#include "librarydb.h"

class LibraryModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    enum Roles {
        StationRole = Qt::UserRole + 1,
        NameRole,
        CountryRole,
        LanguageRole,
        TagsRole,
        VotesRole,
        BitrateRole,
        CodecRole,
        UrlRole,
        UuidRole,
        IsLocalRole,
        IsFavoriteRole,
    };

    explicit LibraryModel(QObject *parent = nullptr);

    [[nodiscard]] int count() const;
    [[nodiscard]] QString error() const;

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] Station stationAt(int row) const;
    [[nodiscard]] Station stationByUuid(const QString &uuid) const;
    [[nodiscard]] bool isFavorite(const QString &uuid) const;
    [[nodiscard]] QSet<QString> favoriteUuids() const;

    Q_INVOKABLE void addFavorite(const Station &station);
    Q_INVOKABLE void removeFavorite(const QString &uuid);
    Q_INVOKABLE void addLocalStation(const QString &name, const QString &url);
    Q_INVOKABLE bool isValid() const;

Q_SIGNALS:
    void countChanged();
    void errorChanged(const QString &error);
    void favoritesChanged();

private:
    void reload();
    void setError(const QString &error);

    LibraryDb m_db;
    QVector<Station> m_stations;
    QString m_error;
};
