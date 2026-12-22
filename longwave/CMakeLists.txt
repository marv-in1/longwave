# SPDX-FileCopyrightText: 2026 Longwave contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Longwave – KDE-nativer Internet-Radio-Player (Kirigami/QML, GStreamer)
# Hommage an GNOME Shortwave (https://gitlab.gnome.org/World/Shortwave, GPL-3.0)

cmake_minimum_required(VERSION 3.21)

project(longwave VERSION 0.1.0 LANGUAGES CXX)

set(KF_MIN_VERSION "6.0.0")
set(QT_MIN_VERSION "6.5.0")

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings NO_POLICY_SCOPE)
include(KDECompilerSettings NO_POLICY_SCOPE)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core Quick Qml QuickControls2 Network Sql DBus)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS Kirigami I18n CoreAddons Config)

# GStreamer (C-API), bewusst NICHT über pkg-config: Der Projektpfad enthält
# ein Leerzeichen, an dem pkg-config bei Präfix-Werten zerbricht. Ohne $SYS
# (Nacht-Bootstrap) sind dies die Standard-Systempfade -> der native Build
# mit regulären Dev-Paketen funktioniert unverändert.
if(DEFINED ENV{SYS})
    set(LW_GST_ROOT "$ENV{SYS}/usr")
else()
    set(LW_GST_ROOT "/usr")
endif()
add_library(longwave_gstreamer INTERFACE)
target_include_directories(longwave_gstreamer INTERFACE
    ${LW_GST_ROOT}/include/gstreamer-1.0
    ${LW_GST_ROOT}/include/glib-2.0
    ${LW_GST_ROOT}/include/x86_64-linux-gnu
    ${LW_GST_ROOT}/lib/x86_64-linux-gnu/glib-2.0/include
    ${LW_GST_ROOT}/include/orc-0.4
)
target_link_libraries(longwave_gstreamer INTERFACE
    gstreamer-1.0
    gstaudio-1.0
    gstbase-1.0
    gobject-2.0
    glib-2.0
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Wichtig: KEIN Build-RPATH! Sonst lädt die App Sysroot-Qt (6.12) gemischt
# mit System-Qt (6.11.1). Die App muss NUR gegen die System-Runtime linken.
set(CMAKE_SKIP_RPATH TRUE)
set(CMAKE_AUTOMOC ON)

set(LONGWAVE_CORE_SOURCES
    src/radiobrowser/station.h
    src/radiobrowser/station.cpp
    src/radiobrowser/stationmodel.h
    src/radiobrowser/stationmodel.cpp
    src/radiobrowser/client.h
    src/radiobrowser/client.cpp
    src/player/gstplayer.h
    src/player/gstplayer.cpp
    src/player/track.h
    src/library/librarydb.h
    src/library/librarydb.cpp
    src/library/librarymodel.h
    src/library/librarymodel.cpp
    src/history/trackhistory.h
    src/history/trackhistory.cpp
    src/mpris/mpris.h
    src/mpris/mpris.cpp
)

qt_add_executable(longwave
    src/main.cpp
    ${LONGWAVE_CORE_SOURCES}
)

qt_add_qml_module(longwave
    URI org.kde.longwave
    VERSION 1.0
    RESOURCE_PREFIX /org/kde/longwave
    QML_FILES
        qml/Main.qml
        qml/SearchPage.qml
        qml/StationDelegate.qml
        qml/FilterSheet.qml
        qml/PlayerBar.qml
        qml/LibraryPage.qml
        qml/LocalStationDialog.qml
        qml/HistoryPage.qml
)

target_compile_definitions(longwave PRIVATE
    LONGWAVE_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(longwave PRIVATE
    Qt6::Core
    Qt6::Quick
    Qt6::Qml
    Qt6::QuickControls2
    Qt6::Network
    Qt6::Sql
    Qt6::DBus
    KF6::Kirigami
    KF6::I18n
    KF6::CoreAddons
    KF6::ConfigCore
    longwave_gstreamer
)

install(TARGETS longwave ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})

# i18n: po/<sprache>/longwave.po -> share/locale/<sprache>/LC_MESSAGES/longwave.mo
# Neue Sprachen: einfach po/<lang>/longwave.po ergänzen (kein Code nötig).
# Extraktion der Strings: ./Messages.sh (xgettext, KDE-Standard-Workflow).
ki18n_install(po)

# Headloser Smoke-Test des Kerns (Server-Failover + Live-Suche)
add_executable(lwprobe
    tests/lwprobe.cpp
    ${LONGWAVE_CORE_SOURCES}
)
target_link_libraries(lwprobe PRIVATE
    Qt6::Core
    Qt6::Network
    Qt6::Sql
    Qt6::DBus
    KF6::ConfigCore
    KF6::I18n
    longwave_gstreamer
)
target_include_directories(lwprobe PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Headloser UI-Smoke-Test: echte QML-Seiten aus dem Quellbaum mit echten
# C++-Backends laden (offscreen) und Struktur/Layout pruefen. Deckt die
# QML-Schicht ab, die lwprobe nicht sieht (BUG-1-Klasse: kaputte Bindings).
add_executable(lwuitest
    tests/lwuitest.cpp
    ${LONGWAVE_CORE_SOURCES}
)
target_link_libraries(lwuitest PRIVATE
    Qt6::Core
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
    Qt6::Sql
    Qt6::DBus
    KF6::Kirigami
    KF6::I18n
    KF6::ConfigCore
    longwave_gstreamer
)
target_include_directories(lwuitest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_definitions(lwuitest PRIVATE
    LW_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
)
