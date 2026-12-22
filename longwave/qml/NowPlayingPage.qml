// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// „Jetzt läuft“-Seite:
//  - Aktueller Track: Titel/„Interpret“ aus den Stream-Metadaten (ICY/
//    Shoutcast via GStreamer-tag-Signal, Dedup wie im Mini-Player)
//  - Sender-Info: Favicon + Sendername aus den radio-browser-Senderdaten
//  - Session-Historie: die letzten drei beendeten Tracks dieser Sitzung
//    (history.sessionTracks, neueste zuerst – aktueller Track läuft oben)
//  - Steuerung: Play/Pause/Stop als explizite Intents (kein Toggle),
//    gleiche GStreamer-Wege wie der Mini-Player

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: i18n("Now Playing")

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        // Desktop: angenehm schmale Spalte, mobil: volle Breite
        width: Math.min(page.width - Kirigami.Units.gridUnit * 2,
                        Kirigami.Units.gridUnit * 34)
        x: (page.width - width) / 2

        // ---- Sender-Info: Logo + Name + Wiedergabezustand ----
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            Item {
                Layout.preferredWidth: Kirigami.Units.iconSizes.huge
                Layout.preferredHeight: Kirigami.Units.iconSizes.huge
                Layout.alignment: Qt.AlignTop

                // Sender-Logo (remote via QML-Image), gerundet wie Kirigami-
                // Avatare; Fallback: generisches Radio-Icon, wenn kein Logo
                // vorhanden ist oder der Download scheitert.
                Rectangle {
                    id: faviconFrame

                    anchors.fill: parent
                    radius: Kirigami.Units.largeSpacing
                    color: Kirigami.Theme.alternateBackgroundColor
                    // Selbstheilend: bei Senderwechsel lädt das Image neu,
                    // der Fehlerstatus geht zurück auf Loading/null -> der
                    // Rahmen erscheint wieder, sobald ein Logo da ist.
                    visible: player.hasStation && player.stationFavicon !== ""
                             && faviconImage.status !== Image.Error

                    Image {
                        id: faviconImage

                        anchors.centerIn: parent
                        anchors.margins: Kirigami.Units.smallSpacing
                        // Bewusst unabhängig von faviconFrame.visible gebunden
                        // (kein Bindungs-Loop); leere Quelle lädt nichts.
                        source: player.hasStation && player.stationFavicon !== ""
                                ? player.stationFavicon : ""
                        asynchronous: true
                        fillMode: Image.PreserveAspectFit

                        // In den Rahmen einpassen (Sender-Logos sind groß)
                        sourceSize.width: Kirigami.Units.iconSizes.huge
                        sourceSize.height: Kirigami.Units.iconSizes.huge
                    }
                }

                Kirigami.Icon {
                    id: faviconFallback

                    anchors.fill: parent
                    visible: !faviconFrame.visible
                    source: "radio"
                    isMask: true
                    color: Kirigami.Theme.textColor
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                QQC2.Label {
                    objectName: "nowPlayingStationName"

                    Layout.fillWidth: true
                    text: player.hasStation ? player.stationName : i18n("No station selected")
                    elide: Text.ElideRight
                    // Nur Sub-Property setzen: eine komplette font:-Bindung
                    // plus font.pointSize wäre eine doppelte Zuweisung (QML-Fehler)
                    font.pointSize: Math.round(Kirigami.Theme.defaultFont.pointSize * 1.4)
                }

                QQC2.Label {
                    Layout.fillWidth: true
                    visible: player.hasStation
                    text: {
                        if (player.loading) {
                            return i18n("Buffering…");
                        }
                        if (player.playing) {
                            return i18n("Playing");
                        }
                        if (player.paused) {
                            return i18n("Paused");
                        }
                        return i18n("Stopped");
                    }
                    opacity: 0.7
                    font: Kirigami.Theme.smallFont
                }
            }
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        // ---- Aktueller Track ----
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC2.Label {
                Layout.fillWidth: true
                text: i18n("Current track")
                font.pointSize: Kirigami.Theme.smallFont.pointSize
                font.bold: true
                opacity: 0.6
            }

            QQC2.Label {
                objectName: "nowPlayingTrackTitle"

                Layout.fillWidth: true
                visible: player.hasTrack && player.title !== ""
                wrapMode: Text.Wrap
                text: player.title
                font.pointSize: Math.round(Kirigami.Theme.defaultFont.pointSize * 1.6)
            }

            QQC2.Label {
                Layout.fillWidth: true
                visible: player.artist !== ""
                wrapMode: Text.Wrap
                text: player.artist
                opacity: 0.7
                font.pointSize: Math.round(Kirigami.Theme.defaultFont.pointSize * 1.1)
            }

            // Keine Metadaten: Platzhaltertext statt Fehler (Anforderung)
            Kirigami.PlaceholderMessage {
                id: trackPlaceholder
                objectName: "nowPlayingTrackPlaceholder"

                Layout.fillWidth: true
                Layout.topMargin: Kirigami.Units.smallSpacing

                visible: !player.hasTrack || player.title === ""

                text: player.hasStation
                      ? i18n("No track information available")
                      : i18n("Nothing is playing")
                explanation: player.hasStation
                             ? i18n("This station does not provide track metadata.")
                             : i18n("Select a station from the search to start listening.")
            }
        }

        // ---- Steuerung: Play / Pause / Stop ----
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            QQC2.Button {
                objectName: "nowPlayingPlayButton"

                Layout.fillWidth: true
                icon.name: "media-playback-start"
                text: i18n("Play")
                // Geparkt oder pausiert -> Play nimmt die Wiedergabe wieder auf
                enabled: player.hasStation && !player.playing
                onClicked: player.play()
            }

            QQC2.Button {
                objectName: "nowPlayingPauseButton"

                Layout.fillWidth: true
                icon.name: "media-playback-pause"
                text: i18n("Pause")
                enabled: player.playing
                onClicked: player.pause()
            }

            QQC2.Button {
                objectName: "nowPlayingStopButton"

                Layout.fillWidth: true
                icon.name: "media-playback-stop"
                text: i18n("Stop")
                enabled: player.hasStation && (player.playing || player.paused)
                onClicked: player.stop()
            }
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        // ---- Session-Historie: letzte drei Tracks dieser Sitzung ----
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC2.Label {
                Layout.fillWidth: true
                text: i18n("Recently in this session")
                font.pointSize: Kirigami.Theme.smallFont.pointSize
                font.bold: true
                opacity: 0.6
            }

            Repeater {
                id: sessionRepeater
                objectName: "sessionTracksRepeater"

                model: history.sessionTracks

                delegate: RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    required property var modelData

                    Kirigami.Icon {
                        Layout.alignment: Qt.AlignTop
                        implicitWidth: Kirigami.Units.iconSizes.smallMedium
                        implicitHeight: Kirigami.Units.iconSizes.smallMedium
                        source: "view-media-track"
                        isMask: true
                        color: Kirigami.Theme.textColor
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        QQC2.Label {
                            objectName: "sessionTrackTitle"

                            Layout.fillWidth: true
                            text: modelData.title
                            elide: Text.ElideRight
                            font.weight: Font.Medium
                        }

                        QQC2.Label {
                            Layout.fillWidth: true
                            text: {
                                const parts = [modelData.stationName];
                                const date = new Date(modelData.startedAt);
                                parts.push(Qt.formatDateTime(date,
                                        Qt.locale().dateTimeFormat(Qt.locale().ShortFormat)));
                                if (modelData.durationSec > 0) {
                                    const minutes = Math.floor(modelData.durationSec / 60);
                                    const seconds = modelData.durationSec % 60;
                                    parts.push(minutes + ":" + (seconds < 10 ? "0" : "") + seconds);
                                }
                                return parts.join(" · ");
                            }
                            elide: Text.ElideRight
                            opacity: 0.7
                            font: Kirigami.Theme.smallFont
                        }
                    }
                }
            }

            QQC2.Label {
                Layout.fillWidth: true
                visible: history.sessionTracks.length === 0
                text: i18n("Tracks you listened to in this session will appear here.")
                wrapMode: Text.Wrap
                opacity: 0.6
                font: Kirigami.Theme.smallFont
            }
        }

        Item {
            Layout.fillHeight: true
            Layout.fillWidth: true
            Layout.minimumHeight: Kirigami.Units.gridUnit * 2
        }
    }
}
