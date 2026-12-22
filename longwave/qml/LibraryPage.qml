// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: i18nc("Page title: the collection of favorite and local stations", "Library")

    actions: [
        Kirigami.Action {
            icon.name: "list-add"
            text: i18n("Add Station")
            tooltip: i18n("Add a custom local station by URL")
            onTriggered: localStationDialog.open()
        }
    ]

    LocalStationDialog {
        id: localStationDialog
        onAccepted: (name, url) => library.addLocalStation(name, url)
    }

    ListView {
        id: libraryList

        // LibraryModel IST das Modell (QAbstractListModel als Context-
        // Property). Vorher stand hier „library.model" – LibraryModel
        // hat keine model-Property, das war undefined und die Liste
        // blieb immer leer, obwohl die Datenbank korrekt speichert.
        objectName: "libraryList"
        anchors.fill: parent
        model: library
        delegate: StationDelegate {}

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - (Kirigami.Units.largeSpacing * 4)

            visible: libraryList.count === 0

            text: library.error !== "" ? library.error : i18n("No favorites yet")
            explanation: library.error !== "" ? ""
                : i18n("Star stations in the search page, or add a local station by URL.")

            helpfulAction: Kirigami.Action {
                visible: library.error === ""
                icon.name: "search"
                text: i18n("Search Stations")
                onTriggered: root.pageStack.replace(searchPageComponent)
            }
        }
    }
}
