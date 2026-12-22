// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Track = der aktuell gespielte Song (ICY-Streamtitel), wie SwTrack im
// Original (src/audio/track.rs). Aufnahme-Felder (state, file, saved_to)
// folgen mit M5; für M4 reicht die Anzeige-/Historie-Repräsentation.

#pragma once

#include <QMetaType>
#include <QString>

class Track
{
    Q_GADGET
    Q_PROPERTY(QString uuid MEMBER uuid)
    Q_PROPERTY(QString title MEMBER title)
    Q_PROPERTY(QString stationName MEMBER stationName)
    Q_PROPERTY(QString stationUuid MEMBER stationUuid)
    Q_PROPERTY(qint64 startedAt MEMBER startedAt)

public:
    QString uuid;
    QString title;
    QString stationName;
    QString stationUuid;

    // Epoch-Millisekunden, Zeitpunkt des Track-Wechsels
    qint64 startedAt = 0;

    [[nodiscard]] bool isValid() const
    {
        return !uuid.isEmpty();
    }
};

Q_DECLARE_METATYPE(Track)

// Portiert aus Shortwave utils.rs::title_and_artist: KEIN String-Splitting!
// Läuft ein Track: (Track-Titel, Sendername als „Artist").
// Ohne Track: (Sendername, kein Artist).
[[nodiscard]] inline QString trackDisplayTitle(const Track &track, const QString &stationName)
{
    return track.isValid() && !track.title.isEmpty() ? track.title : stationName;
}

[[nodiscard]] inline QString trackDisplayArtist(const Track &track, const QString &stationName)
{
    return track.isValid() && !track.title.isEmpty() ? stationName : QString();
}
