// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Station-Datenmodell. Feldstruktur 1:1 aus Shortwave
// (src/api/station_metadata.rs, GPL-3.0) übernommen – nur die für
// Longwave relevanten Felder.

#pragma once

#include <QJsonObject>
#include <QMetaType>
#include <QString>

class Station
{
    Q_GADGET
    Q_PROPERTY(QString uuid MEMBER uuid)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(QString url MEMBER url)
    Q_PROPERTY(QString urlResolved MEMBER urlResolved)
    Q_PROPERTY(QString homepage MEMBER homepage)
    Q_PROPERTY(QString favicon MEMBER favicon)
    Q_PROPERTY(QString tags MEMBER tags)
    Q_PROPERTY(QString country MEMBER country)
    Q_PROPERTY(QString countryCode MEMBER countryCode)
    Q_PROPERTY(QString state MEMBER state)
    Q_PROPERTY(QString language MEMBER language)
    Q_PROPERTY(QString codec MEMBER codec)
    Q_PROPERTY(int votes MEMBER votes)
    Q_PROPERTY(int bitrate MEMBER bitrate)
    Q_PROPERTY(bool hls MEMBER hls)
    Q_PROPERTY(double geoLat MEMBER geoLat)
    Q_PROPERTY(double geoLong MEMBER geoLong)

public:
    QString uuid;
    QString name;
    QString url;
    QString urlResolved;
    QString homepage;
    QString favicon;
    QString tags;
    QString country;
    QString countryCode;
    QString state;
    QString language;
    QString codec;
    int votes = 0;
    int bitrate = 0;
    bool hls = false;
    double geoLat = 0.0;
    double geoLong = 0.0;

    // Wie Shortwave SwStation::stream_url(): bevorzugt url_resolved,
    // Rückfall auf url (z. B. bei lokalen Sendern).
    [[nodiscard]] QString streamUrl() const
    {
        return urlResolved.isEmpty() ? url : urlResolved;
    }

    [[nodiscard]] bool isLocal() const
    {
        return urlResolved.isEmpty();
    }

    [[nodiscard]] QJsonObject toJson() const;

    static Station fromJson(const QJsonObject &object);

    // Vollständige JSON-Darstellung für die Bibliotheks-DB (M3),
    // kompatibel zum Shortwave-„data"-Feld.
    QString rawJson;
};
