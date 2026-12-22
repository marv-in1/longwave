// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Implementierung siehe Header-Kommentar (Spec-Quelle: MPRIS2-Spezifikation
// https://specifications.freedesktop.org/mpris-spec/latest/ + Shortwave-Original).

#include "mpris.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDebug>
#include <QUuid>

#include "../player/gstplayer.h"
#include "../player/track.h"

namespace {

constexpr auto kServiceBase = "org.mpris.MediaPlayer2";
constexpr auto kAppId = "org.kde.longwave";
constexpr auto kObjectPath = "/org/mpris/MediaPlayer2";

// D-Bus-Objektpfade dürfen nur [A-Za-z0-9_] in den Segmenten enthalten.
QString pathSegment(const QString &raw)
{
    QString cleaned;
    cleaned.reserve(raw.size());
    for (const QChar c : raw) {
        if (c.isLetterOrNumber() || c == QLatin1Char('_')) {
            cleaned.append(c);
        } else {
            cleaned.append(QLatin1Char('_'));
        }
    }
    if (cleaned.isEmpty()) {
        cleaned = QStringLiteral("none");
    }
    return cleaned;
}

} // namespace

MprisRootAdaptor::MprisRootAdaptor(QObject *parent)
    : QDBusAbstractAdaptor(parent)
{
}

void MprisRootAdaptor::Raise()
{
    static_cast<MprisController *>(parent())->raise();
}

void MprisRootAdaptor::Quit()
{
    static_cast<MprisController *>(parent())->quit();
}

MprisPlayerAdaptor::MprisPlayerAdaptor(QObject *parent)
    : QDBusAbstractAdaptor(parent)
{
}

QString MprisPlayerAdaptor::playbackStatus() const
{
    return static_cast<MprisController *>(parent())->playbackStatus();
}

QVariantMap MprisPlayerAdaptor::metadata() const
{
    return static_cast<MprisController *>(parent())->metadata();
}

double MprisPlayerAdaptor::volume() const
{
    return static_cast<MprisController *>(parent())->volume();
}

void MprisPlayerAdaptor::setVolume(double volume)
{
    static_cast<MprisController *>(parent())->setVolume(volume);
}

void MprisPlayerAdaptor::Next()
{
    // Radio: keine Playlist, bewusst kein Op (CanGoNext=false)
}

void MprisPlayerAdaptor::Previous()
{
    // Radio: keine Playlist, bewusst kein Op (CanGoPrevious=false)
}

void MprisPlayerAdaptor::Pause()
{
    static_cast<MprisController *>(parent())->pause();
}

void MprisPlayerAdaptor::PlayPause()
{
    static_cast<MprisController *>(parent())->togglePlayPause();
}

void MprisPlayerAdaptor::Stop()
{
    static_cast<MprisController *>(parent())->stop();
}

void MprisPlayerAdaptor::Play()
{
    static_cast<MprisController *>(parent())->play();
}

void MprisPlayerAdaptor::Seek(qlonglong offset)
{
    Q_UNUSED(offset)
    // Live-Stream: kein Spulen (CanSeek=false)
}

void MprisPlayerAdaptor::SetPosition(const QDBusObjectPath &trackId, qlonglong position)
{
    Q_UNUSED(trackId)
    Q_UNUSED(position)
    // Live-Stream: kein Spulen (CanSeek=false)
}

void MprisPlayerAdaptor::OpenUri(const QString &uri)
{
    Q_UNUSED(uri)
    // Radio-Player, keine einzelne Datei-URI (SupportedUriSchemes leer)
}

MprisController::MprisController(GstPlayer *player, QObject *parent)
    : QObject(parent)
    , m_player(player)
{
    Q_ASSERT(m_player);

    // State-Änderungen -> PlaybackStatus + Metadata im Widget aktualisieren
    connect(m_player, &GstPlayer::stateChanged, this, [this]() {
        QVariantMap changed;
        changed.insert(QStringLiteral("PlaybackStatus"), playbackStatus());
        emitPropertiesChanged(changed);
    });
    connect(m_player, &GstPlayer::stationChanged, this, [this]() {
        QVariantMap changed;
        changed.insert(QStringLiteral("Metadata"), metadata());
        changed.insert(QStringLiteral("PlaybackStatus"), playbackStatus());
        emitPropertiesChanged(changed);
    });
    connect(m_player, &GstPlayer::currentTrackChanged, this, [this](const Track &track) {
        Q_UNUSED(track)
        QVariantMap changed;
        changed.insert(QStringLiteral("Metadata"), metadata());
        emitPropertiesChanged(changed);
    });
    connect(m_player, &GstPlayer::volumeChanged, this, [this]() {
        QVariantMap changed;
        changed.insert(QStringLiteral("Volume"), volume());
        emitPropertiesChanged(changed);
    });

    // Ohne Session-Bus (z. B. headless ohne DBUS_SESSION_BUS_ADDRESS) still
    // weiterlaufen – MPRIS ist ein Zusatzfeature, kein Hartranf.
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qWarning() << "[longwave][mpris] Kein Session-Bus, MPRIS deaktiviert";
        return;
    }

    new MprisRootAdaptor(this);
    new MprisPlayerAdaptor(this);

    const QString serviceName = QString::fromLatin1(kServiceBase) + QLatin1Char('.') + QString::fromLatin1(kAppId);
    if (!bus.registerService(serviceName)) {
        qWarning() << "[longwave][mpris] Service bereits vergeben:" << serviceName;
        return;
    }
    if (!bus.registerObject(QString::fromLatin1(kObjectPath), this)) {
        qWarning() << "[longwave][mpris] Objektpfad nicht registrierbar:" << kObjectPath;
        return;
    }
    m_registered = true;
}

