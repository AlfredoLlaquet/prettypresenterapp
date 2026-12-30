#ifdef _WIN32
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#endif

#include "players.h"
#include "../extension/channel.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMap>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <utility>

#if defined(Q_OS_WIN)
#include <QFile>
#include <QTemporaryDir>
#include <QThread>
#include <chrono>
#elif defined(Q_OS_MACOS)
#include <QProcess>
#else
#include <QtDBus/QDBusArgument>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusError>
#include <QtDBus/QDBusMessage>
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtDBus/QDBusPendingReply>
#endif

namespace {
const QString browserName = QStringLiteral("YouTube Music");
using Snapshot = QMap<QString, Track>;

QString textField(const QJsonObject &item, const QString &key)
{
    return item.value(key).toString().left(2048).trimmed();
}

Track readTrack(const QJsonObject &item)
{
    Track track;
    track.title = textField(item, "title");
    track.artist = textField(item, "artist");
    track.album = textField(item, "album");
    track.year = textField(item, "year");
    track.genre = textField(item, "genre");
    track.id = textField(item, "id");
    track.playing = item.value("playing").toBool();
    track.durationMs = qMax<qint64>(0, item.value("durationMs").toInteger());
    track.positionMs = qMax<qint64>(-1, item.value("positionMs").toInteger(-1));
    const QUrl art(textField(item, "artUrl"));
    if (art.scheme() == "https" && art.userInfo().isEmpty())
        track.artUrl = art.toString();
    return track;
}
}

class PlayerState {
public:
    explicit PlayerState(Players *owner) : owner(owner) {}

    Players *owner;
    QTimer clock, update;
    QElapsedTimer elapsed;
    QString preferred, active;
    Snapshot local, browser;
    QLocalServer channel;
    QMap<QString, QLocalSocket *> connections;
    QMap<QString, qint64> received;
    quint64 browserNumber = 0;
    bool started = false;
    QString lastError;

    void choose()
    {
        if (!started)
            return;

        QString winner;
        Track current;
        int best = 0;
        auto consider = [&](const Snapshot &tracks, bool isBrowser) {
            for (auto it = tracks.cbegin(); it != tracks.cend(); ++it) {
                const Track &song = it.value();
                if (!song.valid() || (!preferred.isEmpty() && preferred != song.source))
                    continue;

                // Follow one stream, even if a browser also advertises its own media session.
                const int priority = 1 + (song.playing ? 4 : 0) +
                                     (isBrowser ? 2 : 0) + (it.key() == active ? 1 : 0);
                if (priority > best) {
                    best = priority;
                    winner = it.key();
                    current = song;
                }
            }
        };
        consider(local, false);
        consider(browser, true);
        active = winner;
        emit owner->changed(current);
    }

    void openBrowserChannel()
    {
        channel.setSocketOptions(QLocalServer::UserAccessOption);
        const auto name = musicChannel();
        if (!channel.listen(name)) {
            // A crash can leave a stale socket. Never displace a live listener.
            QLocalSocket check;
            check.connectToServer(name);
            if (check.waitForConnected(100) || !QLocalServer::removeServer(name) ||
                !channel.listen(name)) {
                emit owner->problem("The browser extension could not connect to this copy of "
                                    "Pretty Presenter™. Other players are still available.");
                return;
            }
        }
        QObject::connect(&channel, &QLocalServer::newConnection, owner, [this] {
            while (auto *socket = channel.nextPendingConnection()) {
                const auto key = QStringLiteral("browser:%1").arg(++browserNumber);
                socket->setReadBufferSize(maximumMusicMessage + 1);
                connections.insert(key, socket);
                received.insert(key, elapsed.elapsed());
                QObject::connect(socket, &QLocalSocket::disconnected, owner, [this, socket, key] {
                    connections.remove(key);
                    received.remove(key);
                    socket->deleteLater();
                    if (browser.remove(key))
                        choose();
                });
                QObject::connect(socket, &QLocalSocket::readyRead, owner, [this, socket, key] {
                    while (socket->canReadLine()) {
                        const auto message = QJsonDocument::fromJson(socket->readLine()).object();
                        Track song = readTrack(message);
                        song.source = browserName;
                        received[key] = elapsed.elapsed();
                        if (song.valid())
                            browser[key] = song;
                        else
                            browser.remove(key);
                        choose();
                    }
                    if (socket->bytesAvailable() > maximumMusicMessage)
                        socket->abort();
                });
            }
        });
    }

