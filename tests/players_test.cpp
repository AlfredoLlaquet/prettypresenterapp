#include "players.h"
#include "../extension/channel.h"

#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QTemporaryDir>
#include <QThread>

#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusMessage>
#include <QtDBus/QDBusObjectPath>

namespace {
const auto path = QStringLiteral("/org/mpris/MediaPlayer2");
const auto service = QStringLiteral("org.mpris.MediaPlayer2.PrettyTest.instance_123");
}

class TestPlayer : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playback)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(qlonglong Position READ position)
public:
    bool playing = true;
    int index = 0;
    QString playback() const { return playing ? "Playing" : "Paused"; }
    qlonglong position() const { return 7890000; }
    QVariantMap metadata() const
    {
        return {{"xesam:title", index ? "The Second Song" : "The First Song"},
                {"xesam:artist", QStringList{"First Artist", "Second Artist"}},
                {"xesam:album", "The Test Album"},
                {"xesam:contentCreated", "1998-06-07"},
                {"xesam:genre", QStringList{"Rock", "Punk"}},
                {"mpris:artUrl", "https://example.test/cover.png"},
                {"mpris:length", qlonglong(211000000)},
                {"mpris:trackid", QVariant::fromValue(QDBusObjectPath(index ? "/two" : "/one"))}};
    }

public slots:
    void Next() { index = 1; announce(); }
    void Previous() { index = 0; announce(); }
    void PlayPause() { playing = !playing; announce(); }

private:
    void announce()
    {
        auto event = QDBusMessage::createSignal(path, "org.freedesktop.DBus.Properties",
                                               "PropertiesChanged");
        event << QString("org.mpris.MediaPlayer2.Player")
              << QVariantMap{{"Metadata", metadata()}, {"PlaybackStatus", playback()}}
              << QStringList();
        QDBusConnection::sessionBus().send(event);
    }
};
#include "players_test.moc"
#endif

template<typename Predicate>
bool eventually(Predicate predicate)
{
    QElapsedTimer elapsed;
    elapsed.start();
    while (!predicate() && elapsed.elapsed() < 8000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        QThread::msleep(10);
    }
    return predicate();
}

#define CHECK(expression) do { if (!(expression)) { \
    qCritical() << "The playback test failed on line" << __LINE__ << #expression; \
    return 1; } } while (false)

int main(int argc, char **argv)
{
    // Use a separate socket name even if the desktop app is already running.
    QTemporaryDir home;
    CHECK(home.isValid());
    qputenv("HOME", home.path().toUtf8());
    qputenv("USERPROFILE", home.path().toUtf8());
    QCoreApplication app(argc, argv);

#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qWarning() << "Start this test with dbus-run-session.";
        return 77;
    }
    if (app.arguments().contains("--serve")) {
        TestPlayer serviceObject;
        CHECK(bus.registerObject(path, &serviceObject,
                                 QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots));
        CHECK(bus.registerService(service));
        return app.exec();
    }
#endif

    Players players;
    Track current;
    QObject::connect(&players, &Players::problem, [](const QString &error) { qWarning() << error; });
    QObject::connect(&players, &Players::changed, [&](const Track &track) { current = track; });
    players.setPreferred("PrettyTest");
    players.start();

#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    QProcess fixture;
    fixture.setProcessChannelMode(QProcess::ForwardedChannels);
    fixture.start(QCoreApplication::applicationFilePath(), {"--serve"});
    CHECK(fixture.waitForStarted(8000));
    CHECK(eventually([&] { return current.title == "The First Song"; }));
    CHECK(current.source == "PrettyTest" && players.sources().contains("PrettyTest"));
    CHECK(current.playing && current.positionMs == 7890 && current.durationMs == 211000);
    CHECK(current.year == "1998-06-07" && current.genre == "Rock, Punk");
    CHECK(current.artist == "First Artist, Second Artist" && current.album == "The Test Album");
    CHECK(current.artUrl == "https://example.test/cover.png" && current.id == "/one");
    players.control("PlayPause");
    CHECK(eventually([&] { return current.valid() && !current.playing; }));
    players.control("Next");
    CHECK(eventually([&] { return current.id == "/two" && !current.playing; }));
    players.control("Previous");
    CHECK(eventually([&] { return current.id == "/one"; }));
    players.control("PlayPause");
    CHECK(eventually([&] { return current.playing; }));
#endif

    QLocalSocket tab;
    tab.connectToServer(musicChannel());
    CHECK(tab.waitForConnected(5000));
    const auto sample = QJsonDocument(QJsonObject{
        {"title", "Song from the browser"}, {"artist", "The Artists"}, {"playing", true},
        {"durationMs", 200000}, {"positionMs", 12900}, {"artUrl", "file:///private.txt"}});
    tab.write(sample.toJson(QJsonDocument::Compact) + '\n');
    players.setPreferred("YouTube Music");
    CHECK(eventually([&] { return current.title == "Song from the browser"; }));
    CHECK(current.artUrl.isEmpty() && current.positionMs == 12900);
    players.control("Next");
    CHECK(eventually([&] { return tab.canReadLine(); }));
    CHECK(QJsonDocument::fromJson(tab.readLine()).object().value("action").toString() == "Next");
    tab.close();
    CHECK(eventually([&] { return !current.valid(); }));

    const auto option = app.arguments().indexOf("--bridge");
    if (option > 0) {
        QProcess helper;
        helper.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        helper.start(app.arguments().value(option + 1), QStringList());
        CHECK(helper.waitForStarted(8000));
        const auto packet = sample.toJson(QJsonDocument::Compact);
        const quint32 size = static_cast<quint32>(packet.size());
        auto send = [&] {
            helper.write(reinterpret_cast<const char *>(&size), sizeof(size));
            helper.write(packet);
        };
        send();
        QElapsedTimer retry;
        retry.start();
        CHECK(eventually([&] {
            if (retry.elapsed() > 900) {
                send();
                retry.restart();
            }
            return current.title == "Song from the browser";
        }));
        players.control("Previous");
        CHECK(eventually([&] { return helper.bytesAvailable() >= 4; }));
        quint32 length = 0;
        CHECK(helper.read(reinterpret_cast<char *>(&length), 4) == 4);
        CHECK(length > 0 && length < maximumMusicMessage);
        CHECK(eventually([&] { return helper.bytesAvailable() >= length; }));
        const auto command = QJsonDocument::fromJson(helper.read(length)).object();
        CHECK(command.value("action").toString() == "Previous");
        helper.closeWriteChannel();
        CHECK(helper.waitForFinished(8000) && helper.exitCode() == 0);
        CHECK(eventually([&] { return !current.valid(); }));
    }

#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    players.setPreferred("PrettyTest");
    CHECK(eventually([&] { return current.valid() && current.id == "/one"; }));
    fixture.terminate();
    CHECK(fixture.waitForFinished(8000));
    CHECK(eventually([&] { return !current.valid() && !players.sources().contains("PrettyTest"); }));
#endif
    qInfo() << "Playback changes, source selection, controls and disconnects passed.";
    return 0;
}
