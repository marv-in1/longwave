// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "gstplayer.h"

#include <KLocalizedString>
#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDateTime>
#include <QJsonDocument>
#include <QUuid>
#include <QJsonDocument>

#include <gst/audio/streamvolume.h>

#include <cmath>
#include <cstdio>

namespace
{
// Wie im Original (Linux): nativer Pulse/PipeWire-Sink; übersteuerbar für
// headless Tests (z. B. LONGWAVE_AUDIO_SINK=fakesink im lwprobe-Smoketest).
const char *audioSinkName()
{
    const QByteArray overrideName = qgetenv("LONGWAVE_AUDIO_SINK");
    return overrideName.isEmpty() ? "pulsesink" : overrideName.constData();
}

KConfigGroup playbackConfigGroup()
{
    KSharedConfigPtr config = KSharedConfig::openConfig(QStringLiteral("longwaverc"));
    return config->group(QStringLiteral("Playback"));
}
}

GstPlayer::GstPlayer(QObject *parent)
    : QObject(parent)
{
    gst_init(nullptr, nullptr);
    qRegisterMetaType<Track>();

    // Pipeline wie im Original, inkl. tee (Anzapfpunkt für Aufnahme, M5)
    const QString launch = QStringLiteral(
                               "uridecodebin name=uridecodebin use-buffering=true buffer-duration=6000000000 "
                               "! audioconvert name=audioconvert "
                               "! audioresample name=audioresample "
                               "! tee name=tee "
                               "! queue name=queue "
                               "! %1 name=audiosink")
                               .arg(QString::fromLatin1(audioSinkName()));

    GError *error = nullptr;
    m_pipeline = gst_parse_launch(launch.toUtf8().constData(), &error);
    if (!m_pipeline || error) {
        setError(QString::fromUtf8(error ? error->message : "Unable to create GStreamer pipeline"));
        g_clear_error(&error);
        return;
    }

    // Recorderbin-EOS-Weiterleitung (M5) braucht message-forward
    g_object_set(m_pipeline, "message-forward", TRUE, nullptr);

    GstBus *bus = gst_element_get_bus(m_pipeline);
    m_busWatchId = gst_bus_add_watch(bus, &GstPlayer::busCallback, this);
    gst_object_unref(bus);

    // Volumen-Änderungen vom Sink (z. B. System-Mixer) zurück in die UI spiegeln
    GstElement *audioSink = elementByName("audiosink");
    if (audioSink && sinkHasProperty("volume")) {
        m_sinkVolumeSignal = g_signal_connect(audioSink, "notify::volume", G_CALLBACK(&GstPlayer::sinkVolumeNotify), this);
    }

    m_volumeSaveTimer.setSingleShot(true);
    m_volumeSaveTimer.setInterval(500);
    connect(&m_volumeSaveTimer, &QTimer::timeout, this, &GstPlayer::saveVolume);

    restoreState();
}

GstPlayer::~GstPlayer()
{
    saveVolume();
    if (m_busWatchId != 0) {
        g_source_remove(m_busWatchId);
    }
    if (m_sinkVolumeSignal != 0) {
        g_signal_handler_disconnect(elementByName("audiosink"), m_sinkVolumeSignal);
    }
    clearBufferProbe();
    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
        gst_object_unref(m_pipeline);
    }
}

bool GstPlayer::playing() const
{
    return m_playing;
}

bool GstPlayer::loading() const
{
    return m_loading;
}

bool GstPlayer::hasStation() const
{
    return m_hasStation;
}

bool GstPlayer::isMuted() const
{
    return m_muted;
}

float GstPlayer::volume() const
{
    return m_volume;
}

QString GstPlayer::title() const
{
    return m_title;
}

QString GstPlayer::artist() const
{
    // Portiert aus Shortwave utils.rs::title_and_artist: läuft ein Track,
    // ist der „Artist" der Sendername; sonst gibt es keinen Artist.
    return trackDisplayArtist(m_currentTrack, m_station.name);
}

QString GstPlayer::stationName() const
{
    return m_station.name;
}

QString GstPlayer::stationUuid() const
{
    return m_station.uuid;
}

QString GstPlayer::stationFavicon() const
{
    return m_station.favicon;
}

QString GstPlayer::streamUrl() const
{
    return m_station.streamUrl();
}

bool GstPlayer::isPaused() const
{
    return m_paused;
}

