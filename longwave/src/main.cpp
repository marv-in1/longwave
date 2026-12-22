// SPDX-FileCopyrightText: 2026 Longwave contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Longwave – KDE-nativer Internet-Radio-Player, Hommage an GNOME Shortwave.

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>

#include <cstdio>

#include <KAboutData>
#include <KLocalizedContext>
#include <KLocalizedString>

#include "radiobrowser/client.h"
#include "player/gstplayer.h"
#include "library/librarymodel.h"
#include "history/trackhistory.h"
#include "mpris/mpris.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    RadioBrowserClient radioBrowser;
    GstPlayer player;
    LibraryModel library;
    TrackHistoryModel history;
    history.attachToPlayer(&player);

    // MPRIS2 auf dem Session-Bus (Plasma-Mediensteuerung). Ohne Bus
    // deaktiviert sich der Controller selbst (kein Hartranf).
    MprisController mpris(&player);

    // Favoriten-Spiegel: Sterne in den Suchergebnissen aktuell halten
    QObject::connect(&library, &LibraryModel::favoritesChanged, &radioBrowser, [&radioBrowser, &library]() {
        radioBrowser.model()->setFavoriteUuids(library.favoriteUuids());
    });
    radioBrowser.model()->setFavoriteUuids(library.favoriteUuids());

    app.setOrganizationName(QStringLiteral("KDE"));
    app.setOrganizationDomain(QStringLiteral("org.kde"));
    KLocalizedString::setApplicationDomain("longwave");

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    }

    KAboutData about(QStringLiteral("longwave"),
                     i18n("Longwave"),
                     QStringLiteral(LONGWAVE_VERSION),
                     i18n("Internet radio player"),
                     KAboutLicense::GPL_V3,
                     QStringLiteral("Copyright 2026 Longwave contributors"));
    about.addCredit(QStringLiteral("Felix Häcker and the Shortwave contributors"),
                    i18n("This project is a KDE-native homage to GNOME Shortwave; "
                         "concepts were ported under GPL-3.0-or-later."));
    KAboutData::setApplicationData(about);

    QCommandLineParser parser;
    about.setupCommandLine(&parser);
    parser.process(app);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextObject(new KLocalizedContext(&engine));
    engine.rootContext()->setContextProperty(QStringLiteral("client"), &radioBrowser);
    engine.rootContext()->setContextProperty(QStringLiteral("player"), &player);
    engine.rootContext()->setContextProperty(QStringLiteral("library"), &library);
    engine.rootContext()->setContextProperty(QStringLiteral("history"), &history);

    // QML-Fehler/Warnungen explizit auf stderr ausgeben
    // (wichtig für die offscreen-Tests des Nacht-Autopilots)
    QObject::connect(&engine, &QQmlEngine::warnings, &engine, [](const QList<QQmlError> &warnings) {
        for (const QQmlError &w : warnings) {
            std::fprintf(stderr, "[longwave][qml] %s\n", qPrintable(w.toString()));
        }
    });

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("org.kde.longwave"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    // Raise() des MPRIS-Widgets: Fenster zeigen + anheben (Callback hält
    // das MPRIS-Modul frei von Qt-Quick-Abhängigkeiten, siehe mpris.h)
    mpris.setRaiseHandler([&engine]() {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0))) {
            window->show();
            window->raise();
            window->requestActivate();
        }
    });

    return app.exec();
}
