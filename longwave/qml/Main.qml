// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root

    title: i18n("Longwave")

    // Ursprüngliche Fenstergröße des Shortwave-Originals (gschema: 1000x675)
    width: 1000
    height: 675
    minimumWidth: Kirigami.Units.gridUnit * 18
    minimumHeight: Kirigami.Units.gridUnit * 22

    // Direktes Objekt statt Component: vermeidet die offscreen-Warnung
    // „Created graphical object was not placed in the graphics scene"
    pageStack.initialPage: SearchPage {}

    // Desktop-Sidebar: Den GlobalDrawer in den PageRow als linke Sidebar
    // integrieren. Ohne diese Zuweisung schiebt Kirigami den contentItem
    // um die Drawer-Breite nach rechts UND verschiebt den Footer um
    // dieselbe Breite nach links aus dem Fenster (BUG 2: Mini-Player-
    // Text und Play-Knopf abgeschnitten). Mit leftSidebar ist der Margin 0
    // und der Footer liegt komplett sichtbar unten.
    pageStack.leftSidebar: globalDrawer

    globalDrawer: Kirigami.GlobalDrawer {
        title: i18n("Longwave")
        // Desktop: Sidebar, mobil: Hamburger-Menü (Kirigami wählt automatisch)
        modal: false
        collapsible: true

        actions: [
            Kirigami.Action {
                text: i18n("Search")
                icon.name: "search"
                onTriggered: root.pageStack.replace(searchPageComponent)
            },
            Kirigami.Action {
                text: i18n("Library")
                icon.name: "bookmarks"
                onTriggered: root.pageStack.replace(libraryPageComponent)
            },
            Kirigami.Action {
                text: i18n("Recently Played")
                icon.name: "view-media-recent"
                onTriggered: root.pageStack.replace(historyPageComponent)
            },
            Kirigami.Action {
                text: i18n("Now Playing")
                icon.name: "media-playback-playing"
                onTriggered: root.pageStack.replace(nowPlayingPageComponent)
            }
        ]
    }

    footer: PlayerBar {}

    Component {
        id: searchPageComponent
        SearchPage {}
    }

    Component {
        id: libraryPageComponent
        LibraryPage {}
    }

    Component {
        id: historyPageComponent
        HistoryPage {}
    }

    Component {
        id: nowPlayingPageComponent
        NowPlayingPage {}
    }
}
