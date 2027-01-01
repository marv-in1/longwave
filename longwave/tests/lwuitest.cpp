// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// lwuitest – headloser UI-Smoke-Test der QML-Schicht:
// Laedt die echten QML-Dateien (aus dem Quellbaum) mit echten C++-
// Backends als Context-Properties und prueft Struktur und Layout
// offscreen. Deckt die Schicht ab, die lwprobe nicht sieht – die
// Bugs der QML-Schicht (z. B. „model: library.model" = undefined)
// blieben dort immer gruen.
//
//  1. BUG-1-Regression: Favorit in LibraryModel -> LibraryPage zeigt
//     den Eintrag (libraryList.count == library.count)
//  2. BUG-2-Diagnose: PlayerBar erscheint dynamisch (Station NACH dem
//     Fensterstart, wie im echten Betrieb), liegt KOMPLETT im Fenster
//     und rendert Text (Pixel-Analyse des Window-Grabs)
//
// Ausfuehrung: QT_QPA_PLATFORM=offscreen, XDG_*_HOME auf Testverzeichnis,
// CMAKE-Define LW_QML_DIR zeigt auf den qml/-Ordner im Quellbaum.

#include <QDateTime>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlError>
#include <QImage>
#include <QJsonDocument>
#include <QMetaObject>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <cmath>
#include <cstdio>

#include <KLocalizedContext>
#include <KLocalizedString>

#include "history/trackhistory.h"
#include "library/librarymodel.h"
#include "player/gstplayer.h"
#include "radiobrowser/client.h"
#include "radiobrowser/station.h"

namespace {

int qmlErrors = 0;

void dumpItem(const QQuickItem *item, int depth = 0)
{
    std::fprintf(stderr, "%*s%s (%s) pos=%.1f,%.1f size=%.1fx%.1f implicit=%.1fx%.1f\n",
                  depth * 2, "",
                  item->objectName().isEmpty() ? "<no name>" : item->objectName().toUtf8().constData(),
                  item->metaObject()->className(),
                  item->x(), item->y(),
                  item->width(), item->height(),
                  item->implicitWidth(), item->implicitHeight());
    // Label-spezifisch: gerenderte Texthoehe vs. zugewiesene Hoehe
    const QVariant text = item->property("text");
    if (text.isValid()) {
        const QVariant painted = item->property("paintedHeight");
        std::fprintf(stderr, "%*s   text='%s' paintedHeight=%s\n", depth * 2, "",
                     text.toString().toUtf8().constData(),
                     painted.isValid() ? QVariant(painted).toString().toUtf8().constData() : "-");
    }
}

// Zaehlt Pixel im Balkenbereich, die deutlich vom Hintergrund abweichen
// (Text/Icons) und liefert deren Bounding-Box relativ zum Balken.
bool analyzeBarPixels(const QImage &grab, const QRectF &barRect, QRect *textBox)
{
    if (grab.isNull() || barRect.isEmpty()) {
        return false;
    }
    const QRect bar = barRect.toRect();
    // Hintergrundfarbe: oben rechts im Balken sampeln (Slider-freie Ecke)
    const QRgb background = grab.pixel(bar.x() + bar.width() - 8, bar.y() + 4);
    int bgR = qRed(background), bgG = qGreen(background), bgB = qBlue(background);

    int minX = -1, minY = -1, maxX = -1, maxY = -1, count = 0;
    for (int y = 0; y < bar.height(); ++y) {
        for (int x = 0; x < bar.width(); ++x) {
            const QRgb px = grab.pixel(bar.x() + x, bar.y() + y);
            const int diff = qAbs(qRed(px) - bgR) + qAbs(qGreen(px) - bgG) + qAbs(qBlue(px) - bgB);
            if (diff > 150) {
                ++count;
                if (minX < 0 || x < minX) minX = x;
                if (y < minY || minY < 0) minY = y;
                if (x > maxX) maxX = x;
                if (y > maxY) maxY = y;
            }
        }
    }
    if (count > 0) {
        *textBox = QRect(minX, minY, maxX - minX + 1, maxY - minY + 1);
    }
    std::fprintf(stderr, "[lwuitest] barPixel: bg=#%02x%02x%02x abweichende Pixel=%d box=%s\n",
                 bgR, bgG, bgB, count,
                 count > 0 ? QString(QStringLiteral("%1,%2 %3x%4")
                                        .arg(minX).arg(minY).arg(maxX - minX + 1).arg(maxY - minY + 1))
                              .toUtf8().constData()
                           : "-");
    return count > 0;
}

void dumpTexts(const QObject *root, const char *tag)
{
    const auto allObjects = root->findChildren<QObject *>();
    for (const QObject *object : allObjects) {
        const QVariant text = object->property("text");
        if (text.isValid() && text.typeId() == QMetaType::QString
            && !text.toString().isEmpty()) {
            std::fprintf(stderr, "[lwuitest][text:%s] %s: '%s'\n",
                         tag,
                         object->objectName().isEmpty()
                             ? object->metaObject()->className()
                             : object->objectName().toUtf8().constData(),
                         text.toString().toUtf8().constData());
        }
    }
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("KDE"));
    QCoreApplication::setApplicationName(QStringLiteral("longwave"));