MprisController::~MprisController()
{
    if (m_registered) {
        QDBusConnection::sessionBus().unregisterService(
            QString::fromLatin1(kServiceBase) + QLatin1Char('.') + QString::fromLatin1(kAppId));
    }
}

void MprisController::setRaiseHandler(std::function<void()> handler)
{
    m_raiseHandler = std::move(handler);
}

bool MprisController::isRegistered() const
{
    return m_registered;
}

void MprisController::raise()
{
    if (m_raiseHandler) {
        m_raiseHandler();
    }
}

void MprisController::quit()
{
    QCoreApplication::quit();
}

void MprisController::togglePlayPause()
{
    m_player->togglePlayPause();
}

void MprisController::play()
{
    // Wieder abspielen, wenn eine Station geparkt ist (Restore/Stopp durch
    // Pause). Ohne Station bewusst kein Op – der Start einer Station ist
    // UI-Aktion, wie im Original (Play startet keine Suche).
    if (m_player->hasStation() && !m_player->playing()) {
        m_player->togglePlayPause();
    }
}

void MprisController::pause()
{
    if (m_player->playing()) {
        m_player->togglePlayPause();
    }
}

void MprisController::stop()
{
    m_player->stop();
}

void MprisController::setVolume(double volume)
{
    // MPRIS-Volume 0.0..1.0 entspricht unserer UI-Volumenanzeige
    // (kubisch zum Sink, siehe ANALYSE.md / D-006).
    m_player->setVolume(static_cast<float>(volume));
}

QString MprisController::playbackStatus() const
{
    if (m_player->playing()) {
        return QStringLiteral("Playing");
    }
    // Station bleibt nach Stopp geparkt (Play startet sie wieder):
    // nur die echte Nutzer-Pause ist "Paused", sonst "Stopped".
    if (m_player->isPaused() && m_player->hasStation()) {
        return QStringLiteral("Paused");
    }
    return QStringLiteral("Stopped");
}

QVariantMap MprisController::metadata() const
{
    QVariantMap metadata;
    const Track track = m_player->currentTrack();

    // xesam-Titel/Artist wie im Original: Titel = Track-Titel (Fallback
    // Sendername), Artist = Sendername (D-024, kein String-Splitting)
    const QString title = trackDisplayTitle(track, m_player->stationName());
    if (!title.isEmpty()) {
        metadata.insert(QStringLiteral("xesam:title"), title);
    }
    const QString artist = trackDisplayArtist(track, m_player->stationName());
    if (!artist.isEmpty()) {
        metadata.insert(QStringLiteral("xesam:artist"), QStringList{artist});
    }

    const QString url = m_player->streamUrl();
    if (!url.isEmpty()) {
        metadata.insert(QStringLiteral("xesam:url"), url);
    }

    // Eindeutige trackid pro Track, damit Widgets auf Titelwechsel
    // reagieren (kein "length" bei Radio: unbekannt; artUrl folgt in M6).
    const QString segment = track.isValid() ? pathSegment(track.uuid)
                                            : QStringLiteral("station_") + pathSegment(m_player->stationUuid());
    metadata.insert(QStringLiteral("mpris:trackid"),
                    QVariant::fromValue(QDBusObjectPath(
                        QString::fromLatin1(kObjectPath) + QLatin1String("/Track/") + segment)));

    return metadata;
}

double MprisController::volume() const
{
    return m_player->volume();
}

void MprisController::emitPropertiesChanged(const QVariantMap &changed)
{
    if (!m_registered || changed.isEmpty()) {
        return;
    }
    QDBusMessage signal = QDBusMessage::createSignal(
        QString::fromLatin1(kObjectPath),
        QStringLiteral("org.freedesktop.DBus.Properties"),
        QStringLiteral("PropertiesChanged"));
    signal << QStringLiteral("org.mpris.MediaPlayer2.Player") << changed << QStringList();
    QDBusConnection::sessionBus().send(signal);
}
