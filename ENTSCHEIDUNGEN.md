# ENTSCHEIDUNGEN.md – Longwave (Nacht-Autopilot)

Alle Entscheidungen des Nacht-Autopilots, 21.12.2026. Keine Rückfragen gemäß
Autopilot-Regeln; jede Abweichung von ANALYSE.md wird hier begründet.

## D-001: Repo-Struktur & lokale Versionsverwaltung
Git-Repo liegt im **Projektordner-Root**,
die App in `longwave/`, Doku (STATUS/ENTSCHEIDUNGEN/ANALYSE) im Root.
`Shortwave/` (Upstream-Referenz) ist per `.gitignore` ausgespart – fremdes
Repo, wird nicht committet. Commits konventionell (`feat:`/`fix:`/`docs:`),
**nur lokal**, kein Remote, kein Push. Lokale Identität:
`Longwave Night-Autopilot <autopilot@longwave.invalid>` (anpassbar).

## D-002: Root-freier Bootstrap statt `apt install`
`sudo` ist nicht non-interaktiv nutzbar (Passwort nötig), es sind keine
Compiler/Build-Tools installiert. Daher: **`apt-get download` läuft ohne
root** – 151 Pakete als Benutzer geladen, per `dpkg-deb -x` nach
`.bootstrap/sysroot/` entpackt (840 MB), defekte Dev-Symlinks auf die
System-Libs umgebogen. Gelinkt wird gegen die **bereits installierte**
System-Runtime (Qt 6.11.1, KF6/Kirigami 6.31, GStreamer 1.24).
**Keine Systemänderungen, keine root-Rechte nötig.**
Stolperfalle: `apt-get`/`apt-cache` laden ohne geleertes/übersteuertes
`LD_LIBRARY_PATH` die libstdc++ des Vibe-App-Bundles und sterben silently.
Deshalb setzt `.bootstrap/env.sh` `LD_LIBRARY_PATH` auf die Sysroot-Libs.

## D-003: Neon-Paketnamen
`kf6-kirigami-dev`, aber `libkf6i18n-dev`, `libkf6coreaddons-dev`,
`libkf6config-dev`. `qt6-quickcontrols2-dev` existiert nicht (QuickControls2
ist in Qt 6 in qtdeclarative integriert, Header in `qt6-declarative-dev`).

## D-004: Offscreen-Tests statt GUI-Tests
Kein interaktives Display in der Nacht. „Startbar" heißt pro Meilenstein:
App läuft 8 s unter `QT_QPA_PLATFORM=offscreen` + `QT_QUICK_BACKEND=software`
ohne QML-Fehler/Crash. Alle Schreibzugriffe der App werden per
`XDG_DATA_HOME`/`XDG_CONFIG_HOME`/`XDG_CACHE_HOME` nach
`longwave/.testhome/` umgeleitet (keine Aktionen außerhalb des Projektordners).
Funktionale Tests macht ein headless Probe-Programm (`lwprobe`).

## D-005: Versionsschieflage Dev 6.12/6.33 vs. Runtime 6.11.1/6.31
Die apt-Listen sind neuer als die installierte Runtime. Entscheidung: gegen
die 6.12-Header bauen, aber **gegen die System-Runtime 6.11.1 testen** –
genau dort muss die App laufen. Kein Einsatz von APIs > 6.11.

## D-006: App-Identität
App-ID `org.kde.longwave`, Binary `longwave`, i18n-Domain `longwave`,
KConfig-Datei `longwaverc` (via KAboutData-Komponentenname), Anzeigename
„Longwave". Der Name ist final vom Nutzer entschieden (Hommage: kurze Wellen
→ lange Wellen).

## D-007: Teststrategie
`lwprobe` (Konsolentool, ohne GUI) für API-/Player-/DB-Smoketests;
offscreen-Starttest der App pro Meilenstein. Manuelle Prüfpunkte für den
Morgen stehen in STATUS.md. Das Original hat keine Tests – Longwave führt
`lwprobe`-Szenarien als Mini-Regressionsschutz ein.