    // Test: Kein Audiosystem noetig (wie lwprobe), Sender-URL wird eh
    // nicht erreicht – es geht um die Verdrahtung der Steuerung.
    qputenv("LONGWAVE_AUDIO_SINK", "fakesink");

    // i18n-Domain wie in main.cpp (KLocalizedContext nutzt sie)
    KLocalizedString::setApplicationDomain("longwave");

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    }

    RadioBrowserClient client;
    GstPlayer player;
    LibraryModel library;
    // Zeitpunkte der Sitzungs-Tracks muessen NACH der Model-Konstruktion
    // liegen (Session-Filter) und >= 2 s Laufzeit haben (Min-Duration) ->
    // Bezugszeitpunkt direkt vor der Konstruktion einfangen.
    const qint64 sessionStart = QDateTime::currentMSecsSinceEpoch();
    TrackHistoryModel history;
    history.attachToPlayer(&player);

    // Testfavorit (wie lwprobe, mit gueltiger URL + rawJson)
    Station favorite;
    favorite.uuid = QStringLiteral("lwuitest-station");
    favorite.name = QStringLiteral("UITest FM");
    favorite.url = QStringLiteral("https://example.org/stream.mp3");
    favorite.codec = QStringLiteral("MP3");
    favorite.bitrate = 128;
    favorite.votes = 5;
    favorite.rawJson = QString::fromUtf8(QJsonDocument(favorite.toJson()).toJson(QJsonDocument::Compact));
    library.addFavorite(favorite);

    // Geparkter Sender – bewusst ERST NACH dem Fensterstart gesetzt,
    // wie im echten Betrieb (PlayerBar startet unsichtbar)
    Station parked = favorite;
    parked.uuid = QStringLiteral("lwuitest-parked");
    parked.name = QStringLiteral("UITest Parked FM");

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextObject(new KLocalizedContext(&engine));
    engine.rootContext()->setContextProperty(QStringLiteral("client"), &client);
    engine.rootContext()->setContextProperty(QStringLiteral("player"), &player);
    engine.rootContext()->setContextProperty(QStringLiteral("library"), &library);
    engine.rootContext()->setContextProperty(QStringLiteral("history"), &history);

    QObject::connect(&engine, &QQmlEngine::warnings, &engine, [](const QList<QQmlError> &warnings) {
        for (const QQmlError &w : warnings) {
            const QString text = w.toString();
            // „Binding loop" (FilterSheet/LocalStationDialog) ist ein bekannter
            // Kirigami-Offscreen-Quirk und kein Fehler (vgl. STATUS.md).
            if (text.contains(QLatin1String("Binding loop"))) {
                continue;
            }
            std::fprintf(stderr, "[lwuitest][qml] %s\n", text.toUtf8().constData());
            ++qmlErrors;
        }
    });

    engine.load(QUrl::fromLocalFile(QStringLiteral(LW_QML_DIR) + QStringLiteral("/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        std::fprintf(stderr, "[lwuitest] FEHLER: Main.qml nicht ladbar\n");
        return 2;
    }
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window) {
        std::fprintf(stderr, "[lwuitest] FEHLER: Root ist kein QQuickWindow\n");
        return 2;
    }
    window->show();

    // LibraryPage in die Szene haengen (als extra Ebene ueber dem PageStack)
    QQmlComponent pageComponent(&engine,
                                 QUrl::fromLocalFile(QStringLiteral(LW_QML_DIR) + QStringLiteral("/LibraryPage.qml")));
    QScopedPointer<QObject> pageObject(pageComponent.create());
    if (!pageObject) {
        std::fprintf(stderr, "[lwuitest] FEHLER: LibraryPage nicht erzeugt:\n");
        for (const QQmlError &e : pageComponent.errors()) {
            std::fprintf(stderr, "[lwuitest][qml] %s\n", e.toString().toUtf8().constData());
        }
        return 2;
    }
    auto *page = qobject_cast<QQuickItem *>(pageObject.get());
    page->setParentItem(window->contentItem());
    page->setWidth(window->width());
    page->setHeight(window->height());

    // HistoryPage ebenfalls instanziieren (fuer vollstaendigen i18n-Dump)
    QQmlComponent historyComponent(&engine,
                                   QUrl::fromLocalFile(QStringLiteral(LW_QML_DIR) + QStringLiteral("/HistoryPage.qml")));
    QScopedPointer<QObject> historyObject(historyComponent.create());
    if (!historyObject) {
        std::fprintf(stderr, "[lwuitest] FEHLER: HistoryPage nicht erzeugt:\n");
        for (const QQmlError &e : historyComponent.errors()) {
            std::fprintf(stderr, "[lwuitest][qml] %s\n", e.toString().toUtf8().constData());
        }
        return 2;
    }
    auto *historyPage = qobject_cast<QQuickItem *>(historyObject.get());
    historyPage->setParentItem(window->contentItem());
    historyPage->setX(window->width()); // daneben, ueberdeckt nichts
    historyPage->setWidth(window->width());
    historyPage->setHeight(window->height());

    // NowPlayingPage ebenfalls instanziieren („Jetzt läuft“-Tab-Szenario)
    QQmlComponent nowPlayingComponent(&engine,
                                      QUrl::fromLocalFile(QStringLiteral(LW_QML_DIR) + QStringLiteral("/NowPlayingPage.qml")));
    QScopedPointer<QObject> nowPlayingObject(nowPlayingComponent.create());
    if (!nowPlayingObject) {
        std::fprintf(stderr, "[lwuitest] FEHLER: NowPlayingPage nicht erzeugt:\n");
        for (const QQmlError &e : nowPlayingComponent.errors()) {
            std::fprintf(stderr, "[lwuitest][qml] %s\n", e.toString().toUtf8().constData());
        }
        return 2;
    }
    auto *nowPlayingPage = qobject_cast<QQuickItem *>(nowPlayingObject.get());
    nowPlayingPage->setParentItem(window->contentItem());
    nowPlayingPage->setX(window->width()); // neben der HistoryPage, ausserhalb des Fensters
    nowPlayingPage->setWidth(window->width());
    nowPlayingPage->setHeight(window->height());

    int rc = 0;
    // Bewusst im main-Scope: Beide singleShot-Stufen referenzieren ok/rc
    // per Referenz – ein locals im Lambda-Rueckgabe-Frame waere dangling.
    bool ok = true;

    // Station setzen, wenn das Fenster steht (dynamisches Erscheinen)
    QTimer::singleShot(1200, &app, [&player, parked]() {
        player.setStation(parked);
        std::fprintf(stderr, "[lwuitest] Station geparkt: hasStation=%s\n",
                     player.hasStation() ? "true" : "false");
    });

    QTimer::singleShot(3000, &app, [&]() {

        // --- BUG 1: Favorit erscheint in der Library-Liste ---
        auto *libraryList = page->findChild<QQuickItem *>(QStringLiteral("libraryList"));
        if (!libraryList) {
            std::fprintf(stderr, "[lwuitest] FEHLER: libraryList nicht gefunden\n");
            ok = false;
        } else {
            const int listCount = libraryList->property("count").toInt();
            const int libraryCount = library.count();
            ok = ok && listCount == libraryCount && libraryCount >= 1;
            std::fprintf(stderr, "[lwuitest] BUG1: libraryList.count=%d library.count=%d (erwartet gleich, >=1): %s\n",
                         listCount, libraryCount, (listCount == libraryCount && libraryCount >= 1) ? "ok" : "FEHLER");
        }
        // Seiten-Texte dumpen (Platzhalter, Aktionen, Dialog – die i18np-
        // Pluralform der Stimmen prueft der direkte Katalog-Check unten).
        dumpTexts(page, "library");
        dumpTexts(historyPage, "history");
        page->setParentItem(nullptr);
        historyPage->setParentItem(nullptr);

        QTimer::singleShot(600, &app, [&]() {
            // --- BUG 2: PlayerBar sichtbar, komplett im Fenster, Text rendert ---
            auto *bar = window->findChild<QQuickItem *>(QStringLiteral("playerBar"));
            if (!bar || !bar->isVisible()) {
                std::fprintf(stderr, "[lwuitest] BUG2: playerBar nicht gefunden/unsichtbar\n");
                ok = false;
            } else {
                const QPointF scenePos = bar->mapToScene(QPointF(0, 0));
                const QRectF barRect(scenePos, QSizeF(bar->width(), bar->height()));
                const bool inside = barRect.top() >= 0 && barRect.bottom() <= window->height()
                                    && barRect.left() >= 0 && barRect.right() <= window->width();
                const bool positiveHeight = bar->height() > 0 && bar->implicitHeight() > 0;
                std::fprintf(stderr,
                              "[lwuitest] BUG2: bar pos=%.1f,%.1f size=%.1fx%.1f implicitHeight=%.1f "
                              "imFenster=%s hoeheOk=%s (Fenster %dx%d)\n",
                              barRect.x(), barRect.y(), barRect.width(), barRect.height(),
                              bar->implicitHeight(),
                              inside ? "true" : "false", positiveHeight ? "true" : "false",
                              window->width(), window->height());
                ok = ok && inside && positiveHeight;

                std::fprintf(stderr, "[lwuitest] BUG2: Bar-Struktur (parentItem=%s, childItems=%d):\n",
                             bar->parentItem() ? bar->parentItem()->metaObject()->className() : "-",
                             static_cast<int>(bar->childItems().size()));
                dumpItem(bar);
                for (QQuickItem *child : bar->childItems()) {
                    dumpItem(child, 1);
                    for (QQuickItem *grandChild : child->childItems()) {
                        dumpItem(grandChild, 2);
                    }
                }

                // Pixel-Beweis: rendert der Text im Balkenbereich?
                const QImage grab = window->grabWindow();
                QRect textBox;
                const bool textRenders = !grab.isNull() && analyzeBarPixels(grab, barRect, &textBox);
                std::fprintf(stderr, "[lwuitest] BUG2: Text rendert im Grab: %s\n",
                             textRenders ? "true" : "false");
                ok = ok && textRenders;
            }

            // --- BUG 3: Steuerung vorhanden und mit dem Player verdrahtet ---
            auto *playPause = window->findChild<QQuickItem *>(QStringLiteral("playPauseButton"));
            auto *stopBtn = window->findChild<QQuickItem *>(QStringLiteral("stopButton"));
            auto *slider = window->findChild<QQuickItem *>(QStringLiteral("volumeSlider"));
            auto *muteBtn = window->findChild<QQuickItem *>(QStringLiteral("muteButton"));
            auto *titleLabel = window->findChild<QQuickItem *>(QStringLiteral("stationTitleLabel"));
            const bool controlsFound = playPause && stopBtn && slider && muteBtn && titleLabel;
            std::fprintf(stderr, "[lwuitest] BUG3: Steuerelemente gefunden=%s\n",
                         controlsFound ? "true" : "false");
            ok = ok && controlsFound;

            if (controlsFound) {
                // Anzeige: geparkter Sender steht im Titel-Label
                const QString shownTitle = titleLabel->property("text").toString();
                const bool titleOk = shownTitle == parked.name;
                std::fprintf(stderr, "[lwuitest] BUG3: Titel-Label='%s' (erwartet '%s'): %s\n",
                              shownTitle.toUtf8().constData(), parked.name.toUtf8().constData(),
                              titleOk ? "ok" : "FEHLER");
                ok = ok && titleOk;

                // Play/Pause: Klick -> togglePlayPause (GStreamer-Intent)
                const bool playingBefore = player.playing();
                QMetaObject::invokeMethod(playPause, "clicked");
                const bool playingAfter = player.playing();
                const bool toggleOk = !playingBefore && playingAfter;
                std::fprintf(stderr, "[lwuitest] BUG3: PlayPause-Klick: playing %s -> %s: %s\n",
                              playingBefore ? "true" : "false", playingAfter ? "true" : "false",
                              toggleOk ? "ok" : "FEHLER");
                ok = ok && toggleOk;

                // Stop: Klick -> Stopp (Station bleibt geparkt, kein Pause)
                QMetaObject::invokeMethod(stopBtn, "clicked");
                const bool stoppedOk = !player.playing() && !player.isPaused()
                                       && player.hasStation();
                std::fprintf(stderr,
                              "[lwuitest] BUG3: Stop-Klick: playing=%s paused=%s hasStation=%s: %s\n",
                              player.playing() ? "true" : "false",
                              player.isPaused() ? "true" : "false",
                              player.hasStation() ? "true" : "false",
                              stoppedOk ? "ok" : "FEHLER");
                ok = ok && stoppedOk;

                // Volume-Slider: moved() -> player.volume (moved() ohne Parameter)
                const float volumeBefore = player.volume();
                slider->setProperty("value", 0.5);
                QMetaObject::invokeMethod(slider, "moved");
                const bool volumeOk = std::abs(player.volume() - 0.5) < 0.01;
                std::fprintf(stderr, "[lwuitest] BUG3: Slider 0.5 -> player.volume=%.2f: %s\n",
                              player.volume(), volumeOk ? "ok" : "FEHLER");
                ok = ok && volumeOk;
                slider->setProperty("value", volumeBefore);
                QMetaObject::invokeMethod(slider, "moved");

                // Mute-Knopf: Klick -> muted toggeln
                const bool mutedBefore = player.isMuted();
                QMetaObject::invokeMethod(muteBtn, "clicked");
                const bool muteOk = player.isMuted() == !mutedBefore;
                std::fprintf(stderr, "[lwuitest] BUG3: Mute-Klick: muted %s -> %s: %s\n",
                              mutedBefore ? "true" : "false",
                              player.isMuted() ? "true" : "false",
                              muteOk ? "ok" : "FEHLER");
                ok = ok && muteOk;
                player.setMuted(mutedBefore);
            }

            // --- „Jetzt läuft“: Sender-Info, Platzhalter, Steuerung, Session ---
            auto *npStation = nowPlayingPage->findChild<QQuickItem *>(QStringLiteral("nowPlayingStationName"));
            auto *npPlaceholder = nowPlayingPage->findChild<QQuickItem *>(QStringLiteral("nowPlayingTrackPlaceholder"));
            auto *npPlay = nowPlayingPage->findChild<QQuickItem *>(QStringLiteral("nowPlayingPlayButton"));
            auto *npPause = nowPlayingPage->findChild<QQuickItem *>(QStringLiteral("nowPlayingPauseButton"));
            auto *npStop = nowPlayingPage->findChild<QQuickItem *>(QStringLiteral("nowPlayingStopButton"));
            auto *npRepeater = nowPlayingPage->findChild<QObject *>(QStringLiteral("sessionTracksRepeater"));
            const bool npFound = npStation && npPlaceholder && npPlay && npPause && npStop && npRepeater;
            std::fprintf(stderr, "[lwuitest] NP: Elemente gefunden=%s (station=%s placeholder=%s play=%s pause=%s stop=%s repeater=%s)\n",
                         npFound ? "true" : "false",
                         npStation ? "ja" : "FEHLT",
                         npPlaceholder ? "ja" : "FEHLT",
                         npPlay ? "ja" : "FEHLT",
                         npPause ? "ja" : "FEHLT",
                         npStop ? "ja" : "FEHLT",
                         npRepeater ? "ja" : "FEHLT");
            ok = ok && npFound;

            if (npFound) {
                // Sender-Info: Name des geparkten Senders steht im Label
                const QString npStationText = npStation->property("text").toString();
                const bool npStationOk = npStationText == parked.name;
                std::fprintf(stderr, "[lwuitest] NP: Sender-Label='%s' (erwartet '%s'): %s\n",
                              npStationText.toUtf8().constData(), parked.name.toUtf8().constData(),
                              npStationOk ? "ok" : "FEHLER");
                ok = ok && npStationOk;

                // Ohne Metadaten: Platzhalter sichtbar (kein Fehler)
                const bool npPlaceholderVisible = npPlaceholder->property("visible").toBool();
                std::fprintf(stderr, "[lwuitest] NP: Platzhalter sichtbar (kein Track): %s: %s\n",
                              npPlaceholderVisible ? "true" : "false",
                              npPlaceholderVisible ? "ok" : "FEHLER");
                ok = ok && npPlaceholderVisible;

                // Nach BUG 3 ist der Player gestoppt (Sender geparkt):
                // Play an, Pause/Stop aus
                bool npEnableOk = npPlay->property("enabled").toBool()
                                  && !npPause->property("enabled").toBool()
                                  && !npStop->property("enabled").toBool();
                std::fprintf(stderr, "[lwuitest] NP: Knopf-Status gestoppt (Play an, Pause/Stop aus): %s\n",
                             npEnableOk ? "ok" : "FEHLER");
                ok = ok && npEnableOk;

                // Play -> laeuft; Pause/Pause-Zustand; Stop -> gestoppt
                QMetaObject::invokeMethod(npPlay, "clicked");
                npEnableOk = player.playing()
                             && !npPlay->property("enabled").toBool()
                             && npPause->property("enabled").toBool()
                             && npStop->property("enabled").toBool();
                std::fprintf(stderr, "[lwuitest] NP: Play-Klick -> playing=%s Knopfstatus: %s\n",
                             player.playing() ? "true" : "false", npEnableOk ? "ok" : "FEHLER");
                ok = ok && npEnableOk;

                QMetaObject::invokeMethod(npPause, "clicked");
                npEnableOk = player.isPaused()
                             && npPlay->property("enabled").toBool()
                             && !npPause->property("enabled").toBool()
                             && npStop->property("enabled").toBool();
                std::fprintf(stderr, "[lwuitest] NP: Pause-Klick -> paused=%s Knopfstatus: %s\n",
                             player.isPaused() ? "true" : "false", npEnableOk ? "ok" : "FEHLER");
                ok = ok && npEnableOk;

                QMetaObject::invokeMethod(npStop, "clicked");
                const bool npStopPlaying = player.playing();
                const bool npStopPaused = player.isPaused();
                const bool npStopPlayEnabled = npPlay->property("enabled").toBool();
                const bool npStopStopEnabled = npStop->property("enabled").toBool();
                npEnableOk = !npStopPlaying && !npStopPaused
                             && npStopPlayEnabled && !npStopStopEnabled;
                std::fprintf(stderr,
                             "[lwuitest] NP: Stop-Klick -> playing=%s paused=%s playEnabled=%s stopEnabled=%s error='%s': %s\n",
                             npStopPlaying ? "true" : "false",
                             npStopPaused ? "true" : "false",
                             npStopPlayEnabled ? "true" : "false",
                             npStopStopEnabled ? "true" : "false",
                             player.error().toUtf8().constData(),
                             npEnableOk ? "ok" : "FEHLER");
                ok = ok && npEnableOk;

                // Session-Historie: 4 Tracks injizieren -> genau die 3
                // neuesten der SITZUNG erscheinen (Cap + Session-Filter;
                // aeltere DB-Eintraege zaehlen nicht mit)
                bool npInjectOk = true;
                // Gestaffelt NACH Sitzungsbeginn: t1 < t2 < t3 < t4; Laufzeit
                // = now - startedAt liegt bei ~4-5 s (ueber Min-Duration).
                const auto injectTrack = [&player, &npInjectOk, sessionStart](const QString &uuid,
                                                   const QString &title, qint64 startedAt) {
                    Track track;
                    track.uuid = uuid;
                    track.title = title;
                    track.stationName = QStringLiteral("UITest Parked FM");
                    track.stationUuid = QStringLiteral("lwuitest-parked");
                    track.startedAt = startedAt;
                    const bool rcT = QMetaObject::invokeMethod(&player, "currentTrackChanged",
                                              Q_ARG(Track, track));
                    const bool rcE = QMetaObject::invokeMethod(&player, "currentTrackEnded");
                    npInjectOk = npInjectOk && rcT && rcE;
                };
                injectTrack(QStringLiteral("np-t1"), QStringLiteral("NP Session Track One"), sessionStart + 100);
                injectTrack(QStringLiteral("np-t2"), QStringLiteral("NP Session Track Two"), sessionStart + 200);
                injectTrack(QStringLiteral("np-t3"), QStringLiteral("NP Session Track Three"), sessionStart + 300);
                injectTrack(QStringLiteral("np-t4"), QStringLiteral("NP Session Track Four"), sessionStart + 400);
                std::fprintf(stderr,
                             "[lwuitest] NP: Signal-Injektion ok=%s history.count=%d history.error='%s'\n",
                             npInjectOk ? "true" : "false",
                             history.count(), history.error().toUtf8().constData());

                const QVariantList sessionTracks = history.sessionTracks();
                bool npSessionOk = sessionTracks.size() == 3;
                if (npSessionOk) {
                    const QVariantMap first = sessionTracks.constFirst().toMap();
                    npSessionOk = first.value(QStringLiteral("title")).toString()
                                  == QStringLiteral("NP Session Track Four");
                }
                const int repeaterCount = npRepeater->property("count").toInt();
                std::fprintf(stderr,
                             "[lwuitest] NP: Session-Tracks=%d (erwartet 3, Cap 3), "
                             "Repeater-Delegates=%d, neuester zuerst: %s\n",
                             static_cast<int>(sessionTracks.size()), repeaterCount,
                             npSessionOk ? "ok" : "FEHLER");
                ok = ok && npSessionOk && repeaterCount == 3;

                // Delegate-Texte: Repeater-Delegates haben KEINEN QObject-
                // Parent (nur visuelle Verdrahtung) -> findChildren greift
                // nicht; der offizielle Weg ist QQuickRepeater::itemAt().
                // Bonus-Check: itemAt(3) == nullptr beweist das 3er-Cap.
                bool npRowTextOk = false;
                {
                    // Delegates haengen nur VISUELL am Session-Layout
                    // (childItems), nicht als QObject -> childItems()+Filter.
                    // Genau 3 Zeilen trotz 4 injizierter Tracks = Cap-Beweis.
                    auto *repItem = qobject_cast<QQuickItem *>(npRepeater);
                    QQuickItem *sessionLayout = repItem ? repItem->parentItem() : nullptr;
                    QList<QQuickItem *> rows;
                    if (sessionLayout) {
                        const QList<QQuickItem *> children = sessionLayout->childItems();
                        for (QQuickItem *c : children) {
                            if (c != repItem
                                && c->findChild<QQuickItem *>(QStringLiteral("sessionTrackTitle"))) {
                                rows.append(c);
                            }
                        }
                    }
                    npRowTextOk = rows.size() == 3;
                    for (int i = 0; i < rows.size() && npRowTextOk; ++i) {
                        auto *titleLabel = rows.at(i)->findChild<QQuickItem *>(
                            QStringLiteral("sessionTrackTitle"));
                        // Modell-Reihenfolge = neueste zuerst: 0 -> Track Four
                        const QString expected = (i == 0) ? QStringLiteral("NP Session Track Four")
                                                  : (i == 1) ? QStringLiteral("NP Session Track Three")
                                                             : QStringLiteral("NP Session Track Two");
                        npRowTextOk = titleLabel
                                      && titleLabel->property("text").toString() == expected;
                    }
                }
                std::fprintf(stderr, "[lwuitest] NP: Zeilen-Texte gerendert (itemAt, Cap 3): %s\n",
                             npRowTextOk ? "ok" : "FEHLER");
                ok = ok && npRowTextOk;

                dumpTexts(nowPlayingPage, "nowplaying");
            }

            // --- i18n: alle sichtbaren Text-Props dumpen (de/en-Verifikation
            // passiert im Aufruf: grep auf deutsche bzw. englische Strings).
            // Unsichtbare Items sind enthalten – ihre Text-Bindungen zeigen
            // nonetheless die aktive Sprache.
            dumpTexts(window, "main");
            // i18np-Pluralformen direkt ueber den Katalog (identische
            // Maschinerie wie KLocalizedContext fuer QML-i18np)
            const QString pluralFive = ki18np("%1 vote", "%1 votes").subs(5).toString();
            const QString pluralOne = ki18np("%1 vote", "%1 votes").subs(1).toString();
            std::fprintf(stderr, "[lwuitest][text] pluralFive: '%s' pluralOne: '%s'\n",
                         pluralFive.toUtf8().constData(), pluralOne.toUtf8().constData());

            // C++-Uebersetzung: ungültigen lokalen Sender anlegen -> Fehler
            library.addLocalStation(QString(), QStringLiteral("ftp://not-http"));
            std::fprintf(stderr, "[lwuitest][text] libraryError: '%s'\n",
                         library.error().toUtf8().constData());

            if (qmlErrors > 0) {
                std::fprintf(stderr, "[lwuitest] QML-Fehler/Warnungen: %d\n", qmlErrors);
                ok = false;
            }
            std::fprintf(stderr, "[lwuitest] Desktop-Phase: ok=%s\n", ok ? "true" : "false");

            // --- MOBILES Szenario: schmales Fenster (Handy, ~380x640 dp) ---
            window->resize(380, 640);
            QTimer::singleShot(600, &app, [&]() {
                // Drawer: modaler Overlay statt Sidebar im PageRow
                auto *drawer = window->findChild<QObject *>(QStringLiteral("appDrawer"));
                const bool drawerOk = drawer && drawer->property("modal").toBool();

                // PlayerBar: Lautstärkeslider versteckt, Balken im Fenster
                auto *slider = window->findChild<QQuickItem *>(QStringLiteral("volumeSlider"));
                const bool sliderHidden = slider && !slider->isVisible();
                auto *bar = window->findChild<QQuickItem *>(QStringLiteral("playerBar"));
                bool barInside = false;
                if (bar) {
                    const QPointF scenePos = bar->mapToScene(QPointF(0, 0));
                    const QRectF barRect(scenePos, QSizeF(bar->width(), bar->height()));
                    barInside = barRect.top() >= 0 && barRect.bottom() <= window->height()
                                && barRect.left() >= 0 && barRect.right() <= window->width();
                }

                // NowPlayingPage bei schmaler Breite: Steuerung noch gerendert
                nowPlayingPage->setWidth(380);
                nowPlayingPage->setHeight(640);
                auto *npPlayMobile = nowPlayingPage->findChild<QQuickItem *>(
                    QStringLiteral("nowPlayingPlayButton"));
                const bool npMobileOk = npPlayMobile && npPlayMobile->isVisible()
                                        && npPlayMobile->width() > 0 && npPlayMobile->height() > 0;

                ok = ok && drawerOk && sliderHidden && barInside && npMobileOk;
                std::fprintf(stderr,
                             "[lwuitest] MOBIL: DrawerModal=%s SliderVersteckt=%s BarImFenster=%s NP-Knoepfe=%s\n",
                             drawerOk ? "ja" : "FEHLER",
                             sliderHidden ? "ja" : "FEHLER",
                             barInside ? "ja" : "FEHLER",
                             npMobileOk ? "ja" : "FEHLER");
                if (qmlErrors > 0) {
                    ok = false;
                }
                rc = ok ? 0 : 2;
                std::fprintf(stderr, "[lwuitest] fertig: ok=%s\n", ok ? "true" : "false");
                app.exit(rc);
            });
        });
    });

    return app.exec();
}
