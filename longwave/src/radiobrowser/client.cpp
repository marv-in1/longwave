// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "client.h"

#include <KLocalizedString>

#include <QDnsLookup>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>

#include <algorithm>
#include <random>

namespace
{
// Lookup-Domain wie im Shortwave-Original (gschema „api-lookup-domain").
const QString LOOKUP_DOMAIN = QStringLiteral("all.api.radio-browser.info");

// Fallback, falls DNS nicht auflöst (z. B. restriktive Netze) – die
// bekannten Community-Server, vgl. radio-browser.info.
const QStringList FALLBACK_SERVERS = {
    QStringLiteral("de1.api.radio-browser.info"),
    QStringLiteral("de2.api.radio-browser.info"),
    QStringLiteral("at1.api.radio-browser.info"),
    QStringLiteral("fi1.api.radio-browser.info"),
};

const QString USER_AGENT = QStringLiteral("Longwave/0.1.0 (org.kde.longwave; KDE/Linux)");
constexpr int REQUEST_TIMEOUT_MS = 8000;
constexpr int HEALTH_TIMEOUT_MS = 6000;

void setCommonHeaders(QNetworkRequest &request, int timeoutMs)
{
    request.setRawHeader(QByteArrayLiteral("User-Agent"), USER_AGENT.toUtf8());
    request.setRawHeader(QByteArrayLiteral("Accept"), QByteArrayLiteral("application/json"));
    request.setTransferTimeout(timeoutMs);
}
}

