// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Mini-Player unten (Footer der ApplicationWindow):
//  - Play/Pause: echte GStreamer-Pipeline auf PAUSED/PLAYING
//    (player.togglePlayPause, intent-getrieben nach D-027)
//  - Stop: Pipeline auf NULL, Station bleibt geparkt (Play startet neu)
//  - Titel: Track-Titel, sonst Sendername; zweite Zeile = Sendername
//    als „Artist" (wie Shortwave utils.rs::title_and_artist, D-024)
//  - Volumen (kubisch, 0..1) + Mute am Audiosink

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.ToolBar {
    id: bar

    objectName: "playerBar"

    // Sichtbar erst, sobald ein Sender gesetzt ist (wie die Shortwave-Toolbar)
    visible: player.hasStation
    height: visible ? implicitHeight : 0

    contentItem: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        QQC2.ToolButton {
            objectName: "playPauseButton"

            Layout.alignment: Qt.AlignVCenter
            icon.name: player.playing ? "media-playback-pause" : "media-playback-start"
            text: player.playing ? i18n("Pause") : i18n("Play")
            display: QQC2.AbstractButton.IconOnly
            enabled: player.hasStation

            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: text
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

            onClicked: player.togglePlayPause()
        }

        QQC2.ToolButton {
            objectName: "stopButton"

            Layout.alignment: Qt.AlignVCenter
            icon.name: "media-playback-stop"
            text: i18n("Stop")
            display: QQC2.AbstractButton.IconOnly
            enabled: player.hasStation

            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: text
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

            onClicked: player.stop()
        }

        ColumnLayout {
            spacing: 0

            // Titel: Track-Titel, sonst Sendername (wie Shortwave
            // utils.rs::title_and_artist)
            QQC2.Label {
                objectName: "stationTitleLabel"

                Layout.fillWidth: true
                text: player.hasTrack && player.title !== "" ? player.title : player.stationName
                elide: Text.ElideRight
                font.weight: Font.Medium
            }

            // „Artist" = Sendername, solange ein Track läuft
            QQC2.Label {
                objectName: "stationArtistLabel"

                Layout.fillWidth: true
                visible: player.artist !== ""
                text: player.artist
                elide: Text.ElideRight
                opacity: 0.7
                font: Kirigami.Theme.smallFont
            }
        }

        QQC2.BusyIndicator {
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: Kirigami.Units.iconSizes.small
            visible: player.loading
            running: player.loading
        }

        QQC2.Label {
            Layout.alignment: Qt.AlignVCenter
            Layout.maximumWidth: Kirigami.Units.gridUnit * 14
            visible: player.error !== ""
            text: player.error
            elide: Text.ElideRight
            color: Kirigami.Theme.negativeTextColor
            font: Kirigami.Theme.smallFont
        }

        QQC2.ToolButton {
            objectName: "muteButton"

            Layout.alignment: Qt.AlignVCenter
            icon.name: player.muted ? "audio-volume-muted" : "audio-volume-high"
            text: player.muted ? i18n("Unmute") : i18n("Mute")
            display: QQC2.AbstractButton.IconOnly

            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: text
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

            onClicked: player.muted = !player.muted
        }

        QQC2.Slider {
            objectName: "volumeSlider"

            // Konvergente UI: Auf schmalen Displays (Handy) bleibt der
            // Slider Platz für Sendername/Titel; dort ist die Lautstärke
            // über den Mute-Knopf erreichbar. Schwellwert wie in Main.qml.
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: Kirigami.Units.gridUnit * 6
            visible: bar.width >= 600
            from: 0.0
            to: 1.0
            value: player.volume
            onMoved: player.volume = value

            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: i18n("Volume: %1%", Math.round(player.volume * 100))
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
    }
}