    void tick()
    {
        for (const auto &key : received.keys()) {
            if (elapsed.elapsed() - received.value(key) > 90000)
                connections.value(key)->abort();
        }
        poll();
    }

    void setup();
    void poll();
    void nativeControl(const QString &action);

#if defined(Q_OS_WIN)
    QThread worker;
    QObject *reader = nullptr;
    bool busy = false;
    QTemporaryDir artwork;
    ~PlayerState();
#elif defined(Q_OS_MACOS)
    QProcess monitor;
    ~PlayerState();
#else
    QSet<QString> services;
    QSet<QString> reported;
    int waiting = 0;
    bool queued = false;
    bool connected = false;
    Snapshot incoming;
    void discover();
    void complete();
#endif
};

Players::Players(QObject *parent)
    : QObject(parent), state(std::make_unique<PlayerState>(this))
{
}

Players::~Players()
{
    // Do not call back into the selector while its maps are being destroyed.
    for (auto *connection : state->connections)
        QObject::disconnect(connection, nullptr, this, nullptr);
}

void Players::start()
{
    if (state->started)
        return;
    state->started = true;
    state->elapsed.start();
    state->update.setSingleShot(true);
    state->update.setInterval(35);
    connect(&state->update, &QTimer::timeout, this, [this] { state->poll(); });
    connect(&state->clock, &QTimer::timeout, this, [this] { state->tick(); });
    state->openBrowserChannel();
    state->setup();
    state->clock.start(1000);
}

void Players::refresh()
{
    if (!state->update.isActive())
        state->update.start();
}

QStringList Players::sources() const
{
    QStringList result;
    for (const auto &song : state->local)
        result.append(song.source);
    result.append(browserName);
#ifdef Q_OS_MACOS
    result << "Music" << "Spotify";
#endif
    result.removeAll(QString());
    result.removeDuplicates();
    result.sort(Qt::CaseInsensitive);
    return result;
}

void Players::setPreferred(const QString &source)
{
    if (source != state->preferred) {
        state->preferred = source;
        state->choose();
    }
}

void Players::control(const QString &action)
{
    if (action != "Previous" && action != "PlayPause" && action != "Next")
        return;

    if (state->active.isEmpty()) {
        emit problem("No player has a current song to control.");
        return;
    }
    if (auto *socket = state->connections.value(state->active)) {
        const auto command = QJsonDocument(QJsonObject{{"action", action}});
        if (socket->write(command.toJson(QJsonDocument::Compact) + '\n') < 0)
            emit problem("The browser disconnected before the command could be sent.");
        return;
    }
    state->nativeControl(action);
    QTimer::singleShot(180, this, &Players::refresh);
}

#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
void Players::serviceChanged(const QString &, const QString &, const QString &) {}
#else

namespace {
const QString prefix = QStringLiteral("org.mpris.MediaPlayer2.");
const QString objectPath = QStringLiteral("/org/mpris/MediaPlayer2");
const QString playerInterface = QStringLiteral("org.mpris.MediaPlayer2.Player");
const QString properties = QStringLiteral("org.freedesktop.DBus.Properties");

QString playerName(const QString &service)
{
    // Firefox and Chromium append a process ID, which changes at every launch.
    auto name = service.mid(prefix.size());
    const auto instance = name.indexOf(".instance", 0, Qt::CaseInsensitive);
    if (instance > 0)
        name.truncate(instance);
    return name;
}

Track readMpris(const QString &service, const QVariantMap &values)
{
    Track song;
    song.source = playerName(service);
    const auto status = values.value("PlaybackStatus").toString();
    if (status != "Playing" && status != "Paused")
        return song;

    const auto metadata = qdbus_cast<QVariantMap>(values.value("Metadata"));
    song.playing = status == "Playing";
    song.title = metadata.value("xesam:title").toString().trimmed();
    song.artist = metadata.value("xesam:artist").toStringList().join(", ").trimmed();
    song.album = metadata.value("xesam:album").toString().trimmed();
    song.year = metadata.value("xesam:contentCreated").toString().trimmed();
    song.genre = metadata.value("xesam:genre").toStringList().join(", ").trimmed();
    song.artUrl = metadata.value("mpris:artUrl").toString();
    song.id = metadata.value("mpris:trackid").value<QDBusObjectPath>().path();
    song.durationMs = qMax<qint64>(0, metadata.value("mpris:length").toLongLong() / 1000);
    if (values.contains("Position"))
        song.positionMs = qMax<qint64>(0, values.value("Position").toLongLong() / 1000);
    return song;
}
}

