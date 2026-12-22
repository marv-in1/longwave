#!/bin/sh
# SPDX-FileCopyrightText: 2026 Longwave contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Extrahiert alle übersetzbaren Strings (QML + C++) in $podir/longwave.pot.
# KDE-Standard-Workflow (Scripty-kompatibel): lokal aufrufen mit
#   podir=po ./Messages.sh
# Neue Sprache beisteuern: po/<lang>/longwave.po aus dem pot ableiten
# (msginit --locale=<lang> oder kopieren + Kopf anpassen).

# Scripty setzt XGETTEXT und podir; lokal sinnvolle Defaults.
XGETTEXT="${XGETTEXT:-xgettext}"
PODIR="${podir:-po}"

mkdir -p "$PODIR"

POT="$PODIR/longwave.pot"

# C++: KI18n-Schlüsselwörter (i18n/i18nc/i18np/i18ncp)
$XGETTEXT --language=C++ \
    --from-code=UTF-8 \
    --copyright-holder="Longwave contributors" \
    --msgid-bugs-address="https://github.com/marv-in1/longwave/issues" \
    --package-name=longwave \
    --package-version=0.1.0 \
    --keyword=i18n \
    --keyword=i18nc:1c,2 \
    --keyword=i18np:1,2 \
    --keyword=i18ncp:1c,2,3 \
    --output="$POT" \
    src/*.cpp src/*/*.cpp src/*/*.h

# QML: i18n()-Aufrufe über den JavaScript-Parser von xgettext
$XGETTEXT --language=JavaScript \
    --from-code=UTF-8 \
    --copyright-holder="Longwave contributors" \
    --msgid-bugs-address="https://github.com/marv-in1/longwave/issues" \
    --package-name=longwave \
    --package-version=0.1.0 \
    --keyword=i18n \
    --keyword=i18nc:1c,2 \
    --keyword=i18np:1,2 \
    --keyword=i18ncp:1c,2,3 \
    --join-existing \
    --output="$POT" \
    qml/*.qml

echo "POT aktualisiert: $POT"
