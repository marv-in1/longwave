// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Migrations wörtlich aus Shortwave (data/database/migrations/*/up.sql,
// GPL-3.0) übernommen. Versionierung über PRAGMA user_version.

#include "librarydb.h"

#include <QDir>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QSqlError>
#include <QSqlQuery>

namespace
{
// 2019-07-28-193715_init/up.sql
const char *const MIGRATION_1 = R"SQL(
CREATE TABLE library (
	id 		integer NOT NULL PRIMARY KEY AUTOINCREMENT UNIQUE,
	station_id 	integer NOT NULL
);
)SQL";

// 2020-01-18-182947_station_uuid/up.sql
const char *const MIGRATION_2 = R"SQL(
CREATE TABLE librarytemp (
	id		INTEGER NOT NULL PRIMARY KEY AUTOINCREMENT UNIQUE,
	stationuuid	TEXT NOT NULL
);

INSERT INTO librarytemp(id, stationuuid)
SELECT id,station_id
FROM library;

DROP TABLE library;

ALTER TABLE librarytemp
RENAME TO library;
)SQL";

// 2021-05-07-232620_station_data/up.sql
const char *const MIGRATION_3 = R"SQL(
CREATE TABLE librarytmp (
    uuid TEXT NOT NULL PRIMARY KEY,
    is_local BOOLEAN NOT NULL DEFAULT FALSE,
    data TEXT
);

INSERT INTO librarytmp (uuid)
    SELECT stationuuid FROM library;

DROP TABLE library;
ALTER TABLE librarytmp RENAME TO library;
)SQL";

// 2021-11-09-134911_local_favicons/up.sql
const char *const MIGRATION_4 = R"SQL(
CREATE TABLE librarytmp (
    uuid TEXT NOT NULL PRIMARY KEY,
    is_local BOOLEAN NOT NULL DEFAULT FALSE,
    data TEXT,
    favicon BLOB
);

INSERT INTO librarytmp (uuid, is_local, data)
    SELECT uuid, is_local, data FROM library;

DROP TABLE library;
ALTER TABLE librarytmp RENAME TO library;
)SQL";

const std::array<const char *const, 4> MIGRATIONS = {MIGRATION_1, MIGRATION_2, MIGRATION_3, MIGRATION_4};
constexpr int SCHEMA_VERSION = 4;
}

LibraryDb::LibraryDb()
{
    m_valid = open() && migrate();
    if (m_valid) {
        orphanCleanup();
    }
}

LibraryDb::~LibraryDb()
{
    if (m_db.isOpen()) {
        m_db.close();
    }
}

bool LibraryDb::isValid() const
{
    return m_valid;
}

QString LibraryDb::lastError() const
{
    return m_lastError;
}

QString LibraryDb::databaseFilePath()
{
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    return dataDir + QStringLiteral("/library.db");
}

bool LibraryDb::open()
{
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("longwave-library"));
    m_db.setDatabaseName(databaseFilePath());
    if (!m_db.open()) {
        m_lastError = m_db.lastError().text();
        return false;
    }
    return true;
}

bool LibraryDb::migrate()
{
    QSqlQuery query(m_db);

    int version = 0;
    if (!query.exec(QStringLiteral("PRAGMA user_version")) || !query.next()) {
        m_lastError = query.lastError().text();
        return false;
    }
    version = query.value(0).toInt();

    if (version > SCHEMA_VERSION) {
        m_lastError = QStringLiteral("Library schema version %1 is newer than supported").arg(version);
        return false;
    }

    for (int index = version; index < SCHEMA_VERSION; ++index) {
        // QSqlQuery::exec() führt nur das ERSTE Statement eines Strings aus.
        // Die Shortwave-Migrationen sind Mehrfach-Statements -> einzeln
        // ausführen (keine Semikolons innerhalb von Literalen).
        const QStringList statements = QString::fromUtf8(MIGRATIONS.at(static_cast<size_t>(index)))
                                           .split(u';', Qt::SkipEmptyParts);
        for (const QString &statement : statements) {
            const QString trimmed = statement.trimmed();
            if (trimmed.isEmpty()) {
                continue;
            }
            if (!query.exec(trimmed)) {
                m_lastError = QStringLiteral("Migration %1 failed: %2").arg(index + 1).arg(query.lastError().text());
                return false;
            }
        }
    }

    if (version < SCHEMA_VERSION) {
        if (!query.exec(QStringLiteral("PRAGMA user_version = %1").arg(SCHEMA_VERSION))) {
            m_lastError = query.lastError().text();
            return false;
        }
    }

    return true;
}

void LibraryDb::orphanCleanup()
{
    // Wie im Original: lokale Stationen ohne Daten sind unbrauchbar -> entfernen
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("DELETE FROM library WHERE is_local = 1 AND (data IS NULL OR data = '')"));
    query.exec();
}

QVector<Station> LibraryDb::stations() const
{
    QVector<Station> result;

    QSqlQuery query(m_db);
    query.exec(QStringLiteral("SELECT uuid, is_local, data FROM library"));
    while (query.next()) {
        const QString uuid = query.value(0).toString();
        const bool isLocal = query.value(1).toBool();
        const QString data = query.value(2).toString();

        Station station;
        if (!data.isEmpty()) {
            const QJsonDocument document = QJsonDocument::fromJson(data.toUtf8());
            if (document.isObject()) {
                station = Station::fromJson(document.object());
            }
        }
        if (station.name.isEmpty()) {
            station.uuid = uuid;
        }
        station.uuid = uuid;
        if (isLocal) {
            // Lokale Sender tragen ihre URL in „url" (kein url_resolved)
            station.urlResolved = QString();
        }
        station.rawJson = data;
        result << station;
    }

    // Sortierung nach Name aufsteigend (wie gschema library-sorting = "name")
    std::sort(result.begin(), result.end(), [](const Station &a, const Station &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });

    return result;
}

QSet<QString> LibraryDb::favoriteUuids() const
{
    QSet<QString> result;

    QSqlQuery query(m_db);
    query.exec(QStringLiteral("SELECT uuid FROM library"));
    while (query.next()) {
        result.insert(query.value(0).toString());
    }
    return result;
}

bool LibraryDb::isFavorite(const QString &uuid) const
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("SELECT 1 FROM library WHERE uuid = :uuid"));
    query.bindValue(QStringLiteral(":uuid"), uuid);
    query.exec();
    return query.next();
}

bool LibraryDb::addStation(const Station &station, bool isLocal)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO library (uuid, is_local, data) VALUES (:uuid, :isLocal, :data)"));
    query.bindValue(QStringLiteral(":uuid"), station.uuid);
    query.bindValue(QStringLiteral(":isLocal"), isLocal ? 1 : 0);
    query.bindValue(QStringLiteral(":data"),
                    station.rawJson.isEmpty()
                        ? QString::fromUtf8(QJsonDocument(station.toJson()).toJson(QJsonDocument::Compact))
                        : station.rawJson);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }
    return true;
}

bool LibraryDb::removeStation(const QString &uuid)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("DELETE FROM library WHERE uuid = :uuid"));
    query.bindValue(QStringLiteral(":uuid"), uuid);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }
    return true;
}

bool LibraryDb::updateStation(const Station &station, bool isLocal)
{
    return addStation(station, isLocal);
}
