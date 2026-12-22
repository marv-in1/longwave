// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: i18n("Search")

    property string filterCountry: ""
    property string filterLanguage: ""
    property string filterTag: ""
    property bool initialSearchDone: false

    actions: [
        Kirigami.Action {
            icon.name: "search"
            text: i18n("Filters")
            tooltip: i18n("Filter stations by country, language or tag")
            onTriggered: filterSheet.open()
        }
    ]

    header: Kirigami.SearchField {
        id: searchField
        width: parent.width

        onTextChanged: debounce.restart()
        onAccepted: {
            debounce.stop();
            page.runSearch();
        }

        Timer {
            id: debounce
            interval: 500
            onTriggered: page.runSearch()
        }
    }

    function runSearch() {
        client.search(searchField.text, page.filterCountry, page.filterLanguage, page.filterTag);
    }

    Component.onCompleted: {
        if (client.ready) {
            page.initialSearchDone = true;
            page.runSearch();
        }
    }

    Connections {
        target: client

        function onReadyChanged() {
            if (client.ready && !page.initialSearchDone) {
                page.initialSearchDone = true;
                page.runSearch();
            }
        }
    }

    FilterSheet {
        id: filterSheet
        onApplied: {
            page.filterCountry = filterSheet.country;
            page.filterLanguage = filterSheet.language;
            page.filterTag = filterSheet.tag;
            page.runSearch();
        }
    }

    ListView {
        id: stationList

        anchors.fill: parent
        model: client.model
        delegate: StationDelegate {}

        QQC2.BusyIndicator {
            anchors.centerIn: parent
            running: client.searching || !client.ready
            visible: running
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - (Kirigami.Units.largeSpacing * 4)

            visible: client.ready && !client.searching && stationList.count === 0

            text: client.error !== "" ? client.error : i18n("No stations found")
            explanation: client.error !== "" ? i18n("Check your internet connection.")
                : i18n("Try a different search term or fewer filters.")

            helpfulAction: Kirigami.Action {
                visible: client.error !== ""
                icon.name: "view-refresh"
                text: i18n("Retry")
                onTriggered: client.rediscover()
            }
        }
    }
}
