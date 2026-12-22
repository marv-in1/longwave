// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Track-Historie („Zuletzt gespielt"), lokal persistiert.
//
// Design analog zum Original-TrackModel (src/audio/track_model.rs):
//  - Neueste Einträge zuerst
//  - Gleicher Titel wie der letzte Eintrag -> ersetzt ihn statt Duplikate
//    zu erzeugen (Station-Jingles spammen die Historie nicht voll)
//  - Begrenzung auf max_count Einträge (hier persistiert: config-Key
//    history-max-entries, Default 100; das Original hält 10 im Speicher)
//
// Persistiert in eigener SQLite-Datei (history.db), damit library.db
// byte-kompatibel zum Shortwave-Original bleibt (D-026).

#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QVector>

#include "../player/gstplayer.h"
#include "../player/track.h"

#include <QSqlDatabase>

class TrackHistoryModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // Tracks der laufenden App-Sitzung (neueste zuerst, max. 3) für die
    // „Jetzt läuft“-Seite; aktualisiert sich automatisch mit der Historie.
    Q_PROPERTY(QVariantList sessionTracks READ sessionTracks NOTIFY sessionTracksChanged)

public:
    enum Roles {
        TrackRole = Qt::UserRole + 1,
        TitleRole,
        StationNameRole,
        StationUuidRole,
        StartedAtRole,
        DurationRole,
        ArtistRole,
    };

    explicit TrackHistoryModel(QObject *parent = nullptr);

    [[nodiscard]] int count() const;
    [[nodiscard]] QString error() const;
    // Neueste zuerst, maximal 3, nur Einträge ab App-Start („diese Sitzung“)
    [[nodiscard]] QVariantList sessionTracks() const;

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    // Verbindet die Player-Signale (Track startet/endet)
    void attachToPlayer(GstPlayer *player);

    Q_INVOKABLE void clear();
    [[nodiscard]] bool isValid() const;

Q_SIGNALS:
    void countChanged();
    void errorChanged(const QString &error);
    void sessionTracksChanged();

private Q_SLOTS:
    void onTrackChanged(const Track &track);
    void onTrackEnded();

private:
    struct HistoryRow {
        Track track;
        int durationSec = 0;
    };

    void handleTrackStart(const Track &track);
    void commitPending(qint64 endedAtMs);
    void load();
    void updateSessionTracks();
    void setError(const QString &error);
    [[nodiscard]] int maxEntries() const;

    QSqlDatabase m_db;
    bool m_valid = false;
    Track m_pending;
    QVector<HistoryRow> m_entries;
    QString m_error;
    QVariantList m_sessionTracks;
    qint64 m_sessionStartedAt = 0;
};
