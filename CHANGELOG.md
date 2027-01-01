# Changelog

## v0.3.0 – 22.12.2026

### Convergent UI: phones and tablets
- The app now adapts to narrow (mobile) and wide (tablet/desktop) windows:
  below 600 dp the navigation drawer becomes a modal overlay with a
  hamburger menu instead of a docked sidebar; above that, the desktop
  sidebar behaviour is kept (Bug-2-safe).
- The mini-player hides the volume slider on narrow windows (mute stays
  reachable); the Now Playing tab keeps its controls fully rendered.
- Verified by a new lwuitest mobile scenario (380x640 dp window).

## v0.2.0 – 22.12.2026

### New: „Now Playing“ tab
- New sidebar entry below „Recently Played“: current track from the
  stream metadata (ICY/Shoutcast via GStreamer tag signal), station info
  with logo/favicon and playback state, and the last three tracks of the
  current session (auto-updating, newest first).
- Quick controls in the tab: Play, Pause, Stop (explicit intents).
- Friendly placeholder instead of an error when a station sends no
  metadata; fully translated (German + English, KI18n workflow).

### Fixes
- Player: leaving pause via Stop now emits `stateChanged` – QML bindings
  and MPRIS PlaybackStatus previously stayed on „Paused“ although the
  pipeline was stopped (found by the new UI test).

## v0.1.0 – 23.12.2026

First public release. Longwave is a KDE-native internet radio player
(Kirigami/QML, GStreamer, Qt6) – an homage to GNOME Shortwave.

### M0 – Scaffolding
- CMake/ECM setup, Kirigami ApplicationWindow, app id `org.kde.longwave`,
  desktop entry, metainfo, icon; offline-startable (offscreen-tested).

### M1 – Station search
- radio-browser.info client with DNS-based server discovery and automatic
  failover, live search with filters (country, language, tag),
  placeholder/error states with retry.

### M2 – Playback
- GStreamer C-API pipeline (`uridecodebin ! audioconvert ! audioresample !
  tee ! queue ! sink`), buffering state machine with pad probes for
  non-live streams, volume (cubic UI ↔ linear sink), mute,
  restore of last station and volume via KConfig.

### M3 – Favorites & local stations
- SQLite library with the Shortwave-compatible schema (user_version 4),
  favorites from the search page, custom local stations by URL,
  library page with add/remove.

### M4 – Track detection, history, MPRIS
- ICY title detection (GST_TAG_TITLE with dedup), Track lifecycle
  (artist = station name, no string splitting – as in Shortwave),
  “Recently Played” page persisted in its own history database
  (dedup, <2 s flicker filter, configurable limit),
  MPRIS2 D-Bus interface for the Plasma media controls (metadata with
  unique track ids, play/pause/stop, volume; Pause pauses the pipeline,
  a parked station restarts with Play).

### Bugfixes
- Favorites list was always empty: the library ListView was bound to
  `library.model` (undefined) instead of the model itself.
- Mini player was cut off at the left window edge (play/pause button and
  text invisible): Kirigami shifts the footer by the global drawer width
  unless the drawer is integrated via `pageStack.leftSidebar`.
- Complete player controls in the mini player: added a stop button,
  tooltips and accessible text for all controls.

### i18n
- Complete German translation (52 strings, incl. plural forms and a
  context for the ambiguous “Library” heading).
- KI18n/ECM workflow: `Messages.sh` extraction, `po/<lang>/longwave.po`,
  `ki18n_install(po)` – new languages without code changes.
- Verified: fully German UI with `LANG=de_DE.UTF-8`, fully English with
  `LANG=en_US.UTF-8`, no mixed languages.
