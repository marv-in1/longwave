# STATUS.md – Longwave Nacht-Autopilot

**Projekt:** Longwave – KDE-nativer Internet-Radio-Player (Kirigami/QML, GStreamer),
Hommage an GNOME Shortwave · **App-ID:** `org.kde.longwave` · **Lizenz:** GPL-3.0-or-later
**Nacht-Autopilot:** 21./22.12.2026 · Regeln: alles lokal, kein Push/Remote, keine Rückfragen,
Meilenstein-Commits, df-Prüfung vor Builds/Downloads.

## Kurzfassung für den Morgen
- **M0–M4 abgeschlossen UND die drei gemeldeten Bugs behoben** (BUG 1 Favoriten-Anzeige,
  BUG 2 abgeschnittener Mini-Player, BUG 3 fehlende Steuerung – Commits 97f0b8c, 4d815b8,
  0534c8c). Alle drei Fixes in lwuitest gegenseitig verifiziert (exit 0), lwprobe exit 0,
  App offscreen stabil.
- Ursache für BUG 2+3 war EIN Defekt: Kirigami verschiebt bei nicht-modalem GlobalDrawer den
  Footer um die Drawer-Breite nach links aus dem Fenster – Play/Pause, Text und Slider lagen
  unsichtbar außerhalb. Fix: `pageStack.leftSidebar: globalDrawer` (Kirigami-Sidebar-Muster).
- Neu: **lwuitest** – headloser UI-Smoke-Test (echte QML-Dateien + echte Backends offscreen),
  deckt die QML-Schicht ab, in der alle drei Bugs lagen; klickt Steuer-Elemente headless durch.
- **Für dich morgens:** Checkliste „Bugfix-Tag" unten – Favorit anlegen → erscheint in der
  Bibliothek; Mini-Player komplett sichtbar mit Play/Pause, Stop, Volume; Seiten über die
  Sidebar wechseln.
- Build: Qt 6.12/KF6 6.33 (Repo-Kandidaten), Runtime über lokalen Sysroot (`longwave/run.sh`),
  bis zum nächsten System-Update (Details D-005/D-016).
- Root-freie Toolchain komplett: gcc 13.3, cmake 3.30, ninja, git, gdb, Gettext – alles im
  Projektordner, **null Systemänderungen, null root**.

## Umgebung & Voraussetzungen
- KDE neon (Ubuntu 24.04 Basis), 12 Kerne, 375 GB frei (vor jedem Build/Download geprüft: 13 % belegt, 2 % Inodes)
- **Kein sudo ohne Passwort, keine Compiler vorinstalliert** → root-freier Bootstrap (D-002):
  151+ Pakete via `apt-get download` (ohne root) geladen, nach `.bootstrap/sysroot/` entpackt (~1,2 GB mit Qt-6.12-Runtime, .debs separat löschbar).
- System-Runtime: Qt 6.11.1, KF6/Kirigami 6.31, qqc2-desktop-style 6.31, GStreamer 1.24 (base/good/ugly/libav)
- Build-gegen: Qt 6.12.0, KF6 6.33, ECM 6.33 (= aktuelle Installationskandidaten der eigenen Neon-Repos; s. D-005-Revision)

## Systempakete via apt installiert
**KEINE.** Komplett ohne root gelaufen: nur Benutzer-Downloads (.debs) + Entpacken in den
Projektordner (`dpkg-deb -x`). Keine systemweiten Änderungen.

## Meilensteine
| M | Ziel | Status | Test |
|---|---|---|---|
| M0 | Gerüst (CMake/ECM, Kirigami-Fenster, App-ID) | ✅ fertig | cmake+ninja baut; offscreen 8 s, rootObjects=1, 0 QML-Fehler (exit 124) |
| M1 | Stationssuche (radio-browser, Failover, Filter) | ✅ fertig | lwprobe live: Server de1 via DNS, 150 Treffer, exit 0; UI offscreen 12 s stabil (exit 124), nur bekannte OverlaySheet-Binding-Loop-Warnung |
| M2 | Playback (GStreamer, Buffering, Volumen, Restore) | ✅ fertig | lwprobe live mit fakesink: loading→playing, echter ICY-Titel aus dem Stream, Stop sauber (exit 0); UI offscreen 12 s stabil |
| M3 | Favoriten + lokale Sender (SQLite wie Original) | ✅ fertig | lwprobe live: CRUD ok (Favorit, lokaler Sender, Entfernen), Schema user_version=4 mit Spalten wie im Original; UI offscreen 12 s stabil |
| M4/1 | ICY-Track im Player-Modell (Track-Gadget, Artist-Heuristik) | ✅ fertig | lwprobe live: ICY-Titel „СПЛИН - БОГ УСТАЛ НАС ЛЮБИТЬ" → Track, Artist==Sendername ok, Ende-Handling ok; UI offscreen ok |
| M4/2 | Track-Historie persistiert + „Zuletzt gespielt"-UI | ✅ fertig | lwprobe live: Track (43 s) in history.db, clear() ok, exit 0; UI offscreen ok |
| M4/3 | MPRIS2 für Plasma-Mediensteuerung (DBus, D-027) | ✅ fertig | lwprobe live: D-Bus-Round-Trip Playing→Paused→Playing→Stopped, Metadata (Titel/Artist/URL/trackid), Volume Get/Set, exit 0; externe gdbus-Introspektion der laufenden App: beide Interfaces komplett; UI offscreen ok |
| M4/4 | Gesamtverifikation M4 + Abschlussdoku | ✅ fertig | Finale lwprobe exit 0 (played/library/track/history/mpris alles true, ICY-Track 35 s in Historie), offscreen 12 s stabil (nur bekannte OverlaySheet-Warnung) |