void PlayerState::setup()
{
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit owner->problem("No D-Bus session is available. Start the app inside the desktop "
                            "session to follow media players. The browser extension can still connect.");
        return;
    }
    connected = true;
    bus.connect({}, objectPath, properties, "PropertiesChanged", owner, SLOT(refresh()));
    bus.connect({}, objectPath, playerInterface, "Seeked", owner, SLOT(refresh()));
    bus.connect("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                "NameOwnerChanged", owner, SLOT(serviceChanged(QString,QString,QString)));
    discover();
}

void PlayerState::discover()
{
    auto request = QDBusMessage::createMethodCall("org.freedesktop.DBus",
        "/org/freedesktop/DBus", "org.freedesktop.DBus", "ListNames");
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request, 1500),
                                             owner);
    QObject::connect(call, &QDBusPendingCallWatcher::finished, owner, [this, call] {
        QDBusPendingReply<QStringList> response = *call;
        call->deleteLater();
        if (response.isError()) {
            emit owner->problem("D-Bus did not return the list of media players. Retrying shortly.");
            QTimer::singleShot(10000, owner, [this] { discover(); });
            return;
        }
        for (const auto &name : response.value()) {
            if (name.startsWith(prefix))
                services.insert(name);
        }
        poll();
    });
}

void Players::serviceChanged(const QString &service, const QString &, const QString &newOwner)
{
    if (!service.startsWith(prefix))
        return;
    if (newOwner.isEmpty()) {
        state->services.remove(service);
        state->reported.remove(service);
        state->local.remove(service);
        state->incoming.remove(service);
    } else {
        state->services.insert(service);
    }
    refresh();
}

void PlayerState::poll()
{
    if (!connected)
        return;
    if (waiting) {
        queued = true;
        return;
    }

    incoming.clear();
    waiting = services.size();
    if (!waiting) {
        if (!local.isEmpty() || (!active.isEmpty() && !browser.contains(active))) {
            local.clear();
            choose();
        }
        return;
    }

    // GetAll gives a consistent title and position without a separate round trip per field.
    for (const auto &service : std::as_const(services)) {
        auto request = QDBusMessage::createMethodCall(service, objectPath, properties, "GetAll");
        request << playerInterface;
        auto *call = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(request, 900), owner);
        QObject::connect(call, &QDBusPendingCallWatcher::finished, owner, [this, call, service] {
            QDBusPendingReply<QVariantMap> response = *call;
            call->deleteLater();
            if (services.contains(service)) {
                if (!response.isError()) {
                    reported.remove(service);
                    incoming.insert(service, readMpris(service, response.value()));
                } else {
                    if (!reported.contains(service)) {
                        reported.insert(service);
                        emit owner->problem("Waiting for " + playerName(service) +
                                            " to report its current song. Other players continue.");
                        if (local.contains(service))
                            incoming.insert(service, local.value(service));
                    }
                }
            }
            if (--waiting == 0)
                complete();
        });
    }
}

void PlayerState::complete()
{
    local.swap(incoming);
    choose();
    if (queued) {
        queued = false;
        update.start();
    }
}

