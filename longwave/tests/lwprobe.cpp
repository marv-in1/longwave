// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// lwprobe – headloser Smoke-Test des Longwave-Kerns:
//  1. Server-Findung (inkl. Failover) + Live-Suche
//  2. Wiedergabe über GStreamer (LONGWAVE_AUDIO_SINK=fakesink im Testlauf)
//  3. Bibliotheks-CRUD: Favorit hinzufügen/entfernen, lokalen Sender anlegen
//     und entfernen (SQLite, Schema wie im Shortwave-Original)
//  4. MPRIS-Round-Trip über den Session-Bus: Properties abrufen, Volume
//     setzen, PlayPause/Pause/Stop fernsteuern (Plasma-Medienwidget-Sicht)
// Exit 0 = Suche UND Wiedergabe UND Bibliothekstest UND MPRIS erfolgreich.

#include <QCoreApplication>
#include <QString>
#include <QTimer>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>

#include <cmath>
#include <cstdio>

#include "library/librarymodel.h"
#include "history/trackhistory.h"
#include "mpris/mpris.h"
#include "player/gstplayer.h"
#include "player/track.h"
#include "radiobrowser/client.h"
#include "radiobrowser/stationmodel.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    // AppDataLocation für die Bibliotheks-DB (wie in der App selbst)
    QCoreApplication::setOrganizationName(QStringLiteral("KDE"));
    QCoreApplication::setApplicationName(QStringLiteral("longwave"));

    RadioBrowserClient client;
    GstPlayer player;
    LibraryModel library;
    TrackHistoryModel history;
    history.attachToPlayer(&player);
    MprisController mpris(&player);

    int results = 0;
    bool played = false;
    bool playbackStarted = false;
    bool libraryOk = false;
    bool trackOk = false;
    bool historyOk = false;
    bool mprisOk = false;
    Station firstStation;

    QObject::connect(&player, &GstPlayer::currentTrackChanged, &player, [&](const Track &track) {
        std::fprintf(stderr, "[lwprobe] Track: title='%s' artist='%s' startedAt=%lld\n",
                      track.title.toUtf8().constData(),
                      player.artist().toUtf8().constData(),
                      track.startedAt);
        if (track.isValid()) {
            // Heuristik wie im Original: Artist = Sendername
            trackOk = player.artist() == firstStation.name;
            std::fprintf(stderr, "[lwprobe] Track-Heuristik (Artist==Sendername): %s\n",
                         trackOk ? "ok" : "FEHLER");
        }
    });
    QObject::connect(&player, &GstPlayer::currentTrackEnded, &player, [&]() {
        std::fprintf(stderr, "[lwprobe] Track beendet (Wiedergabe/Station endet)\n");
    });

    QObject::connect(&client, &RadioBrowserClient::readyChanged, &client, [&client]() {
        std::fprintf(stderr, "[lwprobe] ready=%s server=%s\n",
                     client.isReady() ? "true" : "false",
                     qPrintable(client.server()));
    });
    QObject::connect(&client, &RadioBrowserClient::errorChanged, &client, [&client](const QString &error) {
        if (!error.isEmpty()) {
            std::fprintf(stderr, "[lwprobe] client error: %s\n", qPrintable(error));
        }
    });
    QObject::connect(client.model(), &StationModel::countChanged, &client, [&]() {
        results = client.model()->count();
        std::fprintf(stderr, "[lwprobe] Suchergebnisse: %d\n", results);

        if (results > 0 && !playbackStarted) {
            const int limit = results < 20 ? results : 20;
            for (int i = 0; i < limit; ++i) {
                const Station station = client.model()->stationAt(i);
                const QString url = station.streamUrl();
                if (url.startsWith(QLatin1String("http"))) {
                    playbackStarted = true;
                    firstStation = station;
                    std::fprintf(stderr, "[lwprobe] spiele: %s (%s)\n",
                                 station.name.toUtf8().constData(),
                                 url.toUtf8().constData());
                    player.playStation(station);
                    break;
                }
            }
        }
    });

    QObject::connect(&player, &GstPlayer::stateChanged, &player, [&]() {
        std::fprintf(stderr, "[lwprobe] player: playing=%s loading=%s\n",
                     player.playing() ? "true" : "false",
                     player.loading() ? "true" : "false");
        if (player.playing()) {
            played = true;
        }
    });
    QObject::connect(&player, &GstPlayer::titleChanged, &player, [&player]() {
        std::fprintf(stderr, "[lwprobe] ICY-Titel: %s\n", player.title().toUtf8().constData());
    });
    QObject::connect(&player, &GstPlayer::errorChanged, &player, [&player](const QString &error) {
        if (!error.isEmpty()) {
            std::fprintf(stderr, "[lwprobe] player error: %s\n", qPrintable(error));
        }
    });

    // --- Bibliothekstest (nach Start der Wiedergabe) ---
    QTimer::singleShot(30000, &app, [&]() {
        bool ok = true;

        library.addFavorite(firstStation);
        ok = ok && library.count() == 1 && library.isFavorite(firstStation.uuid);
        std::fprintf(stderr, "[lwprobe] Favorit hinzugefügt: count=%d ok=%s\n",
                     library.count(), (library.count() == 1 && library.isFavorite(firstStation.uuid)) ? "true" : "false");

        library.addLocalStation(QStringLiteral("Longwave Test FM"),
                                 QStringLiteral("https://example.org/stream.mp3"));
        ok = ok && library.count() == 2;
        Station localStation;
        for (int i = 0; i < library.count(); ++i) {
            const Station s = library.stationAt(i);
            if (s.name == QLatin1String("Longwave Test FM")) {
                localStation = s;
            }
        }
        ok = ok && !localStation.uuid.isEmpty() && localStation.isLocal();
        std::fprintf(stderr, "[lwprobe] Lokaler Sender angelegt: count=%d isLocal=%s ok=%s\n",
                     library.count(),
                     localStation.isLocal() ? "true" : "false",
                     (library.count() == 2 && localStation.isLocal()) ? "true" : "false");

        library.removeFavorite(firstStation.uuid);
        ok = ok && library.count() == 1 && !library.isFavorite(firstStation.uuid);
        std::fprintf(stderr, "[lwprobe] Favorit entfernt: count=%d ok=%s\n",
                     library.count(), library.count() == 1 ? "true" : "false");

        if (!localStation.uuid.isEmpty()) {
            library.removeFavorite(localStation.uuid);
        }
        ok = ok && library.count() == 0;
        std::fprintf(stderr, "[lwprobe] Lokaler Sender entfernt: count=%d ok=%s\n",
                     library.count(), library.count() == 0 ? "true" : "false");

        if (!library.error().isEmpty()) {
            std::fprintf(stderr, "[lwprobe] library error: %s\n", qPrintable(library.error()));
            ok = false;
        }

        libraryOk = ok;
    });

    QTimer::singleShot(1200, &app, [&client]() {
        client.search(QStringLiteral("rock"), {}, {}, {});
    });

    // --- MPRIS: Round-Trip über den Session-Bus (während der Wiedergabe) ---
    QTimer::singleShot(38000, &app, [&]() {
        const QString service = QStringLiteral("org.mpris.MediaPlayer2.org.kde.longwave");
        const QString path = QStringLiteral("/org/mpris/MediaPlayer2");
        const QDBusConnection bus = QDBusConnection::sessionBus();

        if (!bus.isConnected() || !mpris.isRegistered()) {
            std::fprintf(stderr, "[lwprobe] mpris: FEHLER Service nicht registriert (bus=%s)\n",
                         bus.isConnected() ? "ok" : "fehlt");
            mprisOk = false;
            return;
        }
        bool ok = true;

        // Root-Interface: Identity
        QDBusInterface root(service, path, QStringLiteral("org.mpris.MediaPlayer2"), bus);
        const QString identity = root.property("Identity").toString();
        ok = ok && identity == QLatin1String("Longwave");
        std::fprintf(stderr, "[lwprobe] mpris: Identity='%s'\n", identity.toUtf8().constData());

        QDBusInterface pr(service, path, QStringLiteral("org.mpris.MediaPlayer2.Player"), bus);

        // 1) PlaybackStatus "Playing" während der Wiedergabe
        const QString status = pr.property("PlaybackStatus").toString();
        ok = ok && status == QLatin1String("Playing");
        std::fprintf(stderr, "[lwprobe] mpris: PlaybackStatus='%s' (erwartet 'Playing')\n",
                      status.toUtf8().constData());

        // 2) Metadata: Titel (Track-Titel oder Sendername), Artist=Sendername,
        //    trackid (Objektpfad) und Stream-URL
        const QVariantMap metadata = pr.property("Metadata").toMap();
        const QString metaTitle = metadata.value(QStringLiteral("xesam:title")).toString();
        const QStringList metaArtists = metadata.value(QStringLiteral("xesam:artist")).toStringList();
        const QString metaUrl = metadata.value(QStringLiteral("xesam:url")).toString();
        const QString trackId = metadata.value(QStringLiteral("mpris:trackid"))
                                    .value<QDBusObjectPath>().path();
        const QString expectedTitle = trackDisplayTitle(player.currentTrack(), player.stationName());
        const bool urlOk = metaUrl == firstStation.streamUrl();
        const bool trackIdOk = trackId.startsWith(QLatin1String("/org/mpris/MediaPlayer2/Track/"));
        bool artistOk = true;
        if (player.hasTrack()) {
            artistOk = metaArtists == QStringList{player.artist()};
        }
        ok = ok && metaTitle == expectedTitle && urlOk && trackIdOk && artistOk;
        std::fprintf(stderr, "[lwprobe] mpris: title='%s' artists=%d url_ok=%s trackid='%s' artist_ok=%s\n",
                      metaTitle.toUtf8().constData(), metaArtists.size(),
                      urlOk ? "true" : "false", trackId.toUtf8().constData(),
                      artistOk ? "true" : "false");

        // 3) Volume: Get entspricht player.volume(), Set landet im Player
        const double volumeBefore = pr.property("Volume").toDouble();
        bool volumeOk = std::abs(volumeBefore - player.volume()) < 0.01;
        pr.setProperty("Volume", 0.35);
        volumeOk = volumeOk && std::abs(player.volume() - 0.35) < 0.01;
        pr.setProperty("Volume", volumeBefore);
        volumeOk = volumeOk && std::abs(player.volume() - volumeBefore) < 0.01;
        ok = ok && volumeOk;
        std::fprintf(stderr, "[lwprobe] mpris: Volume get=%.2f set(0.35)->player=%.2f ok=%s\n",
                      volumeBefore, player.volume(), volumeOk ? "true" : "false");

        // 4) PlayPause über den Bus -> pausiert
        pr.call(QStringLiteral("PlayPause"));
        const QString pausedStatus = pr.property("PlaybackStatus").toString();
        const bool pausedOk = !player.playing() && player.isPaused()
                              && pausedStatus == QLatin1String("Paused");
        std::fprintf(stderr, "[lwprobe] mpris: PlayPause -> '%s' playing=%s paused=%s\n",
                      pausedStatus.toUtf8().constData(),
                      player.playing() ? "true" : "false",
                      player.isPaused() ? "true" : "false");
        ok = ok && pausedOk;

        // 5) PlayPause über den Bus -> wieder Wiedergabe
        pr.call(QStringLiteral("PlayPause"));
        const QString resumedStatus = pr.property("PlaybackStatus").toString();
        const bool resumedOk = player.playing() && !player.isPaused()
                               && resumedStatus == QLatin1String("Playing");
        std::fprintf(stderr, "[lwprobe] mpris: PlayPause -> '%s' playing=%s\n",
                      resumedStatus.toUtf8().constData(),
                      player.playing() ? "true" : "false");
        ok = ok && resumedOk;

        // 6) Stop über den Bus -> "Stopped" (Station bleibt für Play geparkt)
        pr.call(QStringLiteral("Stop"));
        const QString stoppedStatus = pr.property("PlaybackStatus").toString();
        const bool stoppedOk = !player.playing() && stoppedStatus == QLatin1String("Stopped");
        std::fprintf(stderr, "[lwprobe] mpris: Stop -> '%s' playing=%s\n",
                      stoppedStatus.toUtf8().constData(),
                      player.playing() ? "true" : "false");
        ok = ok && stoppedOk;

        mprisOk = ok;
        std::fprintf(stderr, "[lwprobe] mpris: ok=%s\n", mprisOk ? "true" : "false");
    });

    // --- Final: Stop beendet den laufenden Track synchron -> Historie prüfen ---
    QTimer::singleShot(45000, &app, [&]() {
        player.stop();

        std::fprintf(stderr, "[lwprobe] Historie nach Stop: count=%d (erwartet >= 1)\n", history.count());
        historyOk = history.count() >= 1;
        if (history.count() > 0) {
            // Neuesten Eintrag prüfen (Titel + Sender + Dauer)
            const QModelIndex idx = history.index(0, 0);
            const QString title = idx.data(TrackHistoryModel::TitleRole).toString();
            const QString station = idx.data(TrackHistoryModel::StationNameRole).toString();
            const int durationSec = idx.data(TrackHistoryModel::DurationRole).toInt();
            std::fprintf(stderr, "[lwprobe] Neuester Eintrag: '%s' @ %s (%d s)\n",
                          title.toUtf8().constData(), station.toUtf8().constData(), durationSec);
            historyOk = historyOk && !title.isEmpty() && !station.isEmpty();

            history.clear();
            historyOk = historyOk && history.count() == 0;
            std::fprintf(stderr, "[lwprobe] clear(): count=%d ok=%s\n",
                          history.count(), history.count() == 0 ? "true" : "false");
        }
        if (!history.error().isEmpty()) {
            std::fprintf(stderr, "[lwprobe] history error: %s\n", qPrintable(history.error()));
            historyOk = false;
        }

        std::fprintf(stderr, "[lwprobe] fertig: results=%d played=%s library=%s track=%s history=%s mpris=%s\n",
                     results, played ? "true" : "false", libraryOk ? "true" : "false",
                     trackOk ? "true" : "false", historyOk ? "true" : "false",
                     mprisOk ? "true" : "false");
        app.exit(played && libraryOk && trackOk && historyOk && mprisOk ? 0 : 2);
    });

    return app.exec();
}
