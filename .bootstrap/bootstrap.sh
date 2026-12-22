#!/bin/bash
# Root-freier Bootstrap für Longwave (Nacht-Autopilot, 21.12.2026)
#
# Warum: sudo ist nicht non-interaktiv nutzbar, keine Compiler installiert.
# Trick: 'apt-get download' läuft ohne root. .debs werden hier in den
# Projektordner geladen und per 'dpkg-deb -x' in einen lokalen Prefix
# entpackt. Gelinkt wird gegen die bereits systemweit installierten
# Qt6/KF6-Runtime-Libs. Keine Systemänderungen.
#
# Aufruf: bash .bootstrap/bootstrap.sh

set -u
cd "$(dirname "$0")/.." || exit 1
ROOT="$PWD"
DEBS="$ROOT/.bootstrap/debs"
SYS="$ROOT/.bootstrap/sysroot"
mkdir -p "$DEBS" "$SYS"

TOP="gcc-13 g++-13 cpp-13 make cmake ninja-build git pkg-config \
extra-cmake-modules \
qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-declarative-dev-tools \
\
kf6-kirigami-dev libkf6i18n-dev libkf6coreaddons-dev libkf6config-dev \
libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev liborc-0.4-dev gettext"

echo "== 1/5 Abhängigkeiten rekursiv sammeln =="
ALL=$(LD_LIBRARY_PATH= apt-cache depends --recurse --no-recommends --no-suggests \
      --no-conflicts --no-breaks --no-replaces --no-enhances $TOP 2>/dev/null \
      | grep -E '^[a-zA-Z0-9]' | sort -u)
echo "Kandidaten gesamt: $(echo "$ALL" | wc -l)"

echo "== 2/5 Nicht installierte, echte Pakete bestimmen =="
TODO=()
for p in $ALL; do
  # virtuelle Pakete überspringen (kein echtes 'Package:'-Feld)
  LD_LIBRARY_PATH= apt-cache show "$p" >/dev/null 2>&1 || continue
  st=$(dpkg-query -W -f='${db:Status-Abbrev}' "$p" 2>/dev/null || true)
  case "$st" in
    ii*) ;; # installiert -> überspringen
    *) TODO+=("$p") ;;
  esac
done
echo "Zu laden: ${#TODO[@]} Pakete"

echo "== 3/5 Herunterladen (LD_LIBRARY_PATH cleared) =="
cd "$DEBS" || exit 1
ok=0; miss=0
for p in "${TODO[@]}"; do
  ls "${p}"_*.deb >/dev/null 2>&1 && { ok=$((ok+1)); continue; }
  if LD_LIBRARY_PATH= apt-get download "$p:amd64" >/dev/null 2>&1 \
     || LD_LIBRARY_PATH= apt-get download "$p" >/dev/null 2>&1; then
    ok=$((ok+1))
  else
    echo "  DOWNLOAD FEHLGESCHLAGEN: $p"
    miss=$((miss+1))
  fi
done
echo "Downloads ok: $ok, fehlgeschlagen: $miss, .debs: $(ls *.deb 2>/dev/null | wc -l)"

echo "== 4/5 Entpacken nach sysroot =="
cd "$DEBS" || exit 1
for f in *.deb; do
  dpkg-deb -x "$f" "$SYS" || echo "  EXTRACT FEHLER: $f"
done

echo "== 5/5 Defekte Symlinks auf System-Libs umbiegen =="
find "$SYS" -xtype l 2>/dev/null | while read -r l; do
  base=$(basename "$(readlink "$l")")
  [ -z "$base" ] && continue
  if [ -e "/usr/lib/x86_64-linux-gnu/$base" ]; then
    ln -sf "/usr/lib/x86_64-linux-gnu/$base" "$l"
    echo "  Symlink gefixt: $l -> /usr/lib/x86_64-linux-gnu/$base"
  fi
done

# Convenience-Symlinks für Compiler
ln -sf gcc-13 "$SYS/usr/bin/gcc"
ln -sf g++-13 "$SYS/usr/bin/g++"
ln -sf gcc-13 "$SYS/usr/bin/cc"
ln -sf g++-13 "$SYS/usr/bin/c++"

echo "Bootstrap fertig: $SYS ($(du -sh "$SYS" 2>/dev/null | cut -f1))"
echo "Achtung: ggf. fehlgeschlagene Downloads oben prüfen."

# --- Force-Liste (Night-Autopilot, 21.12.2026) ---
# Diese Runtime-Pakete sind systemweit installiert (ältere Version!) und
# werden vom Skip-Filter übersprungen. Die Dev-Pakete aus den apt-Listen
# referenzieren aber die NEUERE Version -> immer mit in den Sysroot legen:
# qt6-base/qt6-declarative (6.12: qtpaths & QML-Tools brauchen sie),
# kf6-kirigami/ki18n/kcoreaddons/kconfig (6.33: Imported-Target-Check).
FORCE="qt6-base qt6-declarative kf6-kirigami kf6-ki18n kf6-kcoreaddons kf6-kconfig"
echo "== Zusätzlich (FORCE): Runtime-Pakete für Tool-/Link-Kompatibilität =="
cd "$DEBS"
for p in $FORCE; do
  LD_LIBRARY_PATH= apt-get download "$p:amd64" >/dev/null 2>&1 \
    || LD_LIBRARY_PATH= apt-get download "$p" >/dev/null 2>&1 \
    || echo "  FORCE-DOWNLOAD FEHLGESCHLAGEN: $p"
done
for f in *.deb; do dpkg-deb -x "$f" "$SYS" 2>/dev/null; done
find "$SYS" -xtype l 2>/dev/null | while read -r l; do
  base=$(basename "$(readlink "$l")")
  [ -e "$(dirname "$l")/$base" ] || { [ -e "/usr/lib/x86_64-linux-gnu/$base" ] && ln -sf "/usr/lib/x86_64-linux-gnu/$base" "$l"; }
done
echo "Force-Abschnitt fertig."

# --- Hinweis (21.12.2026): GStreamer NICHT über pkg-config in CMake finden ---
# Der Projektpfad enthält ein Leerzeichen; pkg-config splittet Werte an
# Leerzeichen -> prefix-Umschreibung ist unmöglich. Longwaves CMakeLists
# setzt daher Include-Pfade/Link-Libs direkt (SYSROOT-agnostisch).
