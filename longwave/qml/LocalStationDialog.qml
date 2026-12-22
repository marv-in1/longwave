// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.OverlaySheet {
    id: sheet

    signal accepted(string name, string url)

    function reset() {
        nameField.text = "";
        urlField.text = "";
    }

    header: Kirigami.Heading {
        text: i18n("Add Local Station")
    }

    ColumnLayout {
        spacing: Kirigami.Units.smallSpacing
        width: Kirigami.Units.gridUnit * 20

        QQC2.Label {
            text: i18n("Name")
            font: Kirigami.Theme.smallFont
        }
        QQC2.TextField {
            id: nameField
            Layout.fillWidth: true
            placeholderText: i18n("e.g. My Private Stream")
        }

        QQC2.Label {
            text: i18n("Stream URL")
            font: Kirigami.Theme.smallFont
        }
        QQC2.TextField {
            id: urlField
            Layout.fillWidth: true
            placeholderText: i18n("https://example.org/stream.mp3")
            inputMethodHints: Qt.ImhUrlCharactersOnly
        }

        Item { Layout.fillHeight: true }

        QQC2.Button {
            Layout.fillWidth: true
            text: i18n("Add")
            icon.name: "list-add"
            enabled: nameField.text.trim() !== "" && urlField.text.trim() !== ""

            onClicked: {
                sheet.accepted(nameField.text.trim(), urlField.text.trim());
                sheet.reset();
                sheet.close();
            }
        }
    }
}