QString GstPlayer::error() const
{
    return m_error;
}

Track GstPlayer::currentTrack() const
{
    return m_currentTrack;
}

bool GstPlayer::hasTrack() const
{
    return m_currentTrack.isValid();
}

void GstPlayer::startTrack(const QString &title)
{
    m_currentTrack = Track();
    m_currentTrack.uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_currentTrack.title = title;
    m_currentTrack.stationName = m_station.name;
    m_currentTrack.stationUuid = m_station.uuid;
    m_currentTrack.startedAt = QDateTime::currentMSecsSinceEpoch();
    Q_EMIT currentTrackChanged(m_currentTrack);
}

void GstPlayer::endTrack()
{
    m_currentTrack = Track();
    m_title.clear();
    Q_EMIT titleChanged();
    Q_EMIT currentTrackChanged(m_currentTrack);
    Q_EMIT currentTrackEnded();
}

GstElement *GstPlayer::elementByName(const char *name) const
{
    if (!m_pipeline) {
        return nullptr;
    }
    GstElement *element = gst_bin_get_by_name(GST_BIN(m_pipeline), name);
    return element; // Referenz muss vom Aufrufer freigegeben werden
}

bool GstPlayer::sinkHasProperty(const char *name) const
{
    GstElement *audioSink = elementByName("audiosink");
    if (!audioSink) {
        return false;
    }
    const bool has = g_object_class_find_property(G_OBJECT_GET_CLASS(audioSink), name) != nullptr;
    gst_object_unref(audioSink);
    return has;
}

void GstPlayer::playStation(const Station &station)
{
    setStation(station);
    if (m_hasStation) {
        m_paused = false;
        // Intent sofort setzen (UI/MPRIS reagieren synchron), der Bus
        // bestätigt mit PLAYING -> loading=false. Absichtlich NICHT über
        // Pipeline-Meldungen: die kommen verspätet und würden Zustände
        // alter Übergänge zurückspielen (D-027). Intent VOR startPipeline,
        // damit der Fehlerpfad dort playing=false durchsetzen kann.
        setPlaying(true);
        setLoading(true);
    }
    startPipeline();
}

void GstPlayer::setStation(const Station &station)
{
    m_station = station;
    m_hasStation = !station.streamUrl().isEmpty();
    m_paused = false; // Stationswechsel hebt eine Nutzer-Pause auf
    setError({});

    if (!m_hasStation) {
        setError(i18n("Station cannot be streamed: no valid URL"));
        Q_EMIT stationChanged();
        return;
    }

    saveLastStation();

    // Alten Stream stoppen (wie set_source_uri im Original) – der
    // bisherige Track endet damit
    gst_element_set_state(m_pipeline, GST_STATE_NULL);
    endTrack();
    m_buffering = false;
    m_isLiveKnown = false;
    m_isLive = false;
    clearBufferProbe();

    GstElement *uridecodebin = elementByName("uridecodebin");
    if (uridecodebin) {
        const QByteArray uri = station.streamUrl().toUtf8();
        g_object_set(uridecodebin, "uri", uri.constData(), nullptr);
        gst_object_unref(uridecodebin);
    }

    // Sink soll wieder dem Standard-Ausgabegerät folgen (Shortwave #547):
    // gemerktes „device" bei neuem Stream zurücksetzen.
    GstElement *audioSink = elementByName("audiosink");
    if (audioSink && sinkHasProperty("device")) {
        GParamSpec *spec = g_object_class_find_property(G_OBJECT_GET_CLASS(audioSink), "device");
        const bool writable = spec != nullptr && (spec->flags & G_PARAM_WRITABLE) != 0;
        if (writable && spec->value_type == G_TYPE_STRING) {
            gchar *device = nullptr;
            g_object_get(audioSink, "device", &device, nullptr);
            if (device) {
                g_free(device);
                g_object_set(audioSink, "device", static_cast<const char *>(nullptr), nullptr);
            }
        }
    }
    if (audioSink) {
        gst_object_unref(audioSink);
    }

    Q_EMIT stationChanged();
    Q_EMIT titleChanged();
}