## D-008: GStreamer via C-API
Wie in ANALYSE.md empfohlen: kein Qt Multimedia (ICY unzuverlässig), kein
gstreamermm (tot), sondern GStreamer-C-API mit `gst_bus_add_watch` (Qt nutzt
unter Linux den GLib-Mainloop; Fallback: Polling-Thread, dokumentiert, falls
Bus-Signale nicht träfen).

## D-009: i18n von Anfang an, .po-Infrastruktur später
QML/C++ nutzen `i18n()` (KLocalizedContext) ab M0. Die echte
Übersetzungsstrecke (ECM-po/KI18n-Skripte, msgfmt) kommt mit M6 – heute Nacht
kein Übersetzungsbau, Quellstrings sind die Nachrichten.

## D-010: Kontext-Properties statt QML-Singletons
`client`, `library`, `player` werden als QQmlContext-Properties exponiert –
pragmatisch für die Nacht, leicht auf QML_SINGLETON umstellbar.
Gleiche Objekte nutzt `lwprobe` headless (zwingt saubere Trennung:
keine GUI-Abhängigkeit im Kern).

## D-011: Restore ohne Autoplay
Der letzte Sender wird beim Start wiederhergestellt (wie Shortwave
`restore_state`), aber **nicht** automatisch abgespielt – der Nutzer startet
mit Play.

## D-012: Pipeline-Design mit `tee` (Aufnahme vorbereitet)
Wie im Original: eigene Pipeline (`uridecodebin ! tee ! queue ! audioconvert
! autoaudiosink`) statt `playbin`, damit M5 (Aufnahme) an denselben `tee`
anzapfen kann. Volumen über `volume`-Element vor dem Sink.

## D-013: SQL-Schema 1:1 aus dem Original
Die vier Migrationen (2019–2021) aus
`Shortwave/data/database/migrations/` werden wörtlich übernommen (GPL,
Referenz erlaubt) – das garantiert Schema-Kompatibilität und erlaubt später
einen Import bestehender Shortwave-Bibliotheken. Migration-Runner minimal
eigene Implementierung (`PRAGMA user_version`-basiert).

## D-014: Ninja-Generator statt Unix Makefiles
gmake bricht bei der Selbst-Reinvokation am Leerzeichen im Projektpfad
(`shortwave qt`). Ninja behandelt Pfade mit Leerzeichen korrekt und baut
schneller: `cmake -G Ninja -B build -S .`.

## D-015: Qt-Tool-Wrapper im Sysroot umgeschrieben
Debians Wrapper-Skripte (z. B. `usr/bin/x86_64-linux-gnu-qtpaths6`) rufen
fest `/usr/lib/qt6/bin/<tool>` auf – systemweit nicht vorhanden, da keine
Dev-Pakete installiert sind. Alle Wrapper im Sysroot zeigen jetzt auf die
Sysroot-Binaries. Zusätzlich liegen Qt-6.12-Runtime-Libs im Sysroot, weil
die 6.12-Build-Tools (qtpaths, qmlcachegen, qmltyperegistrar) Symbolversion
`Qt_6.12` brauchen.

## D-005-Revision: Bauen gegen Repo-Kandidaten 6.12/6.33 (nicht gegen Runtime 6.11.1)
Gegen 6.12-Header kompilierter Code referenziert zwingend Symbolversionen
`Qt_6.12` – auf der 6.11.1-Runtime nicht ladbar. Versionsexakte 6.11.1-Dev-
Pakete sind nicht mehr erhältlich (Neon hat die alten qt6-base-Builds aus dem
Pool entfernt, 404; qt6-declarative-dev 6.11.1 wider Erwarten noch vorhanden,
qt6-base nicht). Entscheidung: gegen die **aktuellen Installationskandidaten
der eigenen Neon-Repos** bauen (Qt 6.12.0, KF6 6.33) – genau diese Versionen
spielt das nächste System-Update ein. Bis dahin liefert `longwave/run.sh` die
Runtime-Teile aus dem lokalen Sysroot; danach läuft die Binary nativ.
KDE-Runtime-Libs und QML-Module des Systems (6.31/6.11-Builds) sind unter
Qt 6.12 abwärtskompatibel (übliche Upgrade-Richtung).

