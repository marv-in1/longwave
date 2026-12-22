// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "station.h"

#include <QJsonDocument>

namespace
{
QString stringField(const QJsonObject &object, const char *key)
{
    return object.value(QLatin1String(key)).toString();
}

// Radio-browser liefert Zahlen meist als JSON-Zahlen, einzelne Felder
// gelegentlich als String – beides tolerieren.
int intField(const QJsonObject &object, const char *key)
{
    const QJsonValue value = object.value(QLatin1String(key));
    if (value.isDouble()) {
        return value.toInt();
    }
    bool ok = false;
    const int parsed = value.toString().toInt(&ok);
    return ok ? parsed : 0;
}
}

Station Station::fromJson(const QJsonObject &object)
{
    Station station;
    station.uuid = stringField(object, "stationuuid");
    station.name = stringField(object, "name");
    station.url = stringField(object, "url");
    station.urlResolved = stringField(object, "url_resolved");
    station.homepage = stringField(object, "homepage");
    station.favicon = stringField(object, "favicon");
    station.tags = stringField(object, "tags");
    station.country = stringField(object, "country");
    station.countryCode = stringField(object, "countrycode");
    station.state = stringField(object, "state");
    station.language = stringField(object, "language");
    station.codec = stringField(object, "codec");
    station.votes = intField(object, "votes");
    station.bitrate = intField(object, "bitrate");
    station.hls = intField(object, "hls") != 0;
    station.geoLat = object.value(QLatin1String("geo_lat")).toDouble(0.0);
    station.geoLong = object.value(QLatin1String("geo_long")).toDouble(0.0);
    station.rawJson = QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
    return station;
}

QJsonObject Station::toJson() const
{
    QJsonObject object;
    object.insert(QStringLiteral("stationuuid"), uuid);
    object.insert(QStringLiteral("name"), name);
    object.insert(QStringLiteral("url"), url);
    object.insert(QStringLiteral("url_resolved"), urlResolved);
    object.insert(QStringLiteral("homepage"), homepage);
    object.insert(QStringLiteral("favicon"), favicon);
    object.insert(QStringLiteral("tags"), tags);
    object.insert(QStringLiteral("country"), country);
    object.insert(QStringLiteral("countrycode"), countryCode);
    object.insert(QStringLiteral("state"), state);
    object.insert(QStringLiteral("language"), language);
    object.insert(QStringLiteral("codec"), codec);
    object.insert(QStringLiteral("votes"), votes);
    object.insert(QStringLiteral("bitrate"), bitrate);
    object.insert(QStringLiteral("hls"), hls ? 1 : 0);
    object.insert(QStringLiteral("geo_lat"), geoLat);
    object.insert(QStringLiteral("geo_long"), geoLong);
    return object;
}