## Debug-Protokoll (chronologisch)
1. git/cmake/g++ fehlten; sudo passwortgeschützt → root-freier Bootstrap via
   `apt-get download` + `dpkg-deb -x` (D-002).
2. `apt-get download` schlug fehl: LD_LIBRARY_PATH des Vibe-Bundles ließ apt die falsche
   libstdc++ laden → LD_LIBRARY_PATH übersteuern.
3. `apt-cache` starb still unter demselben Problem → Verfügbarkeitsprüfung war wertlos;
   im Bootstrap korrigiert.
4. Falsche neon-Paketnamen (D-003): `libkf6i18n-dev`/`libkf6coreaddons-dev`/`libkf6config-dev`
   statt `kf6-*-dev`; `qt6-quickcontrols2-dev` existiert nicht (Header in qt6-declarative-dev).
5. cmake/pkg-config starteten nicht: ihre Laufzeit-Libs (librhash/libpkgconf) fehlten
   systemweit → LD_LIBRARY_PATH zeigt jetzt auf Sysroot-Libs (enthält nur nicht-installierte Pakete).
6. gmake bricht am **Leerzeichen** im Projektpfad (`shortwave qt`) → **Ninja-Generator** (D-014).
7. ECM `KDEInstallDirs`→qtpaths: Wrapper-Skript `x86_64-linux-gnu-qtpaths6` ruft fest
   `/usr/lib/qt6/bin/qtpaths6` (systemweit nicht vorhanden) → alle Qt-Tool-Wrapper im
   Sysroot auf Sysroot-Pfade umgeschrieben (D-015); Qt-6.12-Runtime in den Sysroot gelegt,
   weil die 6.12-Tools Symbolversion Qt_6.12 brauchen.
8. KF6-Dev 6.33 verlangt KF6-Runtime-Libs 6.33 (Imported-Target-Check) → kf6-kirigami/
   kf6-ki18n/kf6-kcoreaddons/kf6-kconfig (Runtime, 6.33) mit in den Sysroot.
9. KF6I18n verlangt Gettext (msgfmt/msgmerge) → gettext-Paket in den Sysroot.
10. **Qt-Symbolversioning:** gegen 6.12-Header kompilierter Code referenziert `Qt_6.12` –
    die 6.11.1-System-Runtime kann das nicht liefern; alte 6.11.1-Dev-Builds hat Neon aus
    dem Pool entfernt (404). **Entscheidung D-005-Revision:** gegen den aktuellen
    Repo-Kandidaten (6.12/6.33) bauen; Runtime via Sysroot/Wrapper; nach dem nächsten
    System-Update läuft die App nativ.
11. App-Abort per coredump+gdb diagnostiziert (gdb via apt-get download): 6.12-App verlangt
    auch 6.12-**Platform-Plugins** → `run.sh` setzt QT_PLUGIN_PATH auf Sysroot-Plugins (D-016).
12. QML lud nicht: qt_add_qml_module hängt die URI unter den RESOURCE_PREFIX →
    `engine.loadFromModule("org.kde.longwave", "Main")` statt festem qrc-Pfad (D-017).
13. `Kirigami.PlaceholderMessage` hat `explanation`, nicht `subtitle`.
14. M1: `//` statt `#` im CMake-Kopf (Parse-Error); QML-Ternary mit Objektliteral ist
    ungültig (→ Action mit visible-Bindung); C++-Präzedenzfehler bei `<<` + Ternary.
15. M1: `qt_add_qml_module` registriert nur QML-Dateien auf Modulebene als Typen –
    Unterordner wären eigene Sub-Module → QML flach in `qml/` gelegt (D-019).
