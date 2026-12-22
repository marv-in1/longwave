// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Radio-Browser-Client. Server-Findung (DNS-Lookup + Reverse-PTR +
// Healthcheck) und Such-Endpunkte 1:1 aus Shortwave (src/api/client.rs,
// GPL-3.0) auf QNetworkAccessManager/QDnsLookup portiert.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "stationmodel.h"

class QNetworkAccessManager;
class QNetworkReply;
class QDnsLookup;

class RadioBrowserClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ isReady NOTIFY readyChanged)
    Q_PROPERTY(bool searching READ isSearching NOTIFY searchingChanged)
    Q_PROPERTY(QString server READ server NOTIFY readyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(StationModel *model READ model CONSTANT)

public:
    explicit RadioBrowserClient(QObject *parent = nullptr);

    [[nodiscard]] bool isReady() const;
    [[nodiscard]] bool isSearching() const;
    [[nodiscard]] QString server() const;
    [[nodiscard]] QString error() const;
    [[nodiscard]] StationModel *model();

    // Suche gegen /json/stations/search. Leere Filter werden weggelassen;
    // ohne alle Parameter liefert radio-browser die Top-Sender (order=votes).
    Q_INVOKABLE void search(const QString &name, const QString &country, const QString &language, const QString &tag);

    // Server-Findung erneut versuchen (z. B. nach Offline-Start).
    Q_INVOKABLE void rediscover();

Q_SIGNALS:
    void readyChanged();
    void searchingChanged();
    void errorChanged(const QString &error);

private Q_SLOTS:
    void onDnsLookupFinished();

private:
    void startServerDiscovery();
    void resolveNextPtr();
    void checkNextCandidate();
    void setSearching(bool searching);
    void setError(const QString &error);
    [[nodiscard]] static QString arpaFor(const QString &ipv4);

    QNetworkAccessManager *m_nam = nullptr;
    StationModel *m_model = nullptr;

    bool m_ready = false;
    bool m_searching = false;
    QString m_server;
    QString m_error;

    QStringList m_pendingIps;
    QStringList m_candidates;
    int m_candidateIndex = 0;
    QDnsLookup *m_ptrLookup = nullptr;
    QNetworkReply *m_activeReply = nullptr;
    QNetworkReply *m_searchReply = nullptr;
};