## D-016: App-Runtime über `run.sh` (QT_PLUGIN_PATH + LD_LIBRARY_PATH)
Die 6.12-App braucht auch 6.12-Platform-Plugins (per coredump/gdb
diagnostizierter qFatal in createPlatformIntegration). `run.sh` setzt
`QT_PLUGIN_PATH` auf die Sysroot-Plugins und lädt die Sysroot-Libs. QML-
Importe (Kirigami 6.31, qqc2-desktop-style) kommen weiter vom System.

## D-017: QML-Laden über `engine.loadFromModule`
`qt_add_qml_module` legt die QML-Dateien unter
`<RESOURCE_PREFIX>/<URI-Pfad>/` ab (also `/org/kde/longwave/org/kde/longwave/...`).
Statt fest kodierter qrc-URLs wird `engine.loadFromModule("org.kde.longwave", "Main")`
verwendet – das Standardmuster ab Qt 6.5, robuster gegen Pfad-Details.

## D-018: QML-Warnungen explizit auf stderr
Qt hat im offscreen-Betrieb Fehler teils gar nicht auf stderr ausgegeben.
main.cpp verbindet daher `QQmlEngine::warnings` mit einem Handler, der jede
QML-Warnung explizit (fprintf) auf stderr schreibt – unverzichtbar für die
nächtlichen automatischen Starttests.

## D-019: Flaches QML-Layout in `qml/`
`qt_add_qml_module` registriert nur QML-Dateien der Modulebene als Typen;
Unterverzeichnisse wären eigene Sub-Module (URI-Suffix). Für die Nacht:
alle QML-Dateien flach in `qml/` (impliziter Verzeichnis-Import macht
Typen ohne Import nutzbar). Sub-Module-Struktur kann in M6 reifiziert
werden, wenn die Dateimenge wächst.

## D-020: GStreamer-Anbindung ohne pkg-config + korrekte Lib-Namen
pkg-config zerbricht am Leerzeichen im Projektpfad (Value-Splitting), eine
Präfix-Umschreibung in den .pc-Dateien ist daher unmöglich. Die CMakeLists
setzt Include-Pfade/Link-Libs direkt (SYSROOT-agnostisch, nativer Build
funktioniert unverändert). Bibliotheken heißen `gstaudio-1.0`/`gstbase-1.0`
NICHT `gstreamer-audio-1.0` (klassischer -l-Fehler). Neons KF6Config-Ziel
heißt `KF6::ConfigCore` (upstream: `KF6::KConfigCore` – bei portablen Builds
später über eine CMake-Abstraktion lösen). `KSharedConfigPtr` braucht den
Header <KSharedConfig>.

## D-021: Headless-Playtest mit fakesink
Der automatisierte Wiedergabetest läuft mit `LONGWAVE_AUDIO_SINK=fakesink`
(env-Übersteuerung, Default bleibt pulsesink wie im Original): nachts kein
Ton auf den Lautsprechern des Nutzers, kein Audio-Server nötig, Decoder/
Tags/Buffering werden trotzdem vollständig durchlaufen. Live-Verifiziert:
Zustandskette loading→playing und echter ICY-Titel aus dem Stream.

## D-022: Migrations-Runner splittet SQL-Statements
QSqlQuery::exec() führt nur das ERSTE Statement eines Strings aus – die
Shortwave-Migrationen 2-4 sind aber Mehrfach-Statements (CREATE+INSERT+
DROP+ALTER). Der Runner teilt daher an „;" und führt sie einzeln aus
(keine Semikolons innerhalb von Literalen). Verifiziert: user_version=4,
Spalten uuid/is_local/data/favicon exakt wie im Original.

## D-023: QSQLITE-Plugin via Sysroot-QT_PLUGIN_PATH
Wie bei den Platform-Plugins (D-016): Qt 6.12 lädt 6.11-gebundene Plugins
nicht – das SQLite-Plugin kommt daher aus dem Sysroot (qt6-base 6.12
enthält sqldrivers). run.sh setzt den Pfad; lwprobe-Tests ebenso. Nach
dem nächsten System-Update entfällt das automatisch.

