#include "channel.h"

#include <QCoreApplication>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>

#include <cstdio>

#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#endif

namespace {
const auto hostName = QStringLiteral("org.prettyapps.music");
const auto firefoxId = QStringLiteral("{0971e036-7b35-46e8-8193-fd36e86639ab}");

int registerBrowser(const QStringList &arguments)
{
    const QString browser = arguments.value(2);
    const QString identifier = arguments.value(3);
    const bool firefox = browser == "firefox";
    const bool chromium = browser == "chromium";
    if ((!firefox && !chromium && browser != "chrome") ||
        (!firefox && !QRegularExpression("^[a-p]{32}$").match(identifier).hasMatch())) {
        qCritical().noquote() << "Use --register firefox, --register chromium EXTENSION_ID or"
                                 " --register chrome EXTENSION_ID.";
        return 2;
    }

    QJsonObject manifest{
        {"name", hostName},
        {"description", "Pretty Music Presenter browser connection"},
        {"type", "stdio"},
        {"path", QDir::toNativeSeparators(QCoreApplication::applicationFilePath())}};
    if (firefox)
        manifest["allowed_extensions"] = QJsonArray{firefoxId};
    else
        manifest["allowed_origins"] = QJsonArray{"chrome-extension://" + identifier + "/"};

#ifdef Q_OS_WIN
    const auto location = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                          + "/" + browser;
#elif defined(Q_OS_MACOS)
    const auto location = QDir::homePath() + "/Library/Application Support/" +
                          (firefox ? "Mozilla" : chromium ? "Chromium" : "Google/Chrome") +
                          "/NativeMessagingHosts";
#else
    const auto location = firefox ? QDir::homePath() + "/.mozilla/native-messaging-hosts" :
        QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) +
        (chromium ? "/chromium" : "/google-chrome") + "/NativeMessagingHosts";
#endif

    const auto path = location + "/" + hostName + ".json";
    QSaveFile file(path);
    const QByteArray json = QJsonDocument(manifest).toJson();
    if (!QDir().mkpath(location) || !file.open(QIODevice::WriteOnly) ||
        file.write(json) != json.size() || !file.commit()) {
        qCritical().noquote() << "Could not register the browser connection in" << path
                              << file.errorString();
        return 1;
    }
#ifdef Q_OS_WIN
    const auto key = QStringLiteral("HKEY_CURRENT_USER\\Software\\") +
                     (firefox ? "Mozilla" : chromium ? "Chromium" : "Google\\Chrome") +
                     "\\NativeMessagingHosts\\" + hostName;
    QSettings registry(key, QSettings::NativeFormat);
    registry.setValue(".", QDir::toNativeSeparators(path));
    registry.sync();
    if (registry.status() != QSettings::NoError) {
        qCritical().noquote() << "The browser settings were saved in" << path
                              << "but the registry entry could not be written to" << key;
        return 1;
    }
    qInfo().noquote() << "Registered" << key;
#endif
    qInfo().noquote() << "Saved the browser connection settings in" << path;
    return 0;
}

bool sendCommand(const QByteArray &line)
{
    const auto object = QJsonDocument::fromJson(line).object();
    const auto action = object.value("action").toString();
    if (action != "PlayPause" && action != "Previous" && action != "Next")
        return true;
    const auto message = QJsonDocument(QJsonObject{{"action", action}}).toJson(QJsonDocument::Compact);
    const quint32 length = static_cast<quint32>(message.size());
    return std::fwrite(&length, sizeof(length), 1, stdout) == 1 &&
           std::fwrite(message.constData(), 1, length, stdout) == length &&
           std::fflush(stdout) == 0;
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().value(1) == "--register")
        return registerBrowser(app.arguments());

#ifdef Q_OS_WIN
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    // The browser starts a separate helper for each YouTube Music tab. Sending commands
    // through the same connection always reaches the tab that reported the song.
    QLocalSocket socket;
    socket.setReadBufferSize(maximumMusicMessage + 1);
    QObject::connect(&socket, &QLocalSocket::readyRead, &app, [&] {
        while (socket.canReadLine()) {
            if (!sendCommand(socket.readLine())) {
                socket.abort();
                return;
            }
        }
        if (socket.bytesAvailable() > maximumMusicMessage)
            socket.abort();
    });

    // A native messaging pipe can block even on Windows, where it is not a socket.
    auto *reader = QThread::create([&] {
        quint32 length = 0;
        while (std::fread(&length, sizeof(length), 1, stdin) == 1) {
            if (!length || length >= maximumMusicMessage)
                break;
            QByteArray bytes(length, Qt::Uninitialized);
            if (std::fread(bytes.data(), 1, length, stdin) != length)
                break;
            const auto update = QJsonDocument::fromJson(bytes);
            if (!update.isObject())
                continue;
            const auto line = update.toJson(QJsonDocument::Compact) + '\n';
            QMetaObject::invokeMethod(&socket, [&, line] {
                if (socket.state() == QLocalSocket::UnconnectedState)
                    socket.connectToServer(musicChannel());
                if (socket.state() == QLocalSocket::ConnectedState &&
                    socket.bytesToWrite() < maximumMusicMessage)
                    socket.write(line);
            }, Qt::QueuedConnection);
        }
        QMetaObject::invokeMethod(&app, &QCoreApplication::quit, Qt::QueuedConnection);
    });
    reader->start();
    const auto result = app.exec();
    reader->wait();
    delete reader;
    return result;
}
