# Shortwave → KDE/Kirigami: Machbarkeits- und Portierungsanalyse

**Datum:** 21.12.2026 · **Basis:** Shortwave 5.1.0 (GNOME-Original, `main` @ 17.12.2026, bezogen als Quell-Tarball von gitlab.gnome.org/World/Shortwave, 3,4 MB, liegt in `Shortwave/` als Referenz)
**Charakter dieser Analyse:** Machbarkeits-/Planungsstudie. Es wurde **kein Code geschrieben, nichts gebaut** – nur gelesen und vermessen. Speicher vor dem Download geprüft: 375 GB frei.

---

## 1. Ergebnis auf einen Blick

| Frage | Antwort |
|---|---|
| Größe des Originals | **10.007 Zeilen Rust** (73 Dateien) + **2.669 Zeilen GtkBuilder-XML** (22 `.ui`-Dateien) + 141 Zeilen CSS |
| UI-Anteil, der neu gebaut werden muss | **≈ 60–65 %** des Gesamtumfangs (`src/ui` 3.771 Zeilen + XML 2.669 + App-Bootstrap) |
| Kern-Logik „als Code" wiederverwendbar | Nur **≈ 15–20 %** – fast alles ist GObject/GLib-gekapselt |
| Kern-Logik „als Spezifikation" wiederverwendbar | **≈ 90 %** – API-Endpunkte, JSON-Schema, SQL-Schema, GStreamer-Pipelines, Zustandsautomaten sind exakt übertragbar |
| **Empfehlung** | **Option (b): Neubau in C++/QML mit Kirigami**, GStreamer beibehalten, Domänenlogik 1:1 aus dem Original portiert |
| Gröbster Aufwand bis Feature-Parität | ~4.000–5.500 Zeilen QML/C++ (Logik ~1.500–2.000 C++, UI ~2.500–3.500 QML); für eine erfahrene Person in Freizeit grob **3–6 Monate**, MVP deutlich früher (starke Streuung, s. §8) |

---

## 2. Architektur des Originals

### 2.1 Vermessung

| Modul | Zeilen | Inhalt | GTK-Bindung |
|---|---:|---|---|
| `src/ui` | 3.771 | Fenster, Pages (Suche, Bibliothek), Player-View/Toolbar/Gadget, Dialoge (Station, Track, Station hinzufügen, Einstellungen, Geräte, About, Shortcuts), Rows, Cover-Widget, Fehleranzeige | 100 % GTK4/libadwaita + CompositeTemplates |
| `src/audio` | 2.669 | `SwPlayer` (667, GObject), `GstreamerBackend` (669), `SwTrack` (221), TrackModel (137), RecordingState/Mode, MPRIS (281), Windows-SMTC (226), macOS-MPNowPlaying (257) | glib-Objekte + async-channel; GStreamer-Rust-Bindings |
| `src/api` | 1.460 | REST-Client (178), StationRequest (84), StationMetadata/JSON (111), Server-Lookup via DNS (in client.rs), StationModel (130), Sorter (163), Cover-Rendering (354, GSK-RenderNodes + glycin), TextureLoader (108, glycin), HTTP-Cache (52, cacache) | 8/13 Dateien importieren gtk/glycin |
| `src/device` | 575 | Chromecast-Sender (cast-sender-Crate), mDNS-Discovery, DeviceModel | gio |
| `src/database` | 461 | diesel/SQLite: Tabelle `library(uuid, is_local, data, favicon)`, 4 SQL-Migrationen (2019–2021), CRUD-Queries | glib nur am Rand (2/7 Dateien) |
| `src/settings` | 152 | GSettings-Wrapper, 14 Keys (Volumen, letzter Sender, Aufnahmemodus/-dauer/-ordner, …) | gio::Settings |
| Root (`app.rs`, `main.rs`, `utils.rs`, `path.rs`, `config.rs`) | 919 | GTK-Application-Bootstrap, Aktionen (show-track, save-track, cancel-recording, quit), Accels, Track-Notifications, XDG-Background-Portal (ashpd), RB-Server-Lookup, Helfer (`title_and_artist`-Heuristik) | GTK |

