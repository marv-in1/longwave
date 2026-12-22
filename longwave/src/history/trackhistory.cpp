// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "trackhistory.h"

#include <QDateTime>
#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

#include <KConfigGroup>
#include <KSharedConfig>

namespace
{
// Titel-Flackern (leere/gleiche StreamTitles in kurzer Folge) nicht als
// eigene Historieneinträge speichern.
constexpr qint64 MIN_TRACK_DURATION_MS = 2000;

QString databaseFilePath()
{
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    return dataDir + QStringLiteral("/history.db");
}
}

TrackHistoryModel::TrackHistoryModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_sessionStartedAt(QDateTime::currentMSecsSinceEpoch())
{
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("longwave-history"));
    m_db.setDatabaseName(databaseFilePath());
    if (!m_db.open()) {
        setError(m_db.lastError().text());
        return;
    }

    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS track_history ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "uuid TEXT NOT NULL,"
            "title TEXT NOT NULL,"
            "station_name TEXT,"
            "station_uuid TEXT,"
            "started_at INTEGER NOT NULL,"
            "ended_at INTEGER,"
            "duration_sec INTEGER)"))) {
        setError(query.lastError().text());
        return;
    }

    m_valid = true;
    load();
}

int TrackHistoryModel::count() const
{
    return static_cast<int>(m_entries.size());
}

QString TrackHistoryModel::error() const
{
    return m_error;
}

QVariantList TrackHistoryModel::sessionTracks() const
{
    return m_sessionTracks;
}

int TrackHistoryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

QVariant TrackHistoryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= static_cast<int>(m_entries.size())) {
        return {};
    }
    const HistoryRow &row = m_entries.at(index.row());

    switch (role) {
    case TrackRole:
        return QVariant::fromValue(row.track);
    case TitleRole:
        return row.track.title;
    case ArtistRole:
        // Wie im Original: „Artist" = Sendername
        return row.track.stationName;
    case StationNameRole:
        return row.track.stationName;
    case StationUuidRole:
        return row.track.stationUuid;
    case StartedAtRole:
        return row.track.startedAt;
    case DurationRole:
        return row.durationSec;
    }

    return {};
}

QHash<int, QByteArray> TrackHistoryModel::roleNames() const
{
    return {
        {TrackRole, QByteArrayLiteral("track")},
        {TitleRole, QByteArrayLiteral("title")},
        {ArtistRole, QByteArrayLiteral("artist")},
        {StationNameRole, QByteArrayLiteral("stationName")},
        {StationUuidRole, QByteArrayLiteral("stationUuid")},
        {StartedAtRole, QByteArrayLiteral("startedAt")},
        {DurationRole, QByteArrayLiteral("durationSec")},
    };
}

void TrackHistoryModel::attachToPlayer(GstPlayer *player)
{
    connect(player, &GstPlayer::currentTrackChanged, this, &TrackHistoryModel::onTrackChanged);
    connect(player, &GstPlayer::currentTrackEnded, this, &TrackHistoryModel::onTrackEnded);
}

void TrackHistoryModel::clear()
{
    if (!m_valid) {
        return;
    }
    QSqlQuery query(m_db);
    query.exec(QStringLiteral("DELETE FROM track_history"));
    load();
}

bool TrackHistoryModel::isValid() const
{
    return m_valid;
}

void TrackHistoryModel::onTrackChanged(const Track &track)
{
    if (!m_valid) {
        return;
    }
    if (track.isValid()) {
        handleTrackStart(track);
    }
}

void TrackHistoryModel::onTrackEnded()
{
    if (!m_valid) {
        return;
    }
    commitPending(QDateTime::currentMSecsSinceEpoch());
    m_pending = Track();
}

void TrackHistoryModel::handleTrackStart(const Track &track)
{
    // Läuft schon ein Track, geht er jetzt zu Ende (Titelwechsel ohne
    // separates Ende-Signal – wie gst_title_change im Original)
    if (m_pending.isValid() && m_pending.uuid != track.uuid) {
        commitPending(QDateTime::currentMSecsSinceEpoch());
    }
    m_pending = track;
}