## D-024: title_and_artist wörtlich portiert – KEIN String-Splitting
Die ANALYSE.md nannte die Funktion eine „Heuristik" – im Original
(utils.rs::title_and_artist) ist sie aber bewusst simpel: Läuft ein Track,
lautet (Titel, Artist) = (ICY-Track-Titel, **Sendername**); ohne Track
= (Sendername, kein Artist). ICY-Strings sind häufig „ARTIST - TITEL",
aber nicht zuverlässig – das Original splittet deshalb nicht. Longwave
folgt exakt diesem Verhalten (QML-PlayerBar + MPRIS-Metadata).

## D-025: Track-Lebenszyklus für M4
- Neuer Track bei jedem nicht-leeren ICY-Titelwechsel (Dedup über Titel-
  Vergleich wie bisher), endet bei Stopp, Stationswechsel, Fehler, EOS
  oder leerem Streamtitel (Anzeige fällt dann auf den Sendernamen zurück).
- Leere ICY-Titel erzeugen keinen Track (Sender senden teils leere
  StreamTitles in Header/Jingles).
- Signale: currentTrackChanged(Track) beim Start UND Ende (Property-Semantik),
  zusätzlich currentTrackEnded() als eindeutiger Ende-Trigger für die
  Historie (M4/2). Abweichend vom Original geht der letzte Track auch bei
  Stopp/Wechsel in die Historie (Shortwave verwirft ihn, weil die dortige
  Historie dem Aufnahme-Flow dient; unsere Anzeige-Historie soll zeigen,
  was lief).

## D-026: Historie in eigener SQLite-Datei (history.db)
Persistenz der Track-Historie in AppDataLocation/history.db (Tabelle
track_history: uuid, title, station_name, station_uuid, started_at,
ended_at, duration_sec). Bewusst NICHT in library.db: die bleibt
byte-kompatibel zum Shortwave-Original (möglicher Import bestehender
Shortwave-Bibliotheken). Dedup wie im Original-TrackModel (gleicher
Titel wie der neueste Eintrag -> ersetzen); Einträge < 2 s werden als
Flacker unterdrückt; Limit über config-Key history-max-entries
(Default 100, das Original hält nur 10 im Speicher). Ende-Trigger ist
currentTrackEnded() (D-025) – Commit passiert synchron im selben
Signaldurchlauf, committest auch der letzte Track beim Stopp.

## D-027: MPRIS-Design und intent-getriebene Wiedergabe-Zustände
MPRIS2 als handgeschriebene QDBusAbstractAdaptor-Klassen (Root + Player)
auf /org/mpris/MediaPlayer2, Service org.mpris.MediaPlayer2.org.kde.longwave;
PropertiesChanged manuell als Signal (QtDBus liefert Properties.Get/Set für
Adaptor-Q_PROPERTYs automatisch). Mapping wie im Original: Titel = Track-Titel
mit Fallback Sendername, Artist = [Sendername] (D-024), xesam:url = Stream-URL,
einzigartige mpris:trackid pro Track (Widgets reagieren so auf Titelwechsel),
kein mpris:length (Radio, unbekannt), artUrl bewusst leer bis M6 (Cover).
Raise() als Callback statt QQuickWindow*-Abhängigkeit – das MPRIS-Modul bleibt
Qt-Quick-frei (lwprobe nutzt es ohne Raise-Handler).

Abweichungen vom Original (bewusst, bessere Widget-UX):
- PlaybackStatus dreiwertig Playing/Paused/Stopped (Original nur Playing/
  Stopped) – unsere Pipeline pausiert wirklich.
- Pause pausiert die Pipeline (Original: kompletter Stopp). Stopp parkt die
  Station, Play startet sie wieder (wie im Original).

Kernstück ist der Fix eines latenten M3-Bugs: applyPipelineState leitete
playing aus Pipeline-Zustandsmeldungen ab; PAUSED galt als playing, deshalb
kippte eine Nutzer-Pause nach der asyncron eintreffenden Bus-Meldung
zurück (Pause-Icon sprang zurück, MPRIS wäre unsteuerbar). Jetzt ist die
Steuerung intent-getrieben: playStation/togglePlayPause/stop/Error/EOS
setzen playing/paused synchron; applyPipelineState bestaetigt nur noch
PLAYING -> loading=false (Buffering-Meldungen besitzen loading). Buffering-
Resume ueberspringt eine Nutzer-Pause. Verspaetete Meldungen koennen damit
keine abgelaufenen Zustaende mehr zurueckspielen.
