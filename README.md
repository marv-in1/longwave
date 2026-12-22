# Longwave

**Longwave** is a KDE-native internet radio player built with Kirigami (QML) and
GStreamer – an homage to [GNOME Shortwave](https://gitlab.gnome.org/World/Shortwave).

It streams thousands of stations from the community-driven
[radio-browser.info](https://www.radio-browser.info) database, shows the current
song from ICY metadata, keeps a history of played tracks and integrates with the
Plasma media controls via MPRIS.

![Screenshot: Station search](screenshots/search.png)
_(Screenshots will be added soon)_

## Features

- **Station search** across the radio-browser.info database with automatic
  server failover and filters (country, language, tag)
- **Playback** via GStreamer with buffering state machine, volume and mute,
  and the last station restored on startup
- **Favorites & local stations** stored in SQLite (schema compatible with
  Shortwave) – star stations in the search or add your own by URL
- **ICY track detection**: the current song title is shown in the mini player
  (artist = station name, as sent by the stream)
- **Track history** – “Recently Played” page with per-track duration,
  persisted locally
- **MPRIS2 integration**: the Plasma media widget (e.g. Plasmusic) shows the
  current track and can play/pause, stop and change the volume
- Full player controls in the mini player: play/pause (real GStreamer
  pipeline pause), stop, volume slider, mute
- **German translation** (more languages welcome – see below)

## Build

### Dependencies (Ubuntu 24.04 / KDE neon package names)

```bash
sudo apt install cmake ninja-build git gcc g++ \
    qt6-base-dev qt6-declarative-dev qt6-quickcontrols2-dev qt6-network-dev \
    qt6-sql-dev qt6-dbus-dev \
    extra-cmake-modules \
    kf6-kirigami-dev libkf6i18n-dev libkf6coreaddons-dev libkf6config-dev \
    libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev \
    gettext
```

GStreamer runtime plugins as needed, e.g. `gst-plugins-good` (ICY metadata,
MP3 via `gst-plugins-ugly`/`libav` depending on the codec).

### Configure & compile

```bash
cd longwave
cmake -G Ninja -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Run

```bash
./longwave/build/bin/longwave
```

or, if your system provides an older Qt/KF6 runtime than the development
packages, use the included wrapper (see `.bootstrap/`):

```bash
cd longwave && ./run.sh
```

### Install (optional)

```bash
cmake --install build   # prefix: /usr/local, or pass --prefix to cmake
```

## Translations

The user interface is English (source language) with a complete German
translation. Translations are very welcome!

To add a language (no code changes required):

1. Extract the message template: `cd longwave && podir=po ./Messages.sh`
2. Create `longwave/po/<lang>/longwave.po` (e.g. copy from
   `po/longwave.pot`, set the `Language:` header and the plural forms)
3. Translate the strings, then verify: `msgfmt --check po/<lang>/longwave.po`
4. Rebuild – `ki18n_install(po)` picks the file up automatically.

## Credits & Acknowledgements

Longwave is **inspired by and dedicated to**
[GNOME Shortwave](https://gitlab.gnome.org/World/Shortwave) by
**Felix Häcker** and the Shortwave contributors. Shortwave's documented
concepts were ported as a specification under GPL-3.0-or-later: the
radio-browser API usage, ICY metadata handling, the SQLite library schema
and the GStreamer playback/recording pipeline design.

Longwave is an **independent project, not a fork** – it shares no code with
Shortwave; the KDE/Qt implementation was written from scratch.

Thanks to the [radio-browser.info](https://www.radio-browser.info)
community for maintaining the open station database.

## License

[GPL-3.0-or-later](LICENSE) – the same license as GNOME Shortwave.

Copyright 2026 Longwave contributors.