void PlayerState::nativeControl(const QString &action)
{
    auto request = QDBusMessage::createMethodCall(active, objectPath, playerInterface, action);
    auto *call = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(request, 3000), owner);
    QObject::connect(call, &QDBusPendingCallWatcher::finished, owner, [this, call] {
        if (call->isError())
            emit owner->problem("The media player did not confirm the command. " +
                                call->error().message());
        call->deleteLater();
    });
}
#endif

#ifdef Q_OS_MACOS
namespace {
// Use one automation process for many updates. An unavailable player must never be launched.
const auto monitorScript = QStringLiteral(R"JS(
ObjC.import('AppKit')
const output = $.NSFileHandle.fileHandleWithStandardOutput
const providers = [
    {name: "Music", bundle: "com.apple.Music"},
    {name: "Spotify", bundle: "com.spotify.client"}
]
function optional(read, fallback) {
    try { return read() ?? fallback } catch (error) { return fallback }
}
function current(provider) {
    if (!$.NSRunningApplication.runningApplicationsWithBundleIdentifier(provider.bundle).count)
        return null
    const app = Application(provider.bundle)
    const status = app.playerState()
    if (status !== 'playing' && status !== 'paused') return null
    const song = app.currentTrack
    const spotify = provider.name === 'Spotify'
    const duration = optional(() => song.duration(), 0)
    return {
        source: provider.name,
        title: song.name(),
        artist: optional(() => song.artist(), ''),
        album: optional(() => song.album(), ''),
        year: spotify ? '' : optional(() => String(song.year()), ''),
        genre: spotify ? '' : optional(() => song.genre(), ''),
        id: optional(() => String(spotify ? song.id() : song.persistentID()), ''),
        playing: status === 'playing',
        durationMs: Math.round(duration * (spotify ? 1 : 1000)),
        positionMs: optional(() => Math.round(app.playerPosition() * 1000), -1),
        artUrl: spotify ? optional(() => song.artworkUrl(), '') : ''
    }
}
for (let sample = 0; sample < 900; ++sample) {
    const tracks = [], unavailable = []
    for (const provider of providers) {
        try {
            const song = current(provider)
            if (song) tracks.push(song)
        } catch (error) {
            unavailable.push(provider.name)
        }
    }
    const message = JSON.stringify({tracks, unavailable}) + '\n'
    output.writeData($(message).dataUsingEncoding($.NSUTF8StringEncoding))
    delay(1)
}
)JS");
}

PlayerState::~PlayerState()
{
    QObject::disconnect(&monitor, nullptr, owner, nullptr);
    if (monitor.state() != QProcess::NotRunning) {
        monitor.kill();
        monitor.waitForFinished(1500);
    }
}

void PlayerState::setup()
{
    QObject::connect(&monitor, &QProcess::readyReadStandardOutput, owner, [this] {
        while (monitor.canReadLine()) {
            const auto response = QJsonDocument::fromJson(monitor.readLine());
            if (!response.isObject())
                continue;
            Snapshot tracks;
            const auto object = response.object();
            for (const auto &entry : object.value("tracks").toArray()) {
                const auto item = entry.toObject();
                auto song = readTrack(item);
                song.source = item.value("source").toString();
                tracks[song.source] = song;
            }
            QStringList unavailable;
            for (const auto &entry : object.value("unavailable").toArray())
                unavailable.append(entry.toString());
            const QString error = unavailable.join(" and ");
            if (!error.isEmpty() && error != lastError)
                emit owner->problem("Could not read " + error + ". Check Automation under "
                                    "Privacy & Security in System Settings. Other players continue.");
            lastError = error;
            local.swap(tracks);
            choose();
        }
    });
    QObject::connect(&monitor, &QProcess::finished, owner, [this](int code, QProcess::ExitStatus) {
        if (code && lastError != "process") {
            lastError = "process";
            emit owner->problem("The Mac music reader stopped. Retrying automatically.");
            local.clear();
            choose();
        }
    });
    poll();
}

void PlayerState::poll()
{
    if (monitor.state() == QProcess::NotRunning)
        monitor.start("/usr/bin/osascript", {"-l", "JavaScript", "-e", monitorScript});
}

