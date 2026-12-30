#include "cloudprovider.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <atomic>
#include <memory>

namespace Cloud {
namespace {
constexpr char driveScope[] = "https://www.googleapis.com/auth/drive.file";

QByteArray encode(const QByteArray &bytes)
{
    return bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

QByteArray randomValue()
{
    quint32 words[8];
    QRandomGenerator::system()->fillRange(words);
    return encode(QByteArray(reinterpret_cast<const char *>(words), sizeof(words)));
}

QJsonObject readJson(const QString &filename)
{
    QFile file(filename);
    const QFileInfo info(filename);
    if (info.isSymLink() || !info.isFile() || !file.open(QIODevice::ReadOnly) || file.size() > 65536) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

// Never echo the query string, authorization code or account details.
void answer(QTcpSocket *socket, bool accepted)
{
    const QByteArray body = accepted
        ? "Pretty Presenter™ received the sign-in response. You can close this tab and return to Pretty Presenter™."
        : "This request does not match the sign-in in Pretty Presenter™.";
    const QByteArray status = accepted ? "200 OK" : "400 Bad Request";
    socket->write("HTTP/1.1 " + status + "\r\nConnection: close\r\nCache-Control: no-store\r\n"
                  "Referrer-Policy: no-referrer\r\nContent-Type: text/plain; charset=utf-8\r\n"
                  "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
    socket->disconnectFromHost();
}
}

// Google installed-app OAuth with Proof Key for Code Exchange (PKCE).
// Only the one-time challenge goes to the browser. The verifier stays here.
bool Provider::browserGrant(const QString &client, QByteArray &grant)
{
    if (cancelled()) return fail("The sign-in was canceled.");
    QTcpServer listener;
    listener.setProxy(QNetworkProxy::NoProxy);
    if (!listener.listen(QHostAddress::LocalHost, 0))
        return fail("Pretty Presenter™ could not listen for the Google sign-in response on this computer.");
    const auto redirect = "http://127.0.0.1:" + QByteArray::number(listener.serverPort()) + "/";
    const auto state = randomValue();
    const auto verifier = randomValue();
    const auto challenge = encode(QCryptographicHash::hash(verifier, QCryptographicHash::Sha256));
    const auto url = QUrl::fromEncoded("https://accounts.google.com/o/oauth2/v2/auth?response_type=code"
        "&access_type=offline&prompt=consent&client_id=" + QUrl::toPercentEncoding(client)
        + "&scope=" + QUrl::toPercentEncoding(driveScope) + "&redirect_uri=" + redirect.toPercentEncoding()
        + "&state=" + state + "&code_challenge_method=S256&code_challenge=" + challenge);

    QEventLoop loop;
    QByteArray code;
    bool answered = false;
    QTimer interrupt;
    QElapsedTimer clock;
    clock.start();
    const auto failed = std::make_shared<std::atomic_bool>(false);
    QObject::connect(&interrupt, &QTimer::timeout, &loop, [&] {
        if (failed->load() || cancelled() || clock.elapsed() >= 300000) loop.quit();
    });
    QObject::connect(&listener, &QTcpServer::newConnection, &loop, [&] {
        // Browsers sometimes open an idle connection before sending the
        // redirect. Read each connection independently and bound its lifetime.
        while (auto *socket = listener.nextPendingConnection()) {
            socket->setReadBufferSize(16384);
            QTimer::singleShot(10000, socket, &QObject::deleteLater);
            QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            QObject::connect(socket, &QTcpSocket::readyRead, &loop, [&, socket] {
                if (!socket->canReadLine()) {
                    if (socket->bytesAvailable() >= 16384) socket->abort();
                    return;
                }
                const auto parts = socket->readLine().trimmed().split(' ');
                const auto target = QUrl::fromEncoded(parts.value(1), QUrl::StrictMode);
                const QUrlQuery query(target);
                const auto states = query.allQueryItemValues("state", QUrl::FullyDecoded);
                const auto codes = query.allQueryItemValues("code", QUrl::FullyDecoded);
                if (answered || parts.size() != 3 || parts.first() != "GET" || !target.isValid()
                    || !target.isRelative() || !target.authority().isEmpty() || target.path() != "/"
                    || states.size() != 1 || states.first().toLatin1() != state) {
                    answer(socket, false);
                    return;
                }
                answered = true;
                if (!query.hasQueryItem("error") && codes.size() == 1) code = QUrl::toPercentEncoding(codes.first());
                answer(socket, true);
                listener.close();
                loop.quit();
            });
        }
    });
    interrupt.start(200);
    QMetaObject::invokeMethod(qApp, [url, failed] {
        if (!QDesktopServices::openUrl(url)) failed->store(true);
    }, Qt::QueuedConnection);
    loop.exec();
    if (cancelled()) return fail("The sign-in was canceled.");
    if (failed->load()) return fail("Pretty Presenter™ could not open your browser for Google sign-in.");
    if (!answered) return fail("Google sign-in timed out.");
    if (code.isEmpty()) return fail("Google Drive access was not granted.");
    grant = "grant_type=authorization_code&code=" + code + "&code_verifier=" + verifier
          + "&redirect_uri=" + redirect.toPercentEncoding();
    return true;
}

bool Provider::desktopSignIn(const QString &clientFile, const QString &session, bool interactive,
                             QByteArray &newSession)
{
    const auto client = readJson(clientFile).value("installed").toObject();
    const auto id = client.value("client_id").toString();
    const auto secret = client.value("client_secret").toString();
    if (!QRegularExpression(R"(\A[A-Za-z0-9_-]+\.apps\.googleusercontent\.com\z)").match(id).hasMatch()
        || !QRegularExpression(R"(\A[A-Za-z0-9_-]+\z)").match(secret).hasMatch())
        return reconnect("Put the Google Cloud desktop credentials in google-client.json. See Cloud Storage in Help.");

    QByteArray grant;
    QString refresh;
    if (interactive) {
        if (!browserGrant(id, grant)) return false;
    } else {
        const auto saved = readJson(session);
        refresh = saved.value("refresh_token").toString();
        if (saved.value("client_id").toString() != id || refresh.isEmpty() ||
            saved.value("scope").toString() != driveScope)
            return reconnect("No matching Google sign-in was found. Use the same Google desktop client on each computer.");
        if (saved.value("expires").toInteger() > QDateTime::currentSecsSinceEpoch() + 120) {
            googleToken_ = saved.value("access_token").toString().toUtf8();
            if (!googleToken_.isEmpty()) return true;
        }
        grant = "grant_type=refresh_token&refresh_token=" + QUrl::toPercentEncoding(refresh);
    }

    grant += "&client_id=" + QUrl::toPercentEncoding(id) + "&client_secret=" + QUrl::toPercentEncoding(secret);
    QByteArray result;
    if (!googleRequest("POST", "token", result, grant, "application/x-www-form-urlencoded")) return false;
    const auto response = QJsonDocument::fromJson(result).object();
    const auto access = response.value("access_token").toString();
    const auto seconds = response.value("expires_in").toInt();
    if (response.contains("refresh_token")) refresh = response.value("refresh_token").toString();
    if (access.isEmpty() || refresh.isEmpty() || seconds < 1)
        return reconnect("Google did not return a usable sign-in.");
    if (response.contains("scope") && response.value("scope").toString() != driveScope)
        return reconnect("Google returned different permissions. Use a separate Google desktop client for Pretty Presenter™.");
    const QJsonObject data{{"client_id", id}, {"access_token", access}, {"refresh_token", refresh},
                           {"scope", driveScope}, {"expires", QDateTime::currentSecsSinceEpoch() + seconds}};
    // Keep the existing session until Drive confirms the account.
    newSession = QJsonDocument(data).toJson(QJsonDocument::Compact);
    googleToken_ = access.toUtf8();
    return true;
}
}