Dazu: 49 Übersetzungssprachen (`po/`), Meson-Build (nur relevant fürs Original), **keine Tests** im Repository.

### 2.2 Schichten und Datenfluss

```
GTK-UI (Templates + glib-Bindings)
   ↕ Properties/Signals (MVVM über GObject)
Modelle (SwStation, SwLibrary, SwPlayer, SwTrack, StationModel/TrackModel als gio-ListStore)
   ↕ async-channel
GstreamerBackend (playbin-ähnliche Pipeline, Bus-Messages: Tag/StateChanged/Buffering/EOS)
   ↕ HTTP/JSON (reqwest)          ↕ SQLite (diesel)
Radio-Browser-API                 Favoriten-/Bibliothek-DB
```

Wesentliche Erkenntnis: Shortwave ist **kein** „Rust-Core + dünner GTK-Shell"-Projekt. Die gesamte Domäne (Station, Bibliothek, Player, Track, Gerät) ist als **GObject-Objektgraph** mit Property-Bindings implementiert – dem GTK-MVVM-Muster folgend. Eine Wiederverwendung des Rust-Codes in einer Qt-App bedeutet zwangsläufig, die Modell- und Objektschicht neu zu schreiben (in cxx-qt: als QObject-Typen; in C++: als QObject/QAbstractListModel).

### 2.3 Feature-Inventar (verifiziert)

- **Stationssuche** gegen radio-browser.info: `/json/stations/search` (Parameter: Name, Land, Staat, Sprache, Tags, Bitrate, HTTPS-Filter, Order/Limit/Offset, hidebroken), `/json/stations/byuuid` (POST), `/json/stats`
- **Server-Auswahl:** DNS-Lookup von `all.api.radio-browser.info` → IPs mischen → Reverse-Lookup → `/json/stats`-Healthcheck (hickory-resolver)
- **Bibliothek/Favoriten:** SQLite; Radio-Browser-Sender (per UUID) + **lokale eigene Sender** (JSON-Metadaten + optionaler eigener Cover-BLOB, Favicon gecacht); Orphan-Bereinigung; Sortierung
- **Playback:** GStreamer-Pipeline, Play/Pause, Volumen/Mute, Buffering-Handling mit Pad-Probe (Pause/Resume bei Nicht-Live-Streams), Zustand Loading/Playing/Stopped, Wiederherstellung letzter Sender + Volumen
- **Track-Erkennung (ICY):** GStreamer-Tag „Title" → Dedup → `SwTrack`-Objekt; Liste „vergangene Tracks" (standardmäßig 10); `title_and_artist`-Heuristik; Track-Dialog mit Aktionen save/cancel/play
- **Aufnahme:** Zweig `queue ! audioconvert ! vorbisenc ! oggmux ! filesink` → temporäre OGG-Datei; Modi Everything/Decide/Nothing; min/max Dauer (30 s/900 s default); Speichern mit sanitisiertem Dateinamen in Zielordner; Aufnahme-Indikator
- **MPRIS** (Linux) plus SMTC (Windows) / MPNowPlaying (macOS) – das Original ist cross-platform
- **Chromecast** (cast-sender + mDNS-Discovery), Geräteauswahl-Dialog
- **Notifications** bei Trackwechsel, **Background-Playback** via XDG-Portal (ashpd), **Gadget-Modus** (kompaktes Mini-Fenster), **Karte** (libshumate) im Stationsdialog bei Geo-Daten, Cover-Rendering mit Blur-Fallback (GSK-RenderNodes + glycin), Shortcuts, i18n (49 Sprachen)

### 2.4 Auffälligkeiten mit Blick auf den Port