void PlayerState::nativeControl(const QString &action)
{
    const QString application = active == "Music" ? "Music" : "Spotify";
    const QString command = action == "Next" ? "next track" :
                            action == "Previous" ? "previous track" : "playpause";
    const auto script = QStringLiteral("if application \"%1\" is running then tell application "
                                       "\"%1\" to %2").arg(application, command);
    auto *call = new QProcess(owner);
    QObject::connect(call, &QProcess::finished, owner, [this, call](int code, QProcess::ExitStatus) {
        if (code)
            emit owner->problem("The music player did not confirm the command. "
                                "Check Automation in System Settings.");
        call->deleteLater();
    });
    call->start("/usr/bin/osascript", {"-e", script});
}
#endif

#ifdef Q_OS_WIN
namespace {
using namespace winrt::Windows::Media::Control;
using namespace std::chrono;
using MediaSession = GlobalSystemMediaTransportControlsSession;
using SessionManager = GlobalSystemMediaTransportControlsSessionManager;
using SessionStatus = GlobalSystemMediaTransportControlsSessionPlaybackStatus;

template<class Operation>
auto waitForPlayer(const Operation &operation)
{
    if (operation.wait_for(milliseconds(1800)) == winrt::Windows::Foundation::AsyncStatus::Started) {
        operation.Cancel();
        throw winrt::hresult_error(HRESULT_FROM_WIN32(ERROR_TIMEOUT));
    }
    return operation.GetResults();
}

QString asString(const winrt::hstring &value)
{
    return QString::fromWCharArray(value.c_str(), static_cast<int>(value.size())).trimmed();
}

QString cacheThumbnail(const GlobalSystemMediaTransportControlsSessionMediaProperties &metadata,
                       const QString &path)
{
    using namespace winrt::Windows::Storage::Streams;
    const auto reference = metadata.Thumbnail();
    if (!reference)
        return {};
    auto stream = waitForPlayer(reference.OpenReadAsync());
    const auto size = stream.Size();
    if (!size || size > 8388608)
        return {};
    const auto length = static_cast<uint32_t>(size);
    Buffer buffer(length);
    const auto bytes = waitForPlayer(stream.ReadAsync(buffer, length, InputStreamOptions::None));
    QFile file(path);
    if (bytes.Length() != length || !file.open(QIODevice::WriteOnly) ||
        file.write(reinterpret_cast<const char *>(bytes.data()), length) != length)
        return {};
    file.close();
    return QUrl::fromLocalFile(path).toString();
}

struct SessionReader : QObject {
    bool initialized = false;
    SessionManager sessions{nullptr};
    QMap<QString, MediaSession> available;
    QMap<QString, QString> covers;

    ~SessionReader() override
    {
        available.clear();
        sessions = nullptr;
        if (initialized)
            winrt::uninit_apartment();
    }