16. M1: `Timer` liegt in QtQuick, nicht QtQuick.Controls (QQC2.Timer gab „not a type").
17. M2: Neon nennt das KF6Config-Ziel KF6::ConfigCore (nicht KF6::KConfigCore); KSharedConfigPtr
    braucht <KSharedConfig>. GStreamer-Anbindung ohne pkg-config (Leerzeichen-Problem, D-020).
18. M2: Link-Fehler-Originale: die Libs heißen libgstaudio/libgstbase – `-lgstreamer-audio-1.0`
    existiert nicht; die Runtime-Lib libgstaudio-1.0.so.0 lag systemweit vor, nur das Dev-Symlink
    fehlte → Runtime-Paket mit in den Sysroot gelegt.
19. M3: „Driver not loaded" beim SQLite-Test – QSQLITE-Plugin muss (wie die Platform-Plugins)
    aus dem 6.12-Sysroot kommen → QT_PLUGIN_PATH auch im lwprobe-Test (D-023).
20. M3: Migrationen liefen scheinbar erfolgreich, aber user_version blieb 0 und das Schema
    stand auf M1 – QSqlQuery::exec() führt nur das ERSTE Statement aus. Runner splittet jetzt
    an „;" (D-022). Danach: Schema exakt wie Original, CRUD-Test grün.

## Offene Punkte für den Morgen
- **System-Update einspielen** (bringt Qt 6.12/KF6 6.33): danach läuft `build/bin/longwave`
  nativ ohne `run.sh`. Alternativ einmalig `sudo apt install qt6-base-dev qt6-declarative-dev
  extra-cmake-modules kf6-kirigami-dev libkf6i18n-dev libkf6coreaddons-dev libkf6config-dev
  libgstreamer1.0-dev cmake ninja-build git gcc g++ make gettext` und nativ bauen.
- GUI-Test in der echten Plasma-Session (Autopilot konnte nur offscreen testen).

## Manuelle Prüfpunkte für den Morgen (M3)
- Bibliothek-Seite öffnen (Drawer/Sidebar): Stern in der Suche setzt/entfernt Favoriten,
  Bibliothek listet sie; lokalen Sender per „Station hinzufügen" (Name + URL) anlegen, abspielen.
- App neu starten: letzter Sender + Volumen sind wiederhergestellt (ohne Autoplay).
- Wiedergabe einmal MIT pulsesink (Standard) im Testlauf hören.

## Manuelle Prüfpunkte für den Morgen (M1)
- In der Plasma-Session: App starten (`longwave/run.sh`), Suche „rock" tippen → Liste füllt sich.
- Filter-Sheet öffnen: Land/Sprache/Tag eintragen → „Anwenden" → gefilterte Ergebnisse.
- Offline-Verhalten: Netz trennen → Fehlermeldung + Retry-Button; wieder online → Retry verbindet.
- (Bekannt, unkritisch: eine OverlaySheet-„Binding loop"-Warnung beim Start – Kirigami-Offscreen-Quirk.)
- `.bootstrap/debs/` wurde im Nachtabschluss bereits GELÖSCHT (~330 MB; bei Bedarf mit
  `.bootstrap/bootstrap.sh` reproduzierbar, lädt nur Fehlendes nach).

## Bugfix-Tag (23.12.2026): BUG 1–3
1. **BUG 1 Favoriten:** ✅ Ursache: LibraryPage band `model: library.model` – LibraryModel hat
   keine model-Property (RadioBrowserClient schon), Binding war undefined, Liste blieb immer
   leer, obwohl SQLite korrekt speicherte (lwprobe war grün). Fix: `model: library` (das
   Modell selbst, kanonisches Qt-Muster). Neu: **lwuitest** – headloser UI-Smoke-Test, lädt echte
   QML-Dateien mit echten Backends offscreen und prüft die QML-Schicht, die lwprobe nicht sieht
   (dort lagen alle drei Bugs). Commit 97f0b8c.
2. **BUG 2 Mini-Player abgeschnitten:** ✅ Ursache: Kirigami schiebt bei nicht-modalem
   GlobalDrawer den contentItem um die Drawer-Breite nach rechts und verschiebt den Footer per
   `Binding { footer.x = -contentItem.x }` um dieselbe Breite nach LINKS aus dem Fenster
   (gemessen: x=-147 – Play-Knopf und Textspalte hingen außerhalb; „keine Steuerung" = BUG 3
   war derselbe Defekt). Fix: `pageStack.leftSidebar: globalDrawer` – der Drawer wird wie von
   Kirigami vorgesehen in den PageRow als Desktop-Sidebar integriert, contentItem-Margin wird 0,
   Footer liegt komplett sichtbar unten (lwuitest: pos 0/627, komplett im Fenster, Text rendert
   im Window-Grab). Regression: lwprobe exit 0, offscreen 12 s stabil.
3. **BUG 3 Steuerung:** ✅ Play/Pause (echte Pipeline PAUSED/PLAYING über togglePlayPause,
   intent-getrieben nach D-027), Volume-Slider und Sender-Anzeige existierten bereits –
   sie waren nur wegen BUG 2 außerhalb des Fensters unsichtbar. **Neu:** Stop-Knopf
   (Pipeline NULL, Station bleibt für Play geparkt), alle Steuer-Elemente mit objectName,
   Tooltip und zugänglichem Text; Fehler-Label mit Maximalbreite. lwuitest klickt headless:
   Play/Pause-Knopf → playing true, Stop-Klick → Stopp (Station geparkt), Slider →
   player.volume 0.50, Mute-Knopf → toggelt; alles grün (exit 0). Regression: lwprobe
   exit 0, offscreen 12 s stabil.

**Gesamtverifikation (finaler Stand):** lwuitest exit 0 – BUG 1 (Favorit erscheint in der
Liste), BUG 2 (Bar bei 0/627 komplett im Fenster, Text rendert im Grab) und BUG 3
(Play/Pause schaltet um, Stop, Volume, Mute, Sender-Anzeige) gegenseitig in einem Lauf;
lwprobe exit 0 (Suche, Wiedergabe, Track, Bibliothek, Historie, MPRIS); App offscreen
12 s stabil, keine neuen QML-Warnungen.

## i18n / Deutsche Übersetzung (Abschlussphase)
Einrichtung nach KDE-Standard (KI18n + ECM-Workflow):
- **Extraktion:** `longwave/Messages.sh` (xgettext, Scripty-kompatibel) – C++ über
  `--language=C++` mit den KI18n-Schlüsselwörtern (i18n/i18nc/i18np/i18ncp), QML über
  `--language=JavaScript`. Lokal: `podir=po ./Messages.sh`.
- **Struktur:** `longwave/po/<sprache>/longwave.po` + Template `po/longwave.pot`.
  `ki18n_install(po)` in CMakeLists kompiliert jede Sprache per msgfmt nach
  `build/locale/<lang>/LC_MESSAGES/longwave.mo` und installiert nach `share/locale`.
  Neue Sprache = nur eine neue po-Datei ergänzen, keine Code-Änderung.
- **Strings:** alle sichtbaren Strings sind markiert – QML nutzt bereits i18n() seit M0,
  C++-Fehlermeldungen (Player/Bibliothek/Suche) jetzt i18n(), KAboutData ebenfalls.
  Kontext (i18nc) für die mehrdeutige Seitenüberschrift „Library" (→ „Mediathek"),
  Pluralform (i18np) für die Sender-Stimmen („%1 vote/%1 votes" → „%1 Stimme/%1 Stimmen").
  Bewusst unübersetzt: der URL-Platzhalter (identisch in allen Sprachen).
- **Verifikation (lwuitest, offscreen):** Lauf mit LANG=de_DE.UTF-8 + Katalog in
  XDG_DATA_HOME → 111 Textwerte gedumpt, KEIN englischer App-String (keine Mischzustände);
  Pluralregel de n!=1 („5 Stimmen/1 Stimme"), en „5 votes/1 vote"; C++-Fehlermeldung
  deutsch („Ungültiger Sender: Name und http(s)-URL sind erforderlich"). Lauf mit
  LANG=en_US.UTF-8 → komplette englische Baseline. Beide Läufe exit 0.
- **Hinweis:** Framework-Strings (Kirigami „Quit"/„Search…", Qt „Copy") kommen aus den
  eigenen KI18n-Katalogen des Frameworks (Sprachpakete des Systems), nicht aus der App.

## Manuelle Prüfpunkte für den Morgen (Bugfix-Tag)
- **BUG 1:** Station suchen → Stern klicken → Bibliothek-Seite (Sidebar) zeigt sie; Stern
  zurücknehmen → verschwindet; App-Neustart: Favorit+geparkter Sender überleben (SQLite).
- **BUG 2:** Mini-Player unten komplett sichtbar: Play/Pause- und Stop-Knopf links, Titel/
  Sender-Text lesbar, Lautsprecher + Volume-Slider rechts. Sidebar (Suche/Bibliothek/
  Zuletzt gespielt) links daneben.
- **BUG 3:** Sender abspielen → Pause-Button pausiert wirklich (Icon springt auf Play, Stream
  verstummt), Play setzt fort; Stop parkt den Sender (Play-Button im leeren Player startet
  neu); Volume-Slider regelt hörbar; Mute schaltet stumm.

## M4 (Vortag): Abnahmekriterien je Teilschritt
1. **M4/1 ICY-Track:** ✅ Build + lwprobe live grün (Track mit Titel+startedAt, Artist=Sendername,
   Ende bei Stopp) + offscreen-Reggression ok. Manuell morgens: PlayerBar zeigt Songtitel + Sender.
2. **M4/2 Historie:** ✅ erfüllt (lwprobe: Eintrag mit Titel/Sender/Dauer in history.db,
   clear() grün). Manuell morgens: Seite „Zuletzt gespielt" über die Sidebar öffnen, Einträge
   nach Songwechseln prüfen, App-Neustart zeigt persistierte Einträge.
3. **M4/3 MPRIS:** ✅ erfüllt (lwprobe: Service org.mpris.MediaPlayer2.org.kde.longwave registriert,
   PlaybackStatus im Round-Trip Playing/Paused/Playing/Stopped, PlayPause/Pause-Aufrufe über den Bus
   steuern die Pipeline wirklich, Metadata mit Titel+Artist+URL+trackid, Volume Get/Set landet im
   Player, mpris=true, exit 0; zusätzlich gdbus von außen gegen die laufende App: Identity,
   CanRaise, CanPlay, Introspektion beider Interfaces). Manuell morgens: Plasmusic-Widget zeigt
   Titel/Sender, Play/Pause steuert Longwave.
4. **M4/4 Gesamtverifikation:** ✅ erfüllt (lwprobe exit 0: played/library/track/history/mpris
   alles true – ICY-Track „NASTJA - ВЕТЕР" (35 s) in der Historie; offscreen 12 s stabil, nur die
   bekannte OverlaySheet-Binding-Loop-Warnung; gdbus-Introspektion der laufenden App ok).

## Manuelle Prüfpunkte für den Morgen (M4)
- **Plasma-Medienwidget/Plasmusic:** Sender in Longwave abspielen (echte pulsesink-Wiedergabe),
  nach dem ersten Songwechsel zeigt das Widget Titel + Sender als Artist; Play/Pause im Widget
  steuert die App, Stop parkt den Sender (Play startet ihn wieder), Volumen-Slider des Widgets
  regelt Longwave.
- **Pause-Verhalten:** Pause-Button in der PlayerBar – Icon bleibt jetzt auf „Play" stehen
  (Fix D-027), Pause aus dem Widget genauso.
- **Seite „Zuletzt gespielt"** (Drawer): Einträge mit Titel, Sender, Uhrzeit und Dauer; nach
  App-Neustart noch da; „Leeren" entfernt alles; Limit 100 konfigurierbar (history-max-entries).

## Laufende Log-Einträge
- 20:06 Umgebung geprüft (df ok; git/cmake/sudo-nicht-nutzbar)
- 20:25–20:40 Root-freier Bootstrap erstellt + debuggt; Doku angelegt; ANALYSE.md umbenannt
- 20:40–20:55 M0: ECM-/qtpaths-/Wrapper-/Gettext-Probleme gelöst, Ninja-Generator, QuickControls2-Link
- 20:55–21:05 Qt-Symbolversions-/Plugin-Thematik via coredump+gdb geklärt, run.sh-Wrapper,
  loadFromModule; **M0-Starttest bestanden** (exit 124, 0 QML-Fehler)
- 21:05–21:15 M1: Kern + UI gebaut, live getestet (150 Treffer), committed
- 21:15–21:40 M2: GstPlayer portiert, fakesink-Playtest live grün (ICY-Titel!), committed
- 21:40–21:59 M3: LibraryDb (Original-Migrationen, Statement-Split-Fix), CRUD live grün, committed
- 22:00 Nachtabschluss: .debs + .testhome entfernt, Doku finalisiert.
- M4-Tag: 1) Track-Gadget + Player-Anbindung gebaut; live: ICY-Track angenommen, Heuristik grün.
  Commit feat(M4/1).
- M4-Tag: 2) TrackHistoryModel (history.db, Dedup, 2-s-Flackerfilter, clear) + HistoryPage
  („Zuletzt gespielt", Drawer-Eintrag); live: Track mit 43 s in der DB, exit 0.
- M4-Tag: 3) MPRIS-Modul (Adaptoren, PropertiesChanged, Raise-Callback); dabei latenten M3-Bug
  gefunden: Nutzer-Pause wurde via Pipeline-Meldung (PAUSED→playing=true) unsichtbar zurückgesetzt
  → Zustandssteuerung auf Nutzer-Intention umgestellt (D-027); Resume-Race in lwprobe aufgelöst.
  Live: D-Bus-Round-Trip komplett grün, exit 0; gdbus-Introspektion der laufenden App ok.
  Commit feat(M4/3).
- M4-Tag: 4) Finale Verifikation: lwprobe exit 0 (alle 5 Assertionen), offscreen 12 s stabil,
  Doku finalisiert (Kurzfassung, M4-Checkliste), Testreste aufgeräumt.
  **Ergebnis: M0–M4 vollständig. ICY-Track-Erkennung, persistierte Historie und MPRIS2 live
  verifiziert – die Plasma-Mediensteuerung kann Longwave fernsteuern.**
  **Ergebnis: M0–M3 vollständig, 5 Commits, App compilierbar + startbar + Kern live getestet.**
- Bugfix-Tag: 1) BUG 1 Favoriten: library.model-Binding war undefined (Liste immer leer),
  Fix „model: library"; lwuitest (headloser QML-Smoke-Test) neu gebaut, BUG-1-Assertion grün.
  Commit fix(ui) 97f0b8c.
