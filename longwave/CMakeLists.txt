# SPDX-FileCopyrightText: 2026 Longwave contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Longwave – KDE-nativer Internet-Radio-Player (Kirigami/QML, GStreamer)
# Hommage an GNOME Shortwave (https://gitlab.gnome.org/World/Shortwave, GPL-3.0)

cmake_minimum_required(VERSION 3.21)

project(longwave VERSION 0.3.0 LANGUAGES CXX)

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
# mit regulären Dev-Paketen funktioniert unverändert. Der Multiarch-Triplet
# wird aus dem Compiler ermittelt (x86_64-linux-gnu, aarch64-linux-gnu, ...).
if(DEFINED ENV{SYS})
    set(LW_GST_ROOT "$ENV{SYS}/usr")
else()
    set(LW_GST_ROOT "/usr")
endif()
if(CMAKE_CXX_LIBRARY_ARCHITECTURE)
    set(LW_TRIPLET "${CMAKE_CXX_LIBRARY_ARCHITECTURE}")
else()
    set(LW_TRIPLET "x86_64-linux-gnu")
endif()
add_library(longwave_gstreamer INTERFACE)
target_include_directories(longwave_gstreamer INTERFACE
    ${LW_GST_ROOT}/include/gstreamer-1.0
    ${LW_GST_ROOT}/include/glib-2.0
    ${LW_GST_ROOT}/include/${LW_TRIPLET}
    ${LW_GST_ROOT}/lib/${LW_TRIPLET}/glib-2.0/include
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
    # Standard-Ressourcen-Präfix: Module unter :/qt/qml/<URI> liegen im
    # Standard-QML-Import-Pfad und sind damit auch INSTALLIERT (ohne die
    # qt.conf des Build-Ordners) auffindbar - Voraussetzung für DEB/AppImage.
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
        qml/SearchPage.qml
        qml/StationDelegate.qml
        qml/FilterSheet.qml
        qml/PlayerBar.qml
        qml/LibraryPage.qml
        qml/LocalStationDialog.qml
        qml/HistoryPage.qml
        qml/NowPlayingPage.qml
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

# Desktop-Datei, Metainfo und Icon (für DEB/AppImage-Installationsbaum)
install(FILES data/org.kde.longwave.desktop
        DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES data/org.kde.longwave.metainfo.xml
        DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES data/icons/org.kde.longwave.svg
        DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps)

# i18n: po/<sprache>/longwave.po -> share/locale/<sprache>/LC_MESSAGES/longwave.mo
# Neue Sprachen: einfach po/<lang>/longwave.po ergänzen (kein Code nötig).
# Extraktion der Strings: ./Messages.sh (xgettext, KDE-Standard-Workflow).
ki18n_install(po)

# --- Release-Pakete (CPack/DEB) ---
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "longwave")
set(CPACK_PACKAGE_VERSION "0.3.0")
set(CPACK_PACKAGE_VENDOR "Longwave contributors")
set(CPACK_PACKAGE_CONTACT "Longwave contributors <https://github.com/marv-in1/longwave>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
    "KDE-native internet radio player (Kirigami), homage to GNOME Shortwave")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Longwave contributors <https://github.com/marv-in1/longwave>")
# Architektur automatisch (x86-64/amd64, ARM64/arm64); per -D uebersteuerbar
if(NOT DEFINED CPACK_DEBIAN_PACKAGE_ARCHITECTURE)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
        set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "arm64")
    else()
        set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "amd64")
    endif()
endif()
set(CPACK_DEBIAN_PACKAGE_SECTION "sound")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/marv-in1/longwave")
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION
    "KDE-native internet radio player built with Kirigami and GStreamer, an homage
 to GNOME Shortwave. Station search via radio-browser.info, favorites, ICY
 track detection, track history and MPRIS media controls integration.")
# Automatische Bibliotheks-Abhängigkeiten (dpkg-shlibdeps) plus die QML-Modul-
# und GStreamer-Plugin-Pakete, die shlibdeps nicht sieht (dlopen/Imports).
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
# Distributionspezifische QML-/Style-Paketnamen:
# - KDE neon (amd64): kf6-kirigami, kf6-qqc2-desktop-style
# - Ubuntu ab 26.04 (arm64): qml6-module-org-kde-kirigami, qml6-module-org-kde-qqc2desktopstyle
if(CPACK_DEBIAN_PACKAGE_ARCHITECTURE STREQUAL "arm64")
    set(CPACK_DEBIAN_PACKAGE_DEPENDS
        "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-window, qml6-module-org-kde-kirigami, qml-module-org-kde-qqc2desktopstyle")
else()
    set(CPACK_DEBIAN_PACKAGE_DEPENDS
        "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-window, kf6-kirigami, kf6-qqc2-desktop-style")
endif()
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS
    "gstreamer1.0-plugins-good, gstreamer1.0-libav")

# Dateiname erst nach der Architektur (Referenz oben waere leer)
set(CPACK_PACKAGE_FILE_NAME "longwave_${CPACK_PACKAGE_VERSION}_${CPACK_DEBIAN_PACKAGE_ARCHITECTURE}")

include(CPack)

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
