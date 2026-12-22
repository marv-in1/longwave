// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.OverlaySheet {
    id: sheet

    signal applied()

    property alias country: countryField.text
    property alias language: languageField.text
    property alias tag: tagField.text

    function reset() {
        countryField.text = "";
        languageField.text = "";
        tagField.text = "";
    }

    header: Kirigami.Heading {
        text: i18n("Filters")
    }

    ColumnLayout {
        spacing: Kirigami.Units.smallSpacing
        width: Kirigami.Units.gridUnit * 20

        QQC2.Label {
            text: i18n("Country")
            font: Kirigami.Theme.smallFont
        }
        QQC2.TextField {
            id: countryField
            Layout.fillWidth: true
            placeholderText: i18n("e.g. Germany")
        }

        QQC2.Label {
            text: i18n("Language")
            font: Kirigami.Theme.smallFont
        }
        QQC2.TextField {
            id: languageField
            Layout.fillWidth: true
            placeholderText: i18n("e.g. English")
        }

        QQC2.Label {
            text: i18n("Tag")
            font: Kirigami.Theme.smallFont
        }
        QQC2.TextField {
            id: tagField
            Layout.fillWidth: true
            placeholderText: i18n("e.g. jazz, news, pop")
        }

        Item { Layout.fillHeight: true }

        RowLayout {
            QQC2.Button {
                Layout.fillWidth: true
                text: i18n("Reset")
                icon.name: "edit-clear-all"
                onClicked: {
                    countryField.text = "";
                    languageField.text = "";
                    tagField.text = "";
                }
            }
            QQC2.Button {
                Layout.fillWidth: true
                text: i18n("Apply")
                icon.name: "dialog-ok"
                onClicked: {
                    // Zurück an die Suchseite
                    sheet.applied();
                    sheet.close();
                }
            }
        }
    }
}
