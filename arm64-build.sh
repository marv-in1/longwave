#!/bin/bash
# ARM64-Build im proot-5.4+qemu-Rootfs. MUSS vom Projekt-Root aufgerufen werden.
# WICHTIG: alle proot-Pfade RELATIV - proot splittet Optionswerte an Spaces!
# Robust gegen transiente qemu-Crashes: echte RCs + Logdateien + Retry.
set -e
cd "$(dirname "$0")"
PROOT=".tools-proot/usr/bin/proot"

# runlog <name> <cmd>: fuehrt cmd im Gast aus, Log -> longwave/<name>.log,
# inneren RC in <name>.rc; 3 Versuche (ninja/cpack sind inkrementell/idempotent).
runlog() {
    local name="$1" cmd="$2" attempt prc irc
    for attempt in 1 2 3; do
        env -u LD_PRELOAD -u LD_LIBRARY_PATH PROOT_NO_SECCOMP=1 "$PROOT" -0 \
            -R .arm64-root -b "longwave:/src" \
            -q .arm64-root/usr/bin/qemu-aarch64-static \
            /bin/bash -c "export LC_ALL=C; rm -f /src/$name.rc; ($cmd) > /src/$name.log 2>&1; echo \$? > /src/$name.rc"
        prc=$?
        irc=$(cat "longwave/$name.rc" 2>/dev/null || echo missing)
        if [ "$prc" -eq 0 ] && [ "$irc" = "0" ]; then
            echo "== $name OK =="
            tail -5 "longwave/$name.log"
            return 0
        fi
        echo "-- $name: Versuch $attempt fehlgeschlagen (proot rc=$prc, inner rc=$irc) --"
        tail -4 "longwave/$name.log" 2>/dev/null
    done
    echo "== $name: ENDGUETIG FEHLGESCHLAGEN =="
    return 1
}

echo "== ARM64: cmake configure (falls noetig) =="
[ -f longwave/build-arm/build.ninja ] && echo "build.ninja existiert - configure uebersprungen" \
    || runlog conf "rm -rf /src/build-arm && cmake -G Ninja -B /src/build-arm -S /src -DCMAKE_BUILD_TYPE=Release"

echo "== ARM64: build =="
runlog build "cmake --build /src/build-arm -j8"

echo "== ARM64: cpack deb =="
runlog cpack "cd /src/build-arm && cpack"

echo "== ARM64: checks =="
runlog check "file /src/build-arm/bin/longwave | head -1 && dpkg-deb -f /src/build-arm/longwave_0.1.0_arm64.deb Architecture Version && dpkg-deb -I /src/build-arm/longwave_0.1.0_arm64.deb | grep -E 'Depends|Recommends'"
echo "ARM_BUILD_DONE"
