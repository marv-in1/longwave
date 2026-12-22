// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// MPRIS2-DBus-Interface für Plasma-Mediensteuerung (Widget/Plasmusic).
// Portiert aus Shortwave src/audio/media_controls/mpris.rs (GPL-3.0):
//  - Service org.mpris.MediaPlayer2.<app-id>, Pfad /org/mpris/MediaPlayer2
//  - Metadata: Titel = Track-Titel (Fallback Sendername), Artist = Sendername
//    (D-024: KEIN String-Splitting), url = Stream-URL, artUrl bleibt bis M6 leer
//  - CanPlay/CanPause/CanQuit/CanRaise = true, alles andere false
// Abweichungen vom Original (dokumentiert in ENTSCHEIDUNGEN.md D-027):
//  - PlaybackStatus "Paused" statt nur Playing/Stopped (unsere Pipeline
//    pausiert wirklich; bessere Widget-Anzeige)
//  - Pause -> Pipeline pausieren (Original: kompletter Stopp)

#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>

class GstPlayer;

// org.mpris.MediaPlayer2 (Root-Interface)
class MprisRootAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ canQuit CONSTANT)
    Q_PROPERTY(bool CanRaise READ canRaise CONSTANT)
    Q_PROPERTY(bool HasTrackList READ hasTrackList CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes CONSTANT)

public:
    explicit MprisRootAdaptor(QObject *parent);

    [[nodiscard]] bool canQuit() const { return true; }
    [[nodiscard]] bool canRaise() const { return true; }
    [[nodiscard]] bool hasTrackList() const { return false; }
    [[nodiscard]] QString identity() const { return QStringLiteral("Longwave"); }
    [[nodiscard]] QString desktopEntry() const { return QStringLiteral("org.kde.longwave"); }
    [[nodiscard]] QStringList supportedUriSchemes() const { return {}; }
    [[nodiscard]] QStringList supportedMimeTypes() const { return {}; }

public Q_SLOTS:
    void Raise();
    void Quit();
};

// org.mpris.MediaPlayer2.Player
class MprisPlayerAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QString LoopStatus READ loopStatus)
    Q_PROPERTY(double Rate READ rate)
    Q_PROPERTY(bool Shuffle READ shuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(bool CanGoNext READ canGoNext CONSTANT)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious CONSTANT)
    Q_PROPERTY(bool CanPlay READ canPlay CONSTANT)
    Q_PROPERTY(bool CanPause READ canPause CONSTANT)
    Q_PROPERTY(bool CanSeek READ canSeek CONSTANT)
    Q_PROPERTY(bool CanControl READ canControl CONSTANT)

public:
    explicit MprisPlayerAdaptor(QObject *parent);

    // Werte liefert der Controller (Player-Wrapper unten)
    [[nodiscard]] QString playbackStatus() const;
    [[nodiscard]] QString loopStatus() const { return QStringLiteral("None"); }
    [[nodiscard]] double rate() const { return 1.0; }
    [[nodiscard]] bool shuffle() const { return false; }
    [[nodiscard]] QVariantMap metadata() const;
    [[nodiscard]] double volume() const;
    void setVolume(double volume);
    [[nodiscard]] qlonglong position() const { return 0; } // Live-Stream
    [[nodiscard]] bool canGoNext() const { return false; }
    [[nodiscard]] bool canGoPrevious() const { return false; }
    [[nodiscard]] bool canPlay() const { return true; }
    [[nodiscard]] bool canPause() const { return true; }
    [[nodiscard]] bool canSeek() const { return false; }
    [[nodiscard]] bool canControl() const { return true; }

public Q_SLOTS:
    void Next();
    void Previous();
    void Pause();
    void PlayPause();
    void Stop();
    void Play();
    void Seek(qlonglong offset);
    void SetPosition(const QDBusObjectPath &trackId, qlonglong position);
    void OpenUri(const QString &uri);
};

// Controller: registriert den Service, hält die Player-Verbindung und
// sendet PropertiesChanged. Adaptoren rufen hierher.
class MprisController : public QObject
{
    Q_OBJECT

public:
    explicit MprisController(GstPlayer *player, QObject *parent = nullptr);
    ~MprisController() override;

    // Aktion für Raise() setzen (Fenster zeigen/anheben). Als Callback,
    // damit dieses Modul nicht von Qt Quick abhängt – die App übergibt
    // eine Lambda mit dem QQuickWindow, lwprobe gar nichts.
    void setRaiseHandler(std::function<void()> handler);

    // true, wenn der MPRIS-Service auf dem Session-Bus registriert ist
    [[nodiscard]] bool isRegistered() const;

    // --- von den Adaptoren aufgerufene Aktionen ---
    void raise();
    void quit();
    void togglePlayPause();
    void play();
    void pause();
    void stop();
    void setVolume(double volume);

    // --- Eigenschaftswerte für den Player-Adaptor ---
    [[nodiscard]] QString playbackStatus() const;
    [[nodiscard]] QVariantMap metadata() const;
    [[nodiscard]] double volume() const;

private:
    void emitPropertiesChanged(const QVariantMap &changed);

    GstPlayer *m_player = nullptr;
    std::function<void()> m_raiseHandler;
    bool m_registered = false;
};