void GstPlayer::startPipeline()
{
    if (!m_hasStation) {
        return;
    }

    m_buffering = false;
    clearBufferProbe();

    const GstStateChangeReturn ret = gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
    if (ret == GST_STATE_CHANGE_FAILURE) {
        setError(i18n("Failed to set pipeline to playing"));
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
        setPlaying(false);
        return;
    }

    // Live-Erkennung wie im Original: NoPreroll => Live-Stream
    if (!m_isLiveKnown && ret >= GST_STATE_CHANGE_NO_PREROLL) {
        m_isLiveKnown = true;
        m_isLive = (ret == GST_STATE_CHANGE_NO_PREROLL);
    }
}

void GstPlayer::togglePlayPause()
{
    if (!m_hasStation) {
        return;
    }
    if (m_playing) {
        // Nutzer-Pause: Intent sofort, Pipeline auf PAUSED
        m_paused = true;
        gst_element_set_state(m_pipeline, GST_STATE_PAUSED);
        setPlaying(false);
        setLoading(false);
    } else {
        // Weiterhören: Intent sofort (UI/MPRIS), Pipeline zurück auf PLAYING
        m_paused = false;
        setPlaying(true);
        startPipeline();
    }
}

void GstPlayer::play()
{
    // Intent-getrieben (D-027): nur wenn geparkt/pausiert und ein Sender da ist
    if (!m_playing && m_hasStation) {
        togglePlayPause();
    }
}

void GstPlayer::pause()
{
    if (m_playing) {
        togglePlayPause();
    }
}

void GstPlayer::stop()
{
    const bool wasPaused = m_paused;
    gst_element_set_state(m_pipeline, GST_STATE_NULL);
    m_paused = false; // Stopp ist keine Pause (MPRIS: "Stopped")
    endTrack();
    setPlaying(false);
    setLoading(false);
    // Aus PAUSED heraus ändert stop() m_paused, ohne dass setPlaying ein
    // stateChanged auslöst (playing ist dort bereits false). Ohne das
    // explizite Signal bleiben QML-Bindings (paused) und MPRIS-
    // PlaybackStatus fälschlich auf "Paused" stehen (NP-Test gefunden).
    if (wasPaused) {
        Q_EMIT stateChanged();
    }
}

void GstPlayer::increaseVolume()
{
    setVolume(std::clamp(m_volume + 0.05F, 0.0F, 1.0F));
}

void GstPlayer::decreaseVolume()
{
    setVolume(std::clamp(m_volume - 0.05F, 0.0F, 1.0F));
}

void GstPlayer::setVolume(float volume)
{
    volume = std::clamp(volume, 0.0F, 1.0F);
    if (std::abs(volume - m_volume) < 0.0005F) {
        return;
    }
    m_volume = volume;

    GstElement *audioSink = elementByName("audiosink");
    if (audioSink && sinkHasProperty("volume")) {
        if (m_volume != 0.0F && sinkHasProperty("mute")) {
            g_object_set(audioSink, "mute", FALSE, nullptr);
        }
        // UI (kubisch) -> Sink (linear), wie im Original
        const gdouble sinkVolume = gst_stream_volume_convert_volume(GST_STREAM_VOLUME_FORMAT_CUBIC,
                                                                     GST_STREAM_VOLUME_FORMAT_LINEAR,
                                                                     static_cast<gdouble>(m_volume));
        g_object_set(audioSink, "volume", sinkVolume, nullptr);
    }
    if (audioSink) {
        gst_object_unref(audioSink);
    }

    if (m_muted && m_volume > 0.0F) {
        m_muted = false;
        Q_EMIT mutedChanged();
    }

    Q_EMIT volumeChanged();
    m_volumeSaveTimer.start();
}

void GstPlayer::setMuted(bool muted)
{
    if (m_muted == muted) {
        return;
    }
    m_muted = muted;

    GstElement *audioSink = elementByName("audiosink");
    if (audioSink) {
        if (sinkHasProperty("mute")) {
            g_object_set(audioSink, "mute", muted ? TRUE : FALSE, nullptr);
        } else if (sinkHasProperty("volume")) {
            const gdouble sinkVolume = muted ? 0.0 : 1.0;
            g_object_set(audioSink, "volume", sinkVolume, nullptr);
        }
        gst_object_unref(audioSink);
    }

    Q_EMIT mutedChanged();
}