- Bugfix-Tag: 2) BUG 2 Mini-Player: Kirigami verschiebt Footer bei nicht-modalem GlobalDrawer
  um Drawer-Breite nach links (x=-147 gemessen, Buttons/Text außerhalb); Fix
  pageStack.leftSidebar. lwuitest-Assertion (Bar komplett im Fenster + Text rendert) grün,
  lwprobe exit 0, offscreen stabil.
- Bugfix-Tag: 3) BUG 3 Steuerung: Play/Pause+Volume+Anzeige waren durch BUG 2 unsichtbar;
  neu: Stop-Knopf, objectNames/Tooltips fuer alle Steuer-Elemente. lwuitest klickt headless
  durch (Play/Pause/Stop/Slider/Mute), lwprobe exit 0, offscreen stabil.
- Bugfix-Tag: 4) Gesamtverifikation auf dem finalen Stand: lwuitest exit 0 (BUG 1+2+3
  gegenseitig in einem Lauf: Favorit in der Liste, Bar komplett im Fenster mit Text,
  Play/Pause/Stop/Volume/Mute verdrahtet), lwprobe exit 0, offscreen 12 s stabil.
  Pause wie befohlen.
- Abschluss-Tag: AUFGABE 1 i18n: KI18n-Standard-Workflow eingerichtet (Messages.sh, po/<lang>/longwave.po,
  ki18n_install), alle C++-Meldungen i18n(), i18nc-Kontext fuer "Library", i18np-Pluralform fuer
  Stimmen; komplette deutsche Uebersetzung (52 Strings, 1 bewusster URL-Fallback). Verifiziert:
  de-Lauf komplett deutsch ohne Mischzustaende, en-Lauf komplett englisch, Pluralregel ok,
  lwprobe exit 0, offscreen stabil.

