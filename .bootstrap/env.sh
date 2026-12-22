# Build-Umgebung für Longwave (root-frei, lokal)
# Aufruf in jedem Build-Command: source .bootstrap/env.sh
# Sysroot relativ zum Skript ermitteln (pfadunabhaengig)
export SYS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/sysroot"
export PATH="$SYS/usr/lib/qt6/bin:$SYS/usr/bin:$PATH"
# WICHTIG: LD_LIBRARY_PATH des Vibe-Bundles stört System-Tools.
# Stattdessen: Sysroot-Libs zuerst (cmake/pkgconfig brauchen dort
# extrahierte Laufzeit-Libs wie librhash/libpkgconf, die systemweit fehlen).
# Sysroot enthält NUR nicht systemweit installierte Pakete -> keine Konflikte.
export LD_LIBRARY_PATH="$SYS/usr/lib/x86_64-linux-gnu"
# Header/Libs aus dem lokalen Sysroot vor den Systempfaden
export CPATH="$SYS/usr/include"
export LIBRARY_PATH="$SYS/usr/lib/x86_64-linux-gnu:$SYS/usr/lib"
export PKG_CONFIG_PATH="$SYS/usr/lib/x86_64-linux-gnu/pkgconfig:$SYS/usr/share/pkgconfig"
export CMAKE_PREFIX_PATH="$SYS/usr"
# Compiler/Tools
export CC="$SYS/usr/bin/gcc-13"
export CXX="$SYS/usr/bin/g++-13"
