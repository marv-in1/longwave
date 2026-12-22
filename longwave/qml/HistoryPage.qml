// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: i18n("Recently Played")

    actions: [
        Kirigami.Action {
            icon.name: "edit-clear-all"
            text: i18n("Clear")
            tooltip: i18n("Delete the entire track history")
            visible: history.count > 0
            onTriggered: history.clear()
        }
    ]

    ListView {
        id: historyList

        anchors.fill: parent
        model: history

        delegate: QQC2.ItemDelegate {
            id: delegate

            required property string title
            required property string artist
            required property string stationName
            required property double startedAt
            required property int durationSec

            width: ListView.view ? ListView.view.width : undefined

            onClicked: console.info("M6: Track-Details", delegate.title)

            contentItem: RowLayout {
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Icon {
                    Layout.alignment: Qt.AlignTop
                    implicitWidth: Kirigami.Units.iconSizes.smallMedium
                    implicitHeight: Kirigami.Units.iconSizes.smallMedium
                    source: "view-media-track"
                    isMask: true
                    color: Kirigami.Theme.textColor
                }

                ColumnLayout {
                    spacing: 0
                    Layout.fillWidth: true

                    QQC2.Label {
                        Layout.fillWidth: true
                        text: delegate.title
                        elide: Text.ElideRight
                        font.weight: Font.Medium
                    }

                    QQC2.Label {
                        Layout.fillWidth: true
                        text: {
                            const parts = [delegate.stationName];
                            const date = new Date(delegate.startedAt);
                            parts.push(Qt.formatDateTime(date, Qt.locale().dateTimeFormat(Qt.locale().ShortFormat)));
                            if (delegate.durationSec > 0) {
                                const minutes = Math.floor(delegate.durationSec / 60);
                                const seconds = delegate.durationSec % 60;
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

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - (Kirigami.Units.largeSpacing * 4)

            visible: historyList.count === 0 && history.error === ""

            text: i18n("Nothing played yet")
            explanation: i18n("Played tracks of your radio stations will appear here.")
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - (Kirigami.Units.largeSpacing * 4)

            visible: history.error !== ""

            text: i18n("History database error")
            explanation: history.error
        }
    }
}