## Veröffentlichung GitHub (Abschlussphase)
- **Remote:** `origin` → https://github.com/marv-in1/longwave (Repo bestand bereits mit
  Initial-Commit/LICENSE).
- **Push:** über die GitHub-Anbindung (App-Connector) als Release-Commit `caec1d7` auf `main`:
  alle 47 getrackten Dateien (267 KB) – App (longwave/, inkl. po/de), Doku (ANALYSE/STATUS/
  ENTSCHEIDUNGEN/CHANGELOG/README/LICENSE), Bootstrap-Skripte, .gitignore. Keine Build-Ordner,
  keine Sysroot-/Deb-Reste, keine lokalen Pfade (env.sh pfadunabhängig, ENTSCHEIDUNGEN bereinigt).
- **Remote-Verifikation:** Root-Listing (9 Einträge), Commit-Liste (v0.1.0-Commit auf Initial),
  README.md und po/de/longwave.po inhaltlich abgerufen und geprüft – alles sauber draußen.
- **Tag v0.1.0:** lokal als annotated tag auf dem Release-Commit gesetzt. Die Connector-API kann
  keine Git-Tags/Refs anlegen – auf GitHub fehlt daher der Tag-Ref bis zum Nachziehen:
  `git push origin main v0.1.0` (sobald ein Credential existiert) oder „Create release" in der
  GitHub-UI auf dem Commit caec1d7.
