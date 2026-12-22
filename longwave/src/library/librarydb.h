// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Bibliotheks-Datenbank (SQLite). Schema 1:1 aus Shortwave übernommen:
// data/database/migrations/2019-07-28-193715_init … 2021-11-09-134911_local_favicons
// (GPL-3.0, Felix Häcker / Shortwave-Contributors). Ein Import bestehender
// Shortwave-Bibliotheken ist damit später möglich.

#pragma once

#include <QSet>
#include <QString>
#include <QVector>

#include "../radiobrowser/station.h"

#include <QSqlDatabase>

class LibraryDb
{
public:
    LibraryDb();
    ~LibraryDb();

    LibraryDb(const LibraryDb &) = delete;
    LibraryDb &operator=(const LibraryDb &) = delete;

    [[nodiscard]] bool isValid() const;
    [[nodiscard]] QString lastError() const;
    [[nodiscard]] static QString databaseFilePath();

    [[nodiscard]] QVector<Station> stations() const;
    [[nodiscard]] QSet<QString> favoriteUuids() const;
    [[nodiscard]] bool isFavorite(const QString &uuid) const;

    bool addStation(const Station &station, bool isLocal);
    bool removeStation(const QString &uuid);
    bool updateStation(const Station &station, bool isLocal);

private:
    [[nodiscard]] bool open();
    [[nodiscard]] bool migrate();
    void orphanCleanup();

    QSqlDatabase m_db;
    bool m_valid = false;
    QString m_lastError;
};
