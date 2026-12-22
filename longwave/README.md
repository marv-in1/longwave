# Longwave – KDE-nativer Internet-Radio-Player

Kirigami/QML + GStreamer, Hommage an
[GNOME Shortwave](https://gitlab.gnome.org/World/Shortwave) –
Beschreibung, Build-Anleitung, Features und Danksagung siehe
[../README.md](../README.md).

```bash
cmake -G Ninja -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build
./run.sh   # oder build/bin/longwave
```

Entwicklungsdokumentation: [../STATUS.md](../STATUS.md),
[../ENTSCHEIDUNGEN.md](../ENTSCHEIDUNGEN.md),
Portierungsanalyse: [../ANALYSE.md](../ANALYSE.md).

Lizenz: GPL-3.0-or-later ([../LICENSE](../LICENSE)).