- **Bekannte Lücken:** Remote enthält die Milestone-Historie nur als CHANGELOG (ein
  Release-Commit statt der 74 lokalen Commits); `Messages.sh` verliert per API-Push das
  Exec-Bit (ggf. `chmod +x` nach Clone). Lokale Commits tragen den Autor
  „Longwave Night-Autopilot <autopilot@longwave.invalid>".

## Release-Pakete v0.1.0 (Abschlussphase, 23.12.2026)
Ziel: je Architektur (x86-64, ARM64) ein DEB und ein AppImage, lokal unter `releases/`.
Wichtigster Fix vorab: das QML-Modul lag unter einem Ressourcen-Präfix außerhalb des
Standard-Suchpfads (`/org/kde/longwave`) und war NUR dank der qt.conf des Build-Ordners
auffindbar – installierte Pakete wären kaputt gewesen. Jetzt Standard-Präfix `/qt/qml`,
die installierte App läuft überall ohne qt.conf (Standalone-Test grün).

### x86-64 (nativ, KDE neon / Qt 6.12 – das System-Update ist eingespielt)
- **DEB** (`releases/longwave_0.1.0_amd64.deb`, 230 KB): CPack/DEB mit
  `CPACK_DEBIAN_PACKAGE_SHLIBDEPS` (Auflösung über dpkg-shlibdeps auf die Neon-Runtime-Pakete:
  qt6-base >= 6.12.0, qt6-declarative, kf6-kconfig/kcoreaddons/ki18n, libgstreamer-1.0-0,
  libgstreamer-plugins-base1.0-0, libc6 …) plus explizite QML-Modul-/Style-Pakete
  (qml6-module-qtquick*, kf6-kirigami, kf6-qqc2-desktop-style), Recommends:
  gstreamer1.0-plugins-good (HTTP/ICY) + gstreamer1.0-libav (Decoder).
  Inhalt: /usr/bin/longwave, desktop, metainfo, hicolor-Icon, de-Locale.
  Verifikation: `dpkg-deb -I` (Metadaten korrekt), `apt-get install -s` **löst sauber auf,
  installiert 1 neu, 0 fehlende Abhängigkeiten** (root-frei maximal prüfbar; echtes
  `apt install` braucht root – auf diesem System ist jedes Depends-Paket bereits vorhanden),
  Extraktion (`dpkg-deb -x`) + Start offscreen 12 s stabil, keine neuen Warnungen.