void GstPlayer::applyPipelineState(GstState state)
{
    // playing/loading werden absichtlich NICHT aus Pipeline-Zuständen
    // abgeleitet: Nutzer-Intention (playStation/togglePlayPause/stop,
    // Error/EOS) und BUFFERING-Meldungen setzen sie synchron. Pipeline-
    // Zustandsmeldungen können verspätet ankommen und würden sonst
    // abgelaufene Übergänge zurückspielen (Race aus dem lwprobe-MPRIS-
    // Test, D-027). PLAYING bestätigt hier nur das Ende des Aufbaus.
    if (state == GST_STATE_PLAYING && !m_paused) {
        setLoading(false);
    }
}

void GstPlayer::setPlaying(bool playing)
{
    if (m_playing == playing) {
        return;
    }
    m_playing = playing;
    Q_EMIT stateChanged();
}

void GstPlayer::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    Q_EMIT stateChanged();
}

void GstPlayer::setError(const QString &error)
{
    if (m_error == error) {
        return;
    }
    m_error = error;
    Q_EMIT errorChanged(m_error);
}

void GstPlayer::pausePipelineForBuffering()
{
    // Für Nicht-Live-Streams: Datenfluss am tee blockieren, dann pausieren
    // (verhindert Puffer-Overflow, gleiche Technik wie im Original).
    if (m_probeId != 0) {
        return;
    }
    GstElement *tee = elementByName("tee");
    if (tee) {
        GstPad *sinkPad = gst_element_get_static_pad(tee, "sink");
        if (sinkPad) {
            m_probePad = sinkPad;
            m_probeId = gst_pad_add_probe(
                sinkPad,
                static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST),
                [](GstPad *, GstPadProbeInfo *, gpointer) -> GstPadProbeReturn {
                    return GST_PAD_PROBE_OK;
                },
                nullptr, nullptr);
        }
        gst_object_unref(tee);
    }
    gst_element_set_state(m_pipeline, GST_STATE_PAUSED);
}

void GstPlayer::resumePipelineFromBuffering()
{
    clearBufferProbe();
    // Nutzer-Pause hat Vorrang: Buffering ist vorbei, aber die Pipeline
    // bleibt PAUSED, bis der Nutzer weiterhört (togglePlayPause).
    if (m_paused) {
        return;
    }
    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
}

void GstPlayer::clearBufferProbe()
{
    if (m_probePad && m_probeId != 0) {
        gst_pad_remove_probe(m_probePad, m_probeId);
    }
    if (m_probePad) {
        gst_object_unref(m_probePad);
        m_probePad = nullptr;
    }
    m_probeId = 0;
}

gboolean GstPlayer::busCallback(GstBus *, GstMessage *message, gpointer userData)
{
    auto *self = static_cast<GstPlayer *>(userData);

    switch (GST_MESSAGE_TYPE(message)) {
    case GST_MESSAGE_STATE_CHANGED: {
        if (GST_MESSAGE_SRC(message) == GST_OBJECT(self->m_pipeline)) {
            GstState oldState = GST_STATE_NULL;
            GstState newState = GST_STATE_NULL;
            GstState pending = GST_STATE_VOID_PENDING;
            gst_message_parse_state_changed(message, &oldState, &newState, &pending);
            self->applyPipelineState(newState);
        }
        break;
    }
    case GST_MESSAGE_BUFFERING: {
        int percent = 0;
        gst_message_parse_buffering(message, &percent);

        if (percent < 100) {
            if (!self->m_buffering) {
                self->m_buffering = true;
                self->setLoading(true);
            }
            // Nur Nicht-Live-Streams pausieren (Live-Streams zeigen nur den Ladezustand)
            if (self->m_isLiveKnown && !self->m_isLive) {
                self->pausePipelineForBuffering();
            }
        } else if (self->m_buffering) {
            self->m_buffering = false;
            self->setLoading(false);
            if (self->m_isLiveKnown && !self->m_isLive) {
                self->resumePipelineFromBuffering();
            }
        }
        break;
    }
    case GST_MESSAGE_TAG: {
        GstTagList *tags = nullptr;
        gst_message_parse_tag(message, &tags);
        if (tags) {
            gchar *title = nullptr;
            if (gst_tag_list_get_string(tags, GST_TAG_TITLE, &title) && title) {
                const QString newTitle = QString::fromUtf8(title);
                g_free(title);
                if (newTitle != self->m_title) {
                    self->m_title = newTitle;
                    Q_EMIT self->titleChanged();
                    // Leere Streamtitel erzeugen keinen Track – die Anzeige
                    // fällt auf den Sendernamen zurück (D-025).
                    if (newTitle.trimmed().isEmpty()) {
                        self->endTrack();
                    } else {
                        self->startTrack(newTitle);
                    }
                }
            }
        }
        break;
    }
    case GST_MESSAGE_ERROR: {
        GError *gerror = nullptr;
        gchar *debug = nullptr;
        gst_message_parse_error(message, &gerror, &debug);
        const QString text = QString::fromUtf8(gerror ? gerror->message : "");
        const QString errorText = text.isEmpty() ? i18n("Unknown GStreamer error") : text;
        std::fprintf(stderr, "[longwave][gst] %s (%s)\n", qPrintable(errorText), debug ? debug : "");
        g_clear_error(&gerror);
        g_free(debug);

        self->setError(errorText);
        gst_element_set_state(self->m_pipeline, GST_STATE_NULL);
        self->endTrack();
        self->m_paused = false;
        self->setPlaying(false);
        self->setLoading(false);
        break;
    }
    case GST_MESSAGE_EOS: {
        self->endTrack();
        self->m_paused = false;
        self->setPlaying(false);
        self->setLoading(false);
        break;
    }
    default:
        break;
    }

    return TRUE;
}

