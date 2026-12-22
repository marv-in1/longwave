// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.ItemDelegate {
    id: delegate

    required property var station
    required property bool isFavorite

    width: ListView.view ? ListView.view.width : undefined

    text: station.name

    // Klick: Wiedergabe über den GStreamer-Player
    onClicked: player.playStation(station)

    contentItem: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Icon {
            Layout.alignment: Qt.AlignTop | Qt.AlignLeft
            implicitWidth: Kirigami.Units.iconSizes.medium
            implicitHeight: Kirigami.Units.iconSizes.medium
            source: "audio-x-generic"
            isMask: true
            color: Kirigami.Theme.textColor
        }

        ColumnLayout {
            spacing: 0

            QQC2.Label {
                Layout.fillWidth: true
                text: delegate.text
                elide: Text.ElideRight
                font.weight: Font.Medium
            }

            QQC2.Label {
                Layout.fillWidth: true
                text: {
                    const parts = [];
                    if (delegate.station.country !== "") parts.push(delegate.station.country);
                    if (delegate.station.codec !== "") parts.push(delegate.station.codec);
                    if (delegate.station.bitrate > 0) parts.push(delegate.station.bitrate + " " + i18n("kbit/s"));
                    if (parts.length === 0 && delegate.station.tags !== "") {
                        parts.push(delegate.station.tags);
                    }
                    return parts.join(" · ");
                }
                elide: Text.ElideRight
                opacity: 0.7
                font: Kirigami.Theme.smallFont
            }
        }

        Item { Layout.fillWidth: true }

        QQC2.ToolButton {
            Layout.alignment: Qt.AlignVCenter
            icon.name: delegate.isFavorite ? "starred" : "non-starred"
            opacity: delegate.isFavorite ? 1.0 : 0.6

            onClicked: {
                if (delegate.isFavorite) {
                    library.removeFavorite(delegate.station.uuid);
                } else {
                    library.addFavorite(delegate.station);
                }
            }
        }

        Kirigami.Icon {
            Layout.alignment: Qt.AlignVCenter
            visible: delegate.station.uuid === player.stationUuid
            implicitWidth: Kirigami.Units.iconSizes.smallMedium
            implicitHeight: Kirigami.Units.iconSizes.smallMedium
            source: "media-playback-start"
            isMask: true
            color: Kirigami.Theme.highlightColor
        }

        QQC2.Label {
            Layout.alignment: Qt.AlignVCenter
            visible: delegate.station.votes > 0
            // Pluralform (i18np): "%1 vote" / "%1 votes"
            text: i18np("%1 vote", "%1 votes", delegate.station.votes)
            opacity: 0.5
            font: Kirigami.Theme.smallFont
        }
    }
}