- **AppImage** (`releases/Longwave-0.1.0-x86_64.AppImage`, 76 MB): linuxdeploy +
  linuxdeploy-plugin-qt + appimagetool (offizielle Continuous-Builds, in `.tools/` geladen,
  läuft mit APPIMAGE_EXTRACT_AND_RUN ohne FUSE). AppDir via `cmake --install` (+ QML-Quellen
  für den Import-Scan des Qt-Plugins). Gebündelt: Qt-6.12-Bibliotheken + Plugins + QML-Module
  inkl. org.kde.kirigami, KF6-Libs, GStreamer-Kernlibs; die GStreamer-Plugins (dlopen) kommen
  vom Zielsystem (gleiche 1.24-Version, dokumentierte Laufzeit-Voraussetzung).
  Verifikation: AppImage startet (APPIMAGE_EXTRACT_AND_RUN, offscreen 12 s stabil, 0 Fehler).

## Mobile/Tablet-Support – konvergente UI (v0.3.0, 01.01.2027)

- **Adaptives Drawer-Verhalten** (Main.qml): `wideLayout` (>= 600 dp) steuert
  `pageStack.leftSidebar` (Desktop/Tablet: Sidebar im PageRow, BUG-2-sicher)
  versus `globalDrawer.modal` (Handy: modaler Overlay + Hamburger-Menü).
  Qt-Quick-Breiten sind dp; Schwellwert 600 dp: Handy ~360-500 dp,
  Tablet/Desktop ab ~600 dp.
- **PlayerBar** (PlayerBar.qml): Lautstärkeslider nur bei >= 600 dp sichtbar
  (auf dem Handy bleibt Platz für Sendername/Titel; Mute bleibt erreichbar).
- **NowPlayingPage** war bereits adaptiv (Math.min-Spalte) – im mobilen
  Test verifiziert (Knöpfe rendern bei 380 dp).
- **lwuitest** um mobiles Szenario erweitert: Fenster auf 380x640 verkleinert,
  prüft DrawerModal, SliderVersteckt, PlayerBar im Fenster, NP-Knöpfe;
  Desktop-Phase (1000x675) bleibt unverändert grün (kein Regression).
- Version 0.2.0 -> 0.3.0. Hinweis fürs Packaging: Mobile-Geräte (Phosh,
  Ubuntu Touch o. ä.) nutzen die vorhandenen DEB/AppImage; ein Flatpak
  wäre der distrounabhängige Weg (bei Bedarf als eigener Schritt).

## Feature „Jetzt läuft“ (v0.2.0, 22.12.2026)

Neuer Sidebar-Tab unterhalb „Zuletzt gespielt“, per lwuitest-Szenario komplett
verifiziert (de + en, exit 0, BUG 1–3 ohne Regression):

- **Aktueller Track**: Titel/„Interpret“ aus den ICY-Stream-Metadaten
  (gleiche GStreamer-`tag`-Signal-Quelle wie Mini-Player/MPRIS, Dedup bleibt).
- **Sender-Info**: Favicon (remote via QML-Image, gerundet, mit Radio-Fallback-
  Icon bei fehlendem/fehlerhaftem Logo) + Sendername + Wiedergabezustand.
- **Session-Historie**: `TrackHistoryModel::sessionTracks` (neue Property,
  NOTIFY-aktualisiert) – die letzten drei BEENDETEN Tracks dieser App-Sitzung,
  neueste zuerst; der laufende Track erscheint oben, nicht doppelt. Cap 3,
  Einträge vor App-Start werden gefiltert (auch bei wiederverwendeter DB).
- **Steuerung**: Play/Pause/Stop als explizite Intents (`player.play()/pause()`,
  kein Toggle), Enable-Zustände pro Knopf (gestoppt: nur Play; läuft: Pause/Stop;
  pausiert: Play/Stop).
- **Platzhalter statt Fehler**, wenn ein Sender keine Metadaten liefert.
- **i18n**: 13 neue/bereinigte Strings, de.po vollständig übersetzt
  (u. a. „Jetzt läuft“, „Aktueller Track“, „Zuletzt in dieser Sitzung“);
  65 übersetzt, 0 fuzzy, 1 bewusst unübersetzt (URL-Platzhalter).
