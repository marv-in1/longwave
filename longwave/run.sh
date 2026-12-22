#!/bin/bash
# SPDX-FileCopyrightText: 2026 Longwave contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Lokaler Start-Wrapper für Longwave (Nacht-Autopilot).
#
# Warum: Die App ist gegen den AKTUELLEN Repo-Stand gebaut (Qt 6.12/KF6 6.33,
# die Installationskandidaten der Neon-Repos). Die System-Runtime ist noch
# Qt 6.11.1/KF6 6.31. Bis zum nächsten System-Update (das genau diese
# Versionen einspielt) liefert dieser Wrapper die passenden Runtime-Teile
# aus dem lokalen Bootstrap-Sysroot dazu:
#  - Qt-6.12-Bibliotheken + Platform-Plugins (LD_LIBRARY_PATH/QT_PLUGIN_PATH)
#  - KF6-6.33-Bibliotheken
# QML-Module (Kirigami, qqc2-desktop-style) kommen weiter vom System und
# sind unter Qt 6.12 abwärtskompatibel (übliche Upgrade-Richtung).
#
# Nach dem nächsten System-Update ist dieser Wrapper überflüssig:
#   ./build/bin/longwave  genügt dann.

set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
PROJECT="$(cd "$HERE/.." && pwd)"

source "$PROJECT/.bootstrap/env.sh"

# Qt-6.12-Plugins aus dem Sysroot
export QT_PLUGIN_PATH="$SYS/usr/lib/x86_64-linux-gnu/qt6/plugins"

exec "$HERE/build/bin/longwave" "$@"