RadioBrowserClient::RadioBrowserClient(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
    , m_model(new StationModel(this))
{
    qRegisterMetaType<Station>();
    startServerDiscovery();
}

bool RadioBrowserClient::isReady() const
{
    return m_ready;
}

bool RadioBrowserClient::isSearching() const
{
    return m_searching;
}

QString RadioBrowserClient::server() const
{
    return m_server;
}

QString RadioBrowserClient::error() const
{
    return m_error;
}

StationModel *RadioBrowserClient::model()
{
    return m_model;
}

void RadioBrowserClient::rediscover()
{
    startServerDiscovery();
}

void RadioBrowserClient::startServerDiscovery()
{
    m_ready = false;
    m_candidates.clear();
    m_candidateIndex = 0;
    setError({});

    // 1) Forward-Lookup: alle IPs des API-Clusters (wie Shortwave)
    auto *lookup = new QDnsLookup(QDnsLookup::A, LOOKUP_DOMAIN, this);
    connect(lookup, &QDnsLookup::finished, this, &RadioBrowserClient::onDnsLookupFinished);
    lookup->lookup();
}

void RadioBrowserClient::onDnsLookupFinished()
{
    auto *lookup = qobject_cast<QDnsLookup *>(sender());
    if (!lookup) {
        return;
    }
    lookup->deleteLater();

    if (lookup->error() == QDnsLookup::NoError) {
        for (const QDnsHostAddressRecord &record : lookup->hostAddressRecords()) {
            if (record.value().protocol() == QAbstractSocket::IPv4Protocol) {
                m_pendingIps << record.value().toString();
            }
        }
        // Mischen, damit nicht immer derselbe Server genutzt wird (wie Shortwave)
        std::shuffle(m_pendingIps.begin(), m_pendingIps.end(), std::mt19937(std::random_device{}()));
    }

    resolveNextPtr();
}

void RadioBrowserClient::resolveNextPtr()
{
    if (!m_pendingIps.isEmpty()) {
        // 2) Reverse-Lookup pro IP, um den TLS-fähigen Hostnamen zu bekommen
        const QString ip = m_pendingIps.takeFirst();
        m_ptrLookup = new QDnsLookup(QDnsLookup::PTR, arpaFor(ip), this);
        connect(m_ptrLookup, &QDnsLookup::finished, this, [this]() {
            QStringList names;
            if (m_ptrLookup->error() == QDnsLookup::NoError) {
                for (const QDnsDomainNameRecord &record : m_ptrLookup->canonicalNameRecords()) {
                    // Trailing „." stört die TLS-Verifikation (wie im Original)
                    const QString value = record.value();
                    names << (value.endsWith(u'.') ? value.chopped(1) : value);
                }
            }
            m_ptrLookup->deleteLater();
            m_ptrLookup = nullptr;
            for (const QString &name : std::as_const(names)) {
                const QString host = QStringLiteral("https://") + name + u'/';
                if (!m_candidates.contains(host)) {
                    m_candidates << host;
                }
            }
            resolveNextPtr();
        });
        m_ptrLookup->lookup();
        return;
    }

    // Fallback-Server anhängen und mit dem Healthcheck beginnen
    for (const QString &host : FALLBACK_SERVERS) {
        const QString url = QStringLiteral("https://") + host + u'/';
        if (!m_candidates.contains(url)) {
            m_candidates << url;
        }
    }
    checkNextCandidate();
}

void RadioBrowserClient::checkNextCandidate()
{
    if (m_candidateIndex >= m_candidates.size()) {
        setError(i18n("No radio-browser server reachable"));
        Q_EMIT readyChanged();
        return;
    }

    const QString candidate = m_candidates.at(m_candidateIndex++);
    QNetworkRequest request(QUrl(candidate + QStringLiteral("json/stats")));
    setCommonHeaders(request, HEALTH_TIMEOUT_MS);

    m_activeReply = m_nam->get(request);
    connect(m_activeReply, &QNetworkReply::finished, this, [this, candidate]() {
        QNetworkReply *reply = m_activeReply;
        const QByteArray body = reply->readAll();
        const bool ok = reply->error() == QNetworkReply::NoError;
        reply->deleteLater();
        m_activeReply = nullptr;

        const QJsonObject stats = QJsonDocument::fromJson(body).object();
        const bool usable = ok && stats.contains(QStringLiteral("stations"));

        if (usable) {
            m_server = candidate;
            m_ready = true;
            setError({});
            Q_EMIT readyChanged();
        } else {
            checkNextCandidate();
        }
    });
}

void RadioBrowserClient::search(const QString &name, const QString &country, const QString &language, const QString &tag)
{
    if (!m_ready) {
        setError(i18n("Not connected to a radio-browser server yet"));
        return;
    }
    if (m_searchReply) {
        m_searchReply->abort();
        m_searchReply->deleteLater();
        m_searchReply = nullptr;
    }

    // Parameter wie in Shortwave station_request.rs (hidebroken=true,
    // order=votes, reverse=true) – ohne Parameter: Top-Sender.
    QUrlQuery query;
    auto add = [&query](const char *key, const QString &value) {
        if (!value.trimmed().isEmpty()) {
            query.addQueryItem(QLatin1String(key), value.trimmed());
        }
    };
    add("name", name);
    add("country", country);
    add("country_exact", QStringLiteral("false"));
    add("language", language);
    add("language_exact", QStringLiteral("false"));
    add("tag", tag);
    add("tag_exact", QStringLiteral("false"));
    add("order", QStringLiteral("votes"));
    add("reverse", QStringLiteral("true"));
    add("limit", QStringLiteral("150"));
    add("hidebroken", QStringLiteral("true"));

    QNetworkRequest request(QUrl(m_server + QStringLiteral("json/stations/search?") + query.toString(QUrl::FullyEncoded)));
    setCommonHeaders(request, REQUEST_TIMEOUT_MS);

    setSearching(true);
    m_searchReply = m_nam->get(request);
    connect(m_searchReply, &QNetworkReply::finished, this, [this]() {
        QNetworkReply *reply = m_searchReply;
        m_searchReply = nullptr;
        const QByteArray body = reply->readAll();
        const bool ok = reply->error() == QNetworkReply::NoError;
        reply->deleteLater();

        setSearching(false);
        if (!ok) {
            setError(i18n("Search failed: %1", QString::fromUtf8(body.constData())));
            m_model->setStations({});
            return;
        }

        const QJsonArray array = QJsonDocument::fromJson(body).array();
        QVector<Station> stations;
        stations.reserve(array.size());
        for (const QJsonValue &value : array) {
            stations << Station::fromJson(value.toObject());
        }
        m_model->setStations(stations);
        setError({});
    });
}

void RadioBrowserClient::setSearching(bool searching)
{
    if (m_searching == searching) {
        return;
    }
    m_searching = searching;
    Q_EMIT searchingChanged();
}

void RadioBrowserClient::setError(const QString &error)
{
    if (m_error == error) {
        return;
    }
    m_error = error;
    Q_EMIT errorChanged(m_error);
}

QString RadioBrowserClient::arpaFor(const QString &ipv4)
{
    const QStringList parts = ipv4.split(u'.');
    if (parts.size() != 4) {
        return {};
    }
    QString arpa;
    for (int i = 3; i >= 0; --i) {
        arpa += parts.at(i) + u'.';
    }
    arpa += QStringLiteral("in-addr.arpa");
    return arpa;
}