- **Gefundener und gefixter Player-Bug**: `stop()` aus PAUSED heraus löste
  kein `stateChanged` aus (playing war schon false) → QML-`paused`-Bindings und
  MPRIS blieben auf „Paused“ stehen. Fix: explizites `Q_EMIT stateChanged()`
  bei `wasPaused`.
- Version auf 0.2.0 gehoben (project + CPACK), CHANGELOG ergänzt.

Verifikation: lwuitest neu um „NP“-Szenario erweitert (Elemente, Platzhalter,
Knopf-Zustandsübergänge Play→Pause→Stop, Session-Cap „4 injizierte Tracks →
genau 3 Zeilen, neueste zuerst“); de-Lauf über Staging-Install komplett
deutsch. Gelernt fürs Testwerkzeug: Repeater-Delegates hängen nur visuell
am Layout – Erreichbarkeit über `childItems()`, nicht `findChildren`.

### ARM64 – PAUSIERT (2026-12-22, auf Wunsch; Ziel bleibt longwave_0.1.0_arm64.deb + Longwave-0.1.0-aarch64.AppImage)

**Fertig aufgebaut (Wiederaufnahme ohne Neuaufbau möglich, alles lokal vorhanden):**
- Rootfs `.arm64-root/` (Ubuntu 26.04 „resolute" arm64): 947 debs hostseitig
  extrahiert (`dpkg-deb -x`), Versionskonflikte (linux-libc-dev, bubblewrap)
  deterministisch gelöst, ldconfig gelaufen.
- Synthetische dpkg-DB generiert (`.apt-arm64/dpkg-db-gen.sh`): status +
  info/*.list + *.shlibs für 766 Pakete, `dpkg --audit` leer;
  `dpkg-shlibdeps` im Gast end-to-end verifiziert (korrekte Deps inkl.
  Versionsbeschränkungen, Test an /usr/bin/cmake).
- proot 5.4.0 in `.tools-proot/` geladen. **Wichtig:** proot 5.1 (Noble)
  übersetzt die von glibc 2.43 genutzten Syscalls statx/faccessat2 nicht –
  die liefen unübersetzt gegen das HOST-Dateisystem (Inode-Beweis:
  Gast-/usr/share hatte die Host-Inode). Die früheren dpkg- und
  cmake-Fehler waren Folge dieses Bugs, keine Rootfs-Probleme.
- ARM64-AppImage-Tools in `.tools/` (linuxdeploy, plugin-qt, appimagetool,
  je aarch64-ELF).
- `longwave/CMakeLists.txt`: Multiarch-Triplet jetzt dynamisch über
  `CMAKE_CXX_LIBRARY_ARCHITECTURE` statt hartkodiert x86_64 (der ARM64-Build
  scheiterte sonst an glibconfig.h, weil das Rootfs aarch64-linux-gnu-Verzeichnisse
  nutzt; nativer x86-Build verhält sich unverändert).
- `arm64-build.sh`: Build-Skript mit echten Exit-Code-Prüfungen, Logs und
  3-fach-Retry. Stolperfallen dokumentiert: proot splittet Optionswerte an
  Leerzeichen (Pfade also RELATIV übergeben), proot/qemu brauchen
  `env -u LD_PRELOAD -u LD_LIBRARY_PATH` + `PROOT_NO_SECCOMP=1`.

**Offener Punkt beim Pauseren:**
- cmake-configure unter qemu-TCG: try-compile-Schritte („Check if compiler
  accepts -pthread", ninja-Ausführung von Testbinaries) stürzen sporadisch ab
  („Generator: build tool execution failed"); 3 Versuche scheiterten an 3
  verschiedenen Stellen, ein früherer Lauf konfigurierte dagegen vollständig
  durch (76 s). Keine Systematik erkennbar → Emulator-Flakiness (bereits zwei
  weitere transiente Crashes in der Nacht: „double free", SIGABRT in perl).

**Wiederaufnahme-Vorschlag:**
1. `./arm64-build.sh` erneut starten (configure wird frisch ausgeführt; bei
   try-compile-Crash einfach wiederholen). Robuster: configure mit
   `-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY` und/oder `--build` mit
   reduzierter Parallelität (-j2/-j1) – weniger gleichzeitige qemu-Prozesse.
2. Danach wie geplant: cpack → Checks (file/dpkg-deb -f/-I) → ARM64-AppImage
   (aarch64-linuxdeploy im Rootfs, APPIMAGE_EXTRACT_AND_RUN=1, AppDir via
   `cmake --install` + QML-Quellen, Muster wie x86-64 in `.tools/`).
3. Abschluss: releases/SHA256SUMS + Paket-Tabelle hier ergänzen, dann Aufräumen
   von .arm64-root (~4 GB), .apt-arm64, .tools-deb, .tools-proot.
