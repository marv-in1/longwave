// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// GStreamer-Player (C-API). Design 1:1 aus Shortwave portiert
// (src/audio/gstreamer_backend.rs + player.rs, GPL-3.0):
//  - Pipeline: uridecodebin(use-buffering) ! audioconvert ! audioresample
//    ! tee ! queue ! <audiosink>   (tee für die Aufnahme in M5 vorbereitet)
//  - Volumen/Mute am Platform-Audiosink, Kubisch(UI) <-> Linear(Sink)
//  - Buffering-Zustandsmaschine mit Pad-Probe-Pause für Nicht-Live-Streams
//  - ICY-Track-Titel via GST_TAG_TITLE mit Dedup
//  - Restore von Volumen + letztem Sender über KConfig (Keys wie gschema)

#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

#include "../radiobrowser/station.h"
#include "track.h"

#include <gst/gst.h>

class GstPlayer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY stateChanged)
    Q_PROPERTY(bool hasStation READ hasStation NOTIFY stationChanged)
    Q_PROPERTY(bool muted READ isMuted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(float volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY currentTrackChanged)
    Q_PROPERTY(QString stationName READ stationName NOTIFY stationChanged)
    Q_PROPERTY(QString stationUuid READ stationUuid NOTIFY stationChanged)
    Q_PROPERTY(QString stationFavicon READ stationFavicon NOTIFY stationChanged)
    Q_PROPERTY(QString streamUrl READ streamUrl NOTIFY stationChanged)
    Q_PROPERTY(bool paused READ isPaused NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(Track currentTrack READ currentTrack NOTIFY currentTrackChanged)
    Q_PROPERTY(bool hasTrack READ hasTrack NOTIFY currentTrackChanged)

public:
    explicit GstPlayer(QObject *parent = nullptr);
    ~GstPlayer() override;

    [[nodiscard]] bool playing() const;
    [[nodiscard]] bool loading() const;
    [[nodiscard]] bool hasStation() const;
    [[nodiscard]] bool isMuted() const;
    [[nodiscard]] float volume() const;
    [[nodiscard]] QString title() const;
    [[nodiscard]] QString artist() const;
    [[nodiscard]] QString stationName() const;
    [[nodiscard]] QString stationUuid() const;
    // Logo/Favicon des aktuellen Senders (radio-browser-Daten), leer ohne Station
    [[nodiscard]] QString stationFavicon() const;
    // Aktuelle Stream-URL (leer ohne Station) – u. a. für MPRIS xesam:url
    [[nodiscard]] QString streamUrl() const;
    // true, wenn die Wiedergabe vom Nutzer pausiert ist (Pipeline PAUSED,
    // Station bleibt geparkt). Für UI-Icon und MPRIS PlaybackStatus.
    [[nodiscard]] bool isPaused() const;
    [[nodiscard]] QString error() const;
    [[nodiscard]] Track currentTrack() const;
    [[nodiscard]] bool hasTrack() const;

    // Sender übernehmen und sofort wiedergeben
    Q_INVOKABLE void playStation(const Station &station);
    // Sender übernehmen OHNE Wiedergabe (Restore beim Start, wie Shortwave)
    Q_INVOKABLE void setStation(const Station &station);
    Q_INVOKABLE void togglePlayPause();
    // Explizite Intents für die „Jetzt läuft“-Seite (Play startet weiter,
    // Pause pausiert – kein Toggle, damit die Buttons vorhersehbar sind)
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void increaseVolume();
    Q_INVOKABLE void decreaseVolume();

    void setVolume(float volume);
    void setMuted(bool muted);

Q_SIGNALS:
    void stateChanged();
    void stationChanged();
    void volumeChanged();
    void mutedChanged();
    void titleChanged();
    void errorChanged(const QString &error);
    // Neuer Track läuft (ICY-Titelwechsel)
    void currentTrackChanged(const Track &track);
    // Wiedergabe/Station beendet – der laufende Track endet hier
    // (Historie nutzt das zum Finalisieren des Eintrags)
    void currentTrackEnded();

private:
    static gboolean busCallback(GstBus *bus, GstMessage *message, gpointer userData);
    static void sinkVolumeNotify(GObject *object, GParamSpec *pspec, gpointer userData);

    [[nodiscard]] GstElement *elementByName(const char *name) const;
    [[nodiscard]] bool sinkHasProperty(const char *name) const;

    void applyPipelineState(GstState state);
    void setLoading(bool loading);
    void setPlaying(bool playing);
    void setError(const QString &error);
    void startTrack(const QString &title);
    void endTrack();

    void startPipeline();
    void pausePipelineForBuffering();
    void resumePipelineFromBuffering();
    void clearBufferProbe();

    void saveLastStation() const;
    void saveVolume() const;
    void restoreState();

    GstElement *m_pipeline = nullptr;
    gulong m_busWatchId = 0;
    gulong m_sinkVolumeSignal = 0;

    Station m_station;
    bool m_hasStation = false;
    Track m_currentTrack;

    bool m_playing = false;
    bool m_paused = false; // Nutzer-Pause (togglePlayPause), nicht Buffering
    bool m_loading = false;
    bool m_muted = false;
    float m_volume = 1.0F;

    QString m_title;
    QString m_error;

    bool m_isLiveKnown = false;
    bool m_isLive = false;
    bool m_buffering = false;
    GstPad *m_probePad = nullptr;
    gulong m_probeId = 0;

    QTimer m_volumeSaveTimer;
};