1. **Glycerin/glycin** (gesandboxeter GNOME-Bildloader) und **GSK-RenderNode-Blur** für Cover: in Qt durch `QImage` + `MultiEffect` (Qt ≥ 6.5) viel einfacher ersetzbar.
2. **libshumate-Karte**: nettes Detail, kein Kern-Feature. Qt-Pendant (QtLocation/OSM) oder weglassen.
3. **Buffering-Logik mit Pad-Probes** im GStreamer-Backend: der anspruchsvollste Teil des Audio-Codes – als Designvorlage sehr wertvoll, beim Port sorgfältig testen.
4. **Keine Tests**: Neubau sollte von Anfang eine Testebene bekommen (§8).
5. **Adaptivität** (Fenstergrößen, Gadget-Modus): Kirigami liefert convergentes Layout (Drawer auf Mobile, Sidebar auf Desktop) out of the box – der aufwendigste Teil von `window.rs` entfällt konzeptionell.

---

## 3. Wiederverwendbarkeit der Kern-Logik im Detail

| Bereich | Original | Übertragbar? | Qt/KDE-Äquivalent | Neuaufwand (Schätzung) |
|---|---|---|---|---|
| Radio-Browser-REST | client.rs, station_request.rs, stats.rs (~350 Z.) | **Spezifikation 1:1** (Endpunkte, Parameter, Healthcheck); Code trivial neu | `QNetworkAccessManager` + `QJsonDocument`; DNS: `QDnsLookup` (A + PTR) | ~300–400 Z. C++ |
| StationMetadata-Schema | station_metadata.rs (111 Z., ~35 Felder) | **1:1** als Feldliste/Struct | eigene POD-Structs + JSON-Mapping | ~120 Z. |
| Server-Lookup (DNS-Shuffle) | in client.rs | Logik 1:1 | `QDnsLookup` | ~80 Z. |
| Favoriten-DB | database/ (461 Z.), SQL-Migrationen | **SQL-Schema wörtlich übernehmbar**; diesel→SQL direkt | `QSqlDatabase`/`QSqlQuery` (SQLite), Migrationen als SQL-Skripte | ~150–250 Z. |
| Playback | player.rs + gstreamer_backend.rs (~1.340 Z.) | **Design 1:1**; Code mechanisch portierbar (gstreamer-rs ≙ GStreamer-C-API) | GStreamer C-API direkt (kein gstreamermm nötig); GLib-Mainloop-Integration in Qt unter Linux vorhanden | ~600–900 Z. C++ |
| ICY/Track | track.rs, track_model.rs, utils::title_and_artist (~500 Z.) | Logik 1:1 (Tag-Dedup, Historie, Heuristik) | GST-Bus-Tag-Callback → QObject + `QAbstractListModel` | ~250–350 Z. |
| Aufnahme | backend start/stop + recording_state/mode (~250 Z.) | **Pipeline-String wörtlich übernehmbar** (`queue ! audioconvert ! vorbisenc ! oggmux ! filesink`) | GStreamer-Bin + Dateiverwaltung | ~200–300 Z. |
| MPRIS | mpris.rs (281 Z.) | Interface-Mapping 1:1 | `qdbusxml2cpp`-Adaptor (Muster wie Elisa) | ~200 Z. |
| Einstellungen | settings/ (152 Z.), 14 GSettings-Keys | **Keys 1:1** | `KConfig`/`KConfigXT` | ~60 Z. |
| Cover/Cache | station_cover, texture_loader, cache (~520 Z.) | Konzept (Favicon → Cover mit Blur-Fallback, Disk-Cache) | `QImage` + `MultiEffect` in QML; Cache: eigene kleine Dateiablage oder `QNetworkDiskCache` | ~100–200 Z. |
| Chromecast | device/ (575 Z.) | optional – bewusst **weglassen oder später** | später: `KDNSSD` + eigenes CastV2 in C++ | entfällt erstmal |
| UI | src/ui (3.771) + XML (2.669) | **neu zu bauen** – aber mit klarer Vorlage | QML/Kirigami | ~2.500–3.500 Z. QML + ~800–1.200 Z. C++ |