void TrackHistoryModel::commitPending(qint64 endedAtMs)
{
    if (!m_pending.isValid() || !m_valid) {
        return;
    }

    const qint64 durationMs = endedAtMs - m_pending.startedAt;
    if (durationMs < MIN_TRACK_DURATION_MS) {
        // Zu kurzes Flackern – nicht als eigenen Eintrag speichern
        m_pending = Track();
        return;
    }

    QSqlQuery query(m_db);

    // Dedup wie im Original-TrackModel: gleicher Titel wie der neueste
    // Eintrag -> diesen ersetzen statt ein Duplikat anhängen
    query.exec(QStringLiteral("SELECT title FROM track_history ORDER BY started_at DESC, id DESC LIMIT 1"));
    if (query.next() && query.value(0).toString() == m_pending.title) {
        QSqlQuery remove(m_db);
        remove.prepare(QStringLiteral("DELETE FROM track_history WHERE id = (SELECT id FROM track_history ORDER BY started_at DESC, id DESC LIMIT 1)"));
        remove.exec();
    }

    query.prepare(QStringLiteral(
        "INSERT INTO track_history (uuid, title, station_name, station_uuid, started_at, ended_at, duration_sec) "
        "VALUES (:uuid, :title, :stationName, :stationUuid, :startedAt, :endedAt, :durationSec)"));
    query.bindValue(QStringLiteral(":uuid"), m_pending.uuid);
    query.bindValue(QStringLiteral(":title"), m_pending.title);
    query.bindValue(QStringLiteral(":stationName"), m_pending.stationName);
    query.bindValue(QStringLiteral(":stationUuid"), m_pending.stationUuid);
    query.bindValue(QStringLiteral(":startedAt"), m_pending.startedAt);
    query.bindValue(QStringLiteral(":endedAt"), endedAtMs);
    query.bindValue(QStringLiteral(":durationSec"), static_cast<int>(durationMs / 1000));
    if (!query.exec()) {
        setError(query.lastError().text());
        m_pending = Track();
        return;
    }

    m_pending = Track();
    load();
}

void TrackHistoryModel::load()
{
    beginResetModel();
    m_entries.clear();

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "SELECT uuid, title, station_name, station_uuid, started_at, duration_sec "
        "FROM track_history ORDER BY started_at DESC, id DESC LIMIT :limit"));
    query.bindValue(QStringLiteral(":limit"), maxEntries());
    query.exec();
    while (query.next()) {
        HistoryRow row;
        row.track.uuid = query.value(0).toString();
        row.track.title = query.value(1).toString();
        row.track.stationName = query.value(2).toString();
        row.track.stationUuid = query.value(3).toString();
        row.track.startedAt = query.value(4).toLongLong();
        row.durationSec = query.value(5).toInt();
        m_entries << row;
    }
    endResetModel();
    updateSessionTracks();
    Q_EMIT countChanged();
}

void TrackHistoryModel::updateSessionTracks()
{
    // „Jetzt läuft“-Seite: die letzten drei ENDEDEN Tracks dieser Sitzung
    // (der aktuell laufende ist noch pending und erscheint oben als
    // aktueller Track, nicht doppelt in dieser Liste).
    QVariantList session;
    for (const HistoryRow &row : std::as_const(m_entries)) {
        if (row.track.startedAt < m_sessionStartedAt) {
            break; // m_entries sind absteigend sortiert -> alles Weitere ist älter
        }
        QVariantMap entry;
        entry.insert(QStringLiteral("title"), row.track.title);
        entry.insert(QStringLiteral("stationName"), row.track.stationName);
        entry.insert(QStringLiteral("startedAt"), row.track.startedAt);
        entry.insert(QStringLiteral("durationSec"), row.durationSec);
        session << entry;
        if (session.size() >= 3) {
            break;
        }
    }
    if (session == m_sessionTracks) {
        return;
    }
    m_sessionTracks = session;
    Q_EMIT sessionTracksChanged();
}

int TrackHistoryModel::maxEntries() const
{
    const KConfigGroup group = KSharedConfig::openConfig(QStringLiteral("longwaverc"))->group(QStringLiteral("Playback"));
    return group.readEntry(QStringLiteral("history-max-entries"), 100);
}

void TrackHistoryModel::setError(const QString &error)
{
    if (m_error == error) {
        return;
    }
    m_error = error;
    Q_EMIT errorChanged(m_error);
}