void GstPlayer::sinkVolumeNotify(GObject *, GParamSpec *, gpointer userData)
{
    auto *self = static_cast<GstPlayer *>(userData);
    // notify::volume kann aus anderen Threads kommen -> in den Qt-Thread hüpfen
    QMetaObject::invokeMethod(
        self,
        [self]() {
            GstElement *audioSink = self->elementByName("audiosink");
            if (!audioSink) {
                return;
            }
            gdouble sinkVolume = 1.0;
            g_object_get(audioSink, "volume", &sinkVolume, nullptr);
            gst_object_unref(audioSink);

            // Sink (linear) -> UI (kubisch)
            const float newVolume = static_cast<float>(gst_stream_volume_convert_volume(GST_STREAM_VOLUME_FORMAT_LINEAR,
                                                                                         GST_STREAM_VOLUME_FORMAT_CUBIC,
                                                                                         sinkVolume));
            if (std::abs(newVolume - self->m_volume) > 0.0005F) {
                self->m_volume = newVolume;
                Q_EMIT self->volumeChanged();
            }
        },
        Qt::QueuedConnection);
}

void GstPlayer::saveLastStation() const
{
    if (!m_hasStation) {
        return;
    }
    KConfigGroup group = playbackConfigGroup();
    group.writeEntry(QStringLiteral("playback-last-station"), m_station.rawJson.isEmpty()
            ? QString::fromUtf8(QJsonDocument(m_station.toJson()).toJson(QJsonDocument::Compact))
            : m_station.rawJson);
    group.sync();
}

void GstPlayer::saveVolume() const
{
    KConfigGroup group = playbackConfigGroup();
    group.writeEntry(QStringLiteral("playback-volume"), static_cast<double>(m_volume));
    group.sync();
}

void GstPlayer::restoreState()
{
    const KConfigGroup group = playbackConfigGroup();

    // Volumen wiederherstellen (Key wie im Original-gschema: playback-volume)
    const double storedVolume = group.readEntry(QStringLiteral("playback-volume"), 1.0);
    m_volume = static_cast<float>(storedVolume);
    GstElement *audioSink = elementByName("audiosink");
    if (audioSink && sinkHasProperty("volume")) {
        const gdouble sinkVolume = gst_stream_volume_convert_volume(GST_STREAM_VOLUME_FORMAT_CUBIC,
                                                                     GST_STREAM_VOLUME_FORMAT_LINEAR,
                                                                     static_cast<gdouble>(m_volume));
        g_object_set(audioSink, "volume", sinkVolume, nullptr);
    }
    if (audioSink) {
        gst_object_unref(audioSink);
    }

    // Letzten Sender wiederherstellen – OHNE Autoplay (Entscheidung D-011)
    const QString json = group.readEntry(QStringLiteral("playback-last-station"), QString());
    if (json.isEmpty()) {
        return;
    }
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8());
    if (document.isObject()) {
        Station station = Station::fromJson(document.object());
        station.rawJson = json;
        if (!station.name.isEmpty() && !station.streamUrl().isEmpty()) {
            m_station = station;
            m_hasStation = true;
            Q_EMIT stationChanged();
        }
    }
}