**Fazit Wiederverwendung:** Der wertvollste „Asset" des Originals ist nicht der Rust-Code, sondern die **erprobte Domänenlogik als Spezifikation**: API-Handling inkl. Server-Failover, Buffering-Zustandsmaschine, ICY-Track-Lebenszyklus, Aufnahme-Modi, DB-Schema. Diese ist zu >90 % direkt übertragbar – egal in welcher Sprache.

---

## 4. Portierungs-Optionen

### Option (a) Rust behalten: cxx-qt + Kirigami

**Idee:** Rust-Code (API, DB, GStreamer, MPRIS) bleibt; UI wird QML/Kirigami; Brücke via cxx-qt (KDA Bs Rust↔Qt-Brücke mit QObject-/QML-Support).

- **Aufwand:** hoch. Die glib-Objektschicht (SwStation/SwLibrary/SwPlayer/SwTrack, ~2.000+ Z.) muss ohnehin zu cxx-qt-QObjects **neu** geschrieben werden; async-channel-Architektur muss auf cxx-qts Threading/Future-Modell umgestellt werden; zwei Build-Systeme (Cargo + CMake/Corrosion). Wirklich „erhalten" bleiben grob 1.500–2.000 Z. (REST, diesel, GST-Backend-Kern, cache, mpris-server).
- **Risiken:** mittel-hoch. Nischen-Stack: fast keine Kirigami-mit-Rust-Vorbilder; Debugging über FFI; cxx-qt-async noch jung; jede Qt-Funktion (Settings, Notifications, i18n, Single-Instance, Theme) braucht Ersatzlösungen, weil **KDE Frameworks keine Rust-Bindings haben** – ausgerechnet die geforderte Plasma-Integration müsste man dann Stück für Stück selbst nachbauen.
- **Wartbarkeit:** mittel-schlecht. Zwei Sprachen, zwei Toolchains, Brücke muss bei jedem Feature gepflegt werden; Community-Onboarding (KDE-Entwickler) schwierig.
- **Vorteile:** Memory-Safety im Core, bestehender Code als lebende Referenz, tokio-Ökosystem.

### Option (b) Neubau in C++/QML mit Kirigami (EMPFOHLEN)

**Idee:** Vollständiger Neubau auf Qt6/KF6; Domänenlogik wird aus dem Original als Spezifikation portiert (die zu portierende Logik ist klein, s. §3); GStreamer (C-API) beibehalten; KDE Frameworks für alles Drumherum.

- **Aufwand:** mittel. Logik-Neubau ~1.500–2.000 Z. C++ (mechanische Ports aus dem Original als Referenz nebenliegend), UI ~2.500–3.500 Z. QML. Einzelne Teile (Cover-Blur, adaptives Layout) werden **kleiner** als im Original, weil Kirigami/Qt sie mitbringt.
- **Risiken:** niedrig-mittel. Klassische Neuschreib-Risiken (ICY-Ecken, Buffering) sind durch das Original als Referenz gut gebunden; Hauptrisiko sind GStreamer-Details (s. §8). Einzige echte „Verschlechterung" gegenüber (a): kein Rust-Memory-Safety-Gewinn – pragmatisch vertretbar, da GStreamer ohnehin C ist und die Codebasis klein.
- **Wartbarkeit:** hoch. Standard-KDE-Stack (CMake/ECM, KConfigXT, KI18n, KNotifications, KDNSSD optional, invent.kde.org-CI), viele Vorbilder (Kirigami-Apps wie Tokodon, Kasts, Alligator), normales Onboarding, Upstream-Features werden bewusst portiert (wie auch bei (a)/(c)).
- **KDE-Integration:** out of the box – Breeze-Theme/Farben automatisch, Plasma-Mediasteuerelemente via MPRIS, Plasma-Notifications, KIO/Portal-FileDialoge, KStandardShortcuts.

### Option (c) Hybrid