    Snapshot read(const QString &directory, QStringList &errors)
    {
        if (!initialized) {
            winrt::init_apartment();
            initialized = true;
        }
        if (!sessions)
            sessions = waitForPlayer(SessionManager::RequestAsync());
        if (!sessions)
            throw winrt::hresult_error(E_ACCESSDENIED);

        QMap<QString, MediaSession> found;
        QMap<QString, int> counts;
        Snapshot tracks;
        for (const auto &session : sessions.GetSessions()) {
            try {
                Track song;
                song.source = asString(session.SourceAppUserModelId());
                const auto key = QStringLiteral("%1/%2").arg(song.source)
                                         .arg(++counts[song.source]);
                const auto playback = session.GetPlaybackInfo();
                if (!playback)
                    continue;
                const auto status = playback.PlaybackStatus();
                if (status == SessionStatus::Playing || status == SessionStatus::Paused) {
                    const auto details = waitForPlayer(session.TryGetMediaPropertiesAsync());
                    if (!details)
                        continue;
                    song.playing = status == SessionStatus::Playing;
                    song.title = asString(details.Title());
                    song.artist = asString(details.Artist());
                    song.album = asString(details.AlbumTitle());
                    if (const auto genres = details.Genres()) {
                        for (const auto &genre : genres) {
                            if (!song.genre.isEmpty()) song.genre += ", ";
                            song.genre += asString(genre);
                        }
                    }
                    if (song.artist.isEmpty())
                        song.artist = asString(details.AlbumArtist());

                    const auto timeline = session.GetTimelineProperties();
                    if (timeline) {
                        auto position = timeline.Position() - timeline.StartTime();
                        const auto length = timeline.EndTime() - timeline.StartTime();
                        if (song.playing && timeline.LastUpdatedTime().time_since_epoch().count()) {
                            const auto rate = playback.PlaybackRate();
                            const auto age = winrt::clock::now() - timeline.LastUpdatedTime();
                            if (age.count() > 0 && age < hours(24))
                                position += duration_cast<winrt::Windows::Foundation::TimeSpan>(
                                    age * (rate ? rate.Value() : 1.0));
                        }
                        if (length.count() > 0) {
                            song.durationMs = duration_cast<milliseconds>(length).count();
                            song.positionMs = qBound<qint64>(0, duration_cast<milliseconds>(position).count(),
                                                           song.durationMs);
                        }
                    }

                    if (!directory.isEmpty() && song.valid()) {
                        const auto identity = (key + '\n' + song.artist + '\n' + song.title +
                                               '\n' + song.album).toUtf8();
                        const auto token = QString::fromLatin1(
                            QCryptographicHash::hash(identity, QCryptographicHash::Sha256).toHex());
                        if (!covers.contains(token)) {
                            if (covers.size() >= 32) {
                                QFile::remove(QUrl(covers.first()).toLocalFile());
                                covers.erase(covers.begin());
                            }
                            try {
                                covers.insert(token, cacheThumbnail(details, directory + "/" + token));
                            } catch (const winrt::hresult_error &) {
                                covers.insert(token, QString());
                            }
                        }
                        song.artUrl = covers.value(token);
                    }
                }
                found.insert(key, session);
                tracks.insert(key, song);
            } catch (const winrt::hresult_error &) {
                errors << "Windows could not read one of the media players. Retrying automatically.";
            }
        }
        available.swap(found);
        return tracks;
    }

    bool send(const QString &key, const QString &action)
    {
        const auto it = available.constFind(key);
        if (it == available.cend())
            return false;
        const auto &session = it.value();
        if (action == "Next")
            return waitForPlayer(session.TrySkipNextAsync());
        if (action == "Previous")
            return waitForPlayer(session.TrySkipPreviousAsync());
        return waitForPlayer(session.TryTogglePlayPauseAsync());
    }
};
}

PlayerState::~PlayerState()
{
    worker.quit();
    worker.wait();
}

void PlayerState::setup()
{
    reader = new SessionReader;
    reader->moveToThread(&worker);
    QObject::connect(&worker, &QThread::finished, reader, &QObject::deleteLater);
    worker.start();
    poll();
}

void PlayerState::poll()
{
    if (busy)
        return;
    busy = true;
    const auto directory = artwork.isValid() ? artwork.path() : QString();
    QMetaObject::invokeMethod(reader, [this, directory] {
        auto *client = static_cast<SessionReader *>(reader);
        Snapshot tracks;
        QStringList errors;
        try {
            tracks = client->read(directory, errors);
        } catch (const winrt::hresult_error &) {
            client->sessions = nullptr;
            errors << "Windows could not supply media sessions. Retrying automatically.";
        }
        QMetaObject::invokeMethod(owner, [this, tracks, errors] {
            busy = false;
            const QString error = errors.value(0);
            if (!error.isEmpty() && error != lastError)
                emit owner->problem(error);
            lastError = error;
            local = tracks;
            choose();
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void PlayerState::nativeControl(const QString &action)
{
    QMetaObject::invokeMethod(reader, [this, key = active, action] {
        bool confirmed = false;
        try {
            confirmed = static_cast<SessionReader *>(reader)->send(key, action);
        } catch (const winrt::hresult_error &) {}
        if (!confirmed)
            QMetaObject::invokeMethod(owner, [this] {
                emit owner->problem("The Windows media player did not confirm that command.");
            }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}
#endif
