#pragma once

#include "storage.h"
#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QSharedPointer>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QTimer>
#include <QWidget>

// Plasma 6 on Wayland can give even a frameless Qt tool its own taskbar button.
// Ask KWin to update this instance's panel once, without installing a window rule.
inline void applyPlasmaPanelOptions(QWidget *panel)
{
    if (!QApplication::platformName().startsWith("wayland") &&
        QApplication::platformName() != "xcb") return;
    if (!qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':').contains("KDE", Qt::CaseInsensitive)
        && qEnvironmentVariableIsEmpty("KDE_FULL_SESSION")) return;

    // KWin can only see the window after Qt has presented its first frame.
    QTimer::singleShot(400, panel, [panel] {
        if (!panel->isVisible()) return;
        const auto bus = QDBusConnection::sessionBus();
        if (!bus.isConnected()) return;
        // KWin runs outside the sandbox. Flatpak's own cache has the same
        // absolute path on both sides, unlike its private temporary directory.
        const bool flatpak = qgetenv("FLATPAK_ID") == "org.thecrumbs.PrettyPresenter";
        const auto folder = flatpak ? Storage::directory() + "/cache" :
            QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        if (folder.isEmpty() || !QDir().mkpath(folder)) return;
        auto file = QSharedPointer<QTemporaryFile>::create(
            QDir(folder).filePath("pretty-presenter-XXXXXX.js"));
        if (!file->open()) return;

        // The sandbox sees a different process number from KWin. Identify
        // its single panel by the installed desktop ID and the fixed title.
        const auto match = flatpak
            ? QStringLiteral("(w.desktopFileName === 'org.thecrumbs.PrettyPresenter' || "
                             "w.resourceClass === 'org.thecrumbs.PrettyPresenter')")
            : QStringLiteral("w.pid === %1").arg(QCoreApplication::applicationPid());
        const QByteArray script = QStringLiteral(R"JS(
            for (const w of workspace.windowList()) {
                if (%1 && w.caption === "Pretty Presenter™") {
                    w.skipTaskbar = true;
                    w.keepAbove = %2;
                }
            }
        )JS").arg(match)
             .arg(panel->windowFlags().testFlag(Qt::WindowStaysOnTopHint) ? "true" : "false")
             .toUtf8();
        if (file->write(script) != script.size() || !file->flush()) return;
        file->close();

        const auto request = [](const QString &method) {
            auto message = QDBusMessage::createMethodCall("org.kde.KWin", "/Scripting",
                                                         "org.kde.kwin.Scripting", method);
            message.setAutoStartService(false);
            return message;
        };
        auto load = request("loadScript");
        load << file->fileName() << file->fileName();
        auto *loading = new QDBusPendingCallWatcher(bus.asyncCall(load, 3000), qApp);
        QObject::connect(loading, &QDBusPendingCallWatcher::finished, qApp,
                         [loading, bus, file, request] {
            QDBusPendingReply<int> id = *loading;
            loading->deleteLater();
            if (id.isError() || id.value() < 0) return;
            auto run = QDBusMessage::createMethodCall("org.kde.KWin",
                QString("/Scripting/Script%1").arg(id.value()), "org.kde.kwin.Script", "run");
            run.setAutoStartService(false);
            auto *running = new QDBusPendingCallWatcher(bus.asyncCall(run, 3000), qApp);
            QObject::connect(running, &QDBusPendingCallWatcher::finished, qApp,
                             [running, bus, file, request] {
                running->deleteLater();
                auto unload = request("unloadScript");
                unload << file->fileName();
                bus.send(unload);
            });
        });
    });
}