**Idee (sinnvollste Variante):** Rust-Kern als eigenständige Bibliothek („libshortwave-core": API + DB + GStreamer) mit C-ABI, C++/QML-Shell konsumiert sie. Alternativ Rust-Backend-Prozess + D-Bus.

- **Aufwand:** hoch – wie (a) plus handgeschriebene FFI-/Lifetime-Schicht statt cxx-qt-Komfort; bei Prozess-Trennung zusätzlich IPC-/Lifecycle-Design.
- **Risiken:** mittel. Stabile Grenzschicht ist machbar, aber jede Struktur (Station, Track, Tags) braucht eine C-Repräsentation + Übersetzung.
- **Wartbarkeit:** mittel. Zwei Codebasen, aber klar getrennt. Sinnvoll **nur**, wenn Rust-Kompetenz im Team dominiert und der Kern aktiv mit Upstream synchron gehalten werden soll.
- Für eine App dieses Umfangs (~10 kLOC, davon ~2 kLOC echter Kern) steht der Grenzflächenaufwand in keinem Verhältnis zum Nutzen.

### Vergleich

| Kriterium | (a) cxx-qt | **(b) C++/QML** | (c) Hybrid-FFI |
|---|---|---|---|
| Neuschreib-Aufwand Code | ~5.000–6.500 Z. + Bridge-Infra | **~4.000–5.500 Z.** | ~5.500–7.000 Z. |
| Toolchain-Komplexität | hoch (Cargo+CMake) | **niedrig (CMake/ECM)** | hoch |
| Plasma-/KF-Integration | manuell ersatzweise | **voll** | manuell ersatzweise |
| QML-Debugging/Erfahrung nötig | Rust+Qt+cxx-qt | **C++/QML (Standard-KDE-Profil)** | beide |
| Risiko gesamt | mittel-hoch | **niedrig-mittel** | mittel |
| Wartbarkeit | niedrig-mittel | **hoch** | niedrig-mittel |

---

## 5. Empfehlung

**Option (b).** Drei Gründe:

1. **Die Statistik ist eindeutig:** Nur 15–20 % des Codes wären in (a) überhaupt als Code erhaltbar; der Rest (Modelle, UI, Bootstrap) wird in jeder Option neu geschrieben. Für die erhaltbaren Teile ist eine Neuimplementierung in C++ (~1.500–2.000 Z., mit dem Original daneben als Referenz) billiger als eine dauerhaft zu pflegende FFI-Brücke.
2. **Das Ziel ist Plasma-Integration** – KDE Frameworks existieren nur in C++. Jede Variante mit Rust-Kern muss KConfig, KNotifications, KI18n & Co. selbst ersetzen und verliert damit genau den Mehrwert, der den Port rechtfertigt.
3. **Kirigami passt strukturell besser als GTK dem Original:** Convergentes Layout (Mobile-Drawer/Desktop-Sidebar), FormCard-Settings, About-Page sind fertige Bausteine; adaptives Fenster-Gefummel und Gadget-Modus entfallen bzw. werden trivial.

GStreamer wird bewusst **nicht** durch Qt Multimedia ersetzt: ICY-Metadaten („StreamTitle") sind über GStreamer-Bus-Tags erprobt (das Original nutzt genau das); Qt Multimedias ICY-Verhalten bei Live-Streams ist dagegen nicht verlässlich spezifiziert. GStreamer-C-API ist stabil, dokumentiert und der Rust-Code des Originals ist eine 1:1-Karte davon.

---

## 6. Stufenplan für Option (b)

Aufwand je Stufe grob in Codezeilen; Kalenderwerte bewusst nur qualitativ (Faktoren s. §8). Abnahme-Kriterien sind demonstrabel testebar.

### M0 – Gerüst & Infrastruktur
- CMake + extra-cmake-modules, Kirigami-App-Template, App-ID/Name klären (§8), GPL-3.0-or-later, Metainfo, i18n-Gerüst (KI18n), CI (z. B. invent.kde.org oder eigenes GitLab-CI mit KDE-Container)
- **Abnahme:** App startet als leeres Kirigami-Fenster mit Breeze-Styling, i18n-Hook funktioniert, CI baut.
- Umfang: ~200 Z. + Infrastruktur

### M1 – Stationssuche („leeres Fenster mit Suche")
- Radio-Browser-Client: `QDnsLookup`-Server-Lookup + Healthcheck + `/json/stations/search`; `StationRequest`-Parameter 1:1 aus `station_request.rs`; StationMetadata-Struct; `QAbstractListModel` (StationModel, Sortierung wie `station_sorter.rs`)
- Such-Page: `Kirigami.ScrollablePage` + ListView mit Name/Land/Bitrate/Tags, Filterleiste (Land, Sprache, Tags), Loading/Error-Zustände
- **Abnahme:** Suche nach Name + Filter liefert echte Ergebnisse, Server-Failover funktioniert (Test: einen Server blockieren), UI thread-safe.
- Umfang: ~700–1.000 Z.

### M2 – Playback
- GStreamer-Backend (C-API): Pipeline wie im Original, Bus-Watch → Qt-Signale; Play/Pause/Stop, Volumen/Mute (persistiert via KConfig), Buffering-Zustand inkl. Pad-Probe-Logik aus `gstreamer_backend.rs`, Wiederherstellung des letzten Senders
- Player-Toolbar im Kirigami-Footer, Fehlerbehandlung (Stream down → nächster Kandidat/saubere Meldung)
- **Abnahme:** Sender spielen zuverlässig (HTTP/HTTPS, verschiedene Codecs), Buffering-Anzeige bei langsamen Streams, Volumen/letzter Sender überleben Neustart.
- Umfang: ~700–1.000 Z.

### M3 – Favoriten/Bibliothek (→ MVP erreicht)
- SQLite mit **Schema + Migrationen aus dem Original** (wörtlich übernehmbar), Library-Model, Hinzufügen/Entfernen aus Suche, lokale eigene Sender anlegen (Name + URL, optional Cover), Orphan-Bereinigung, Bibliotheks-Sortierung
- **Abnahme:** Favoriten und lokale Sender persistieren korrekt, Neustart lädt Bibliothek, keine UUID-Kollisionen, DB-Datei liegt unter `XDG_DATA_HOME`.
- Umfang: ~400–600 Z. → **MVP fertig**

### M4 – Track-Erkennung (ICY) + Plasma-Integration
- GST-Tag-Callback „Title" → Track-Objekt (Dedup wie Original), Historie der letzten N Titel, `title_and_artist`-Heuristik portieren, Track-Dialog
- **MPRIS-Adaptor** (`org.mpris.MediaPlayer2` via QDBus; Metadata inkl. Cover-Daten-URI wie im Original), Play/Pause/Volume im Plasma-Mediacenter steuerbar
- **Abnahme:** Trackwechsel erscheinen live (getestet an Sendern mit ICY), Plasma-Mediacenter zeigt Sender/Titel/Cover und steuert die Wiedergabe.
- Umfang: ~500–700 Z.

### M5 – Aufnahme
- Recording-Bin exakt wie Original (`queue ! audioconvert ! vorbisenc ! oggmux ! filesink`), Modi Everything/Decide/Nothing, min-/max-Dauer, temporäre Datei + „Speichern unter" (Zielordner via Portal/KFileWidget), Abbrechen, Aufnahme-Indikator in der UI
- **Abnahme:** Aufnahme erzeugt abspielbare OGG-Datei, min/max-Dauer greift, „Entscheiden"-Modus fragt pro Track, Abbruch räumt auf.
- Umfang: ~400–600 Z.

### M6 – Parität & Komfort
- Stationsdialog (alle Metadaten, Tags formatiert, Links, Geo-Karte optional via QtLocation), Cover-Rendering (Favicon + Blur-Fallback via MultiEffect, Disk-Cache), Desktop-Notifications bei Trackwechsel (KNotifications), Background-Abschaltung (unter Plasma unkritisch; XDG-Background-Portal nur für Flatpak-Distribution), Shortcuts, Einstellungsdialog (KirigamiAddons FormCard + KConfigXT)
- **Abnahme:** Funktionsvergleich gegen Feature-Liste §2.3 (ohne Chromecast/Karte optional) besteht.
- Umfang: ~800–1.200 Z.

### M7 – Optional/Post-Parität
- Chromecast (KDNSSD + CastV2 in C++ – eigenständig größerer Brocken), Geo-Karte, compact „Gadget"-Modus, Windows/macOS (Qt Multimedia/SMTC-Äquivalente), Flathub/Neon-Packaging, ggf. Migration der Original-Übersetzungen

---

## 7. MVP-Abgrenzung (Schritt 4)

| Stufe | Inhalt | Nutzen |
|---|---|---|
| **MVP (M0–M3)** | Suchen mit Filtern, Abspielen, Volumen, Favoriten + lokale Sender, letzter Sender | voll nutzbarer Radioplayer |
| **MVP+ (M4)** | ICY-Track-Anzeige, Track-Historie, **MPRIS/Plasma-Mediacenter** | das, was den „KDE-nativ"-Charakter sichtbar macht – hoher Nutzen, kleiner Aufwand |
| **V1.0 (M5–M6)** | Aufnahme, Track-Dialog, Stationsdetails, Cover, Notifications, Einstellungen | Feature-Parität (ohne Chromecast) |
| **Später (M7)** | Chromecast, Karte, Cross-Platform, Packaging-Breite | Nice-to-have |

Begründung: Suche + Playback + Favoriten deckt den Alltagsgebrauch ab; ICY/MPRIS liefern die Plasma-Integration als **sichtbares** Qualitätsversprechen und sind beide klein. Aufnahme ist der komplexeste Einzel-Featureblock (Zustandsmaschine, Dateiverwaltung) und profitiert davon, dass Playback/Historie schon stabil sind.

---

## 8. Risiken, offene Punkte, Aufwandsfaktoren

1. **Name & Identität:** „Shortwave" ist als Marke klar dem GNOME-Projekt zugeordnet; KDE kennt zudem schon ähnlich klingende Apps. Für den Neubau sollte ein eigener Name + eigene Reverse-DNS-ID gewählt werden (offene Entscheidung).
2. **Lizenz:** GPL-3.0-or-later beibehalten (konsistent mit Original; KF6/LGPL-kompatibel). Bei Übernahme von SQL-Schema/Logik: Urhebervermerke der übernommenen Teile fortführen. Radio-Browser-Daten stehen unter offener Lizenz mit Nennungspflicht der Community (bereits im Original so, `window.open-radio-browser-info`).
3. **Übersetzungen:** Die 49 `.po`-Sprachen sind nicht direkt recycelbar (gettext-Quellstrings ≠ neue QML-Strings). Realistisch: englisch/deutsch als Start, später über die KDE-i18n-Infrastruktur; Original-POs als Referenz für Terminologie.
4. **Keine Tests im Original:** Für den Neubau von M1 an Tests einplanen (StationRequest-Encoder, ICY-Parser-Logik, DB-Layer, MPRIS-Adaptor sind gut testbar; GST-Pipeline über Smoke-/Integrationstests).
5. **GStreamer-Risiken konzentriert in M2/M4/M5:** Buffering mit Pad-Probes, EOS vom Recording-Bin, ICY-Tag-Schwankungen zwischen Sendern. Gegenmittel: Original-Code als Referenz, gezielte Integrationstests mit problematischen Streams, early-start GStreamer-Spikes in M2.
6. **Aufwandstreufaktoren:** Qt/QML-/Kirigami-Erfahrung (größter Faktor), GStreamer-Erfahrung, wöchentlich verfügbare Zeit, ob auf invent.kde.org gehostet wird (dort gratis CI/i18n/Packaging-Hilfe). Die Kalenderangaben in §1/§6 sind bewusst grob; verlässlicher ist der Zeilen-/Stufenmaßstab.

---

## Anhang A: UI-Mapping GTK → Kirigami (Kurzreferenz)

| Original (`data/gtk/`) | Kirigami/Qt-Pendant |
|---|---|
| `window.ui` (+ adaptive Logik in `window.rs`) | `Kirigami.ApplicationWindow` + PagePool (Drawer mobil / Sidebar desktop – gratis convergent) |
| `search_page.ui`, `search_filter.ui` | `Kirigami.ScrollablePage` + `ListView` + `Kirigami.SearchField`/Filter-Chips |
| `library_page.ui` | eigene Page + `ListView` über Library-`QAbstractListModel` |
| `player_toolbar.ui`, `player_gadget.ui` | Footer-ToolBar bzw. kompakte Fenster-Variante (optional) |
| `station_row.ui`, `track_row.ui` | QML-Delegates |
| `station_dialog.ui` | `Kirigami.Page` im PageStack (inkl. optionaler Karte) |
| `track_dialog.ui` | `Kirigami.PromptDialog`/SheetOverlay |
| `add_station_dialog.ui` | KirigamiAddons-FormCard-Dialog |
| `preferences_dialog.ui` | KirigamiAddons-Settings/FormCard + KConfigXT |
| `shortcuts_dialog.ui` | Qt-Shortcuts/KStandardAction, keine eigene UI nötig |
| `about_dialog.ui` | `Kirigami.AboutPage` |
| `station_cover.ui` + GSK-Blur-Code | QML-`Image` + `MultiEffect` (Qt ≥ 6.5) |
| `menus.ui`, `style.css` | `Kirigami.Action`-Menüs; Theming kommt aus Breeze – eig. kein CSS |

## Anhang B: Ziel-Abhängigkeiten (Option b)

- Qt6 (Qml, Quick, QuickControls2, Network, DBus, Sql, Concurrent), KDE Frameworks 6: Kirigami, KI18n, KConfig, KConfigWidgets (optional), KNotifications, KDBusAddons, KCoreAddons, KGuiAddons; optional KDNSSD (M7), KIO/KFileMetaData nicht nötig
- GStreamer ≥ 1.16 (plugins-base, -bad für某些 Elemente, good), `gstreamer-audio`
- systemd-/DBUS-seitig nichts Spezielles; MPRIS-XML via `qdbusxml2cpp`

## Anhang C: Messmethodik

- Tarball von HEAD (kein git im System); `find`/`wc`-Vermessung von Rust, `.ui`, Schema-Dateien; grep-basierte Koppelnungsmessung (GTK/glib/glycin-Imports je Modul); vollständige Lektüre von client.rs, station_request.rs, station_metadata.rs, database/*, track.rs, settings/*, main.rs; strukturierte Lektüre (Signatur-/Signal-Scans) von player.rs, gstreamer_backend.rs, app.rs, mpris.rs, station_cover.rs.
- Speicher: 375 GB frei; Arbeitsordner aktuell 3,4 MB (Quellreferenz) + dieses Dokument.

---

## Addendum (21.12.2026, Nacht-Autopilot): Umsetzung

- **Name final entschieden (Nutzer):** „Longwave", App-ID `org.kde.longwave`.
  Damit ist der offene Punkt „Name & Identität" (§8.1) und „Hosting" (§8.6:
  vorerst lokal, kein Remote) aus §8 der Analyse abgeschlossen.
- Diese Analyse bleibt das maßgebliche Dokument; der Umsetzungsfortschritt
  (M0–M3) wird in `STATUS.md` protokolliert, Einzelentscheidungen in
  `ENTSCHEIDUNGEN.md`.
- Umsetzungsvariante: Option (b) – C++/QML/Kirigami, GStreamer via C-API,
  KDE Frameworks (KConfig, KI18n, KCoreAddons), siehe §5/§6.
