#include "cloudprovider.h"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTimer>
#include <QUrl>

namespace Cloud {
namespace {
constexpr char folderMime[] = "application/vnd.google-apps.folder";
constexpr char service[] = "https://www.googleapis.com/drive/v3/";
constexpr char uploads[] = "https://www.googleapis.com/upload/drive/v3/files";
constexpr char tokens[] = "https://oauth2.googleapis.com/token";

bool validId(const QString &id)
{
    static const QRegularExpression allowed(R"(\A[A-Za-z0-9_-]+\z)");
    return allowed.match(id).hasMatch();
}

QByteArray metadata(const QString &parent, const QString &name, const QString &type)
{
    return QJsonDocument(QJsonObject{{"name", name}, {"parents", QJsonArray{parent}},
                                     {"mimeType", type}}).toJson(QJsonDocument::Compact);
}

bool saveSession(const QString &path, const QByteArray &data)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
#ifdef Q_OS_UNIX
    if (!file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)) return false;
#endif
    return file.write(data) == data.size() && file.commit();
}
}

bool Provider::googleSignIn(bool interactive)
{
    const auto base = dataRoot();
    const QDir directory(base + "/prettypresenter/google-session");
    if (!QDir::isAbsolutePath(base) || !directory.mkpath(".") || QFileInfo(directory.path()).isSymLink())
        return fail("Could not open the local folder for Google sign-in.");
#ifdef Q_OS_UNIX
    if (!QFile::setPermissions(directory.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
        return fail("Could not protect the local folder for Google sign-in.");
#endif
    const auto client = base + "/prettypresenter/tools/google-client.json";
    const QFileInfo session(directory.filePath("desktop.json"));
    if (session.isSymLink() || (session.exists() && !session.isFile()))
        return fail("The Google sign-in file must be a regular file on this computer.");
    QByteArray newSession;
    if (!desktopSignIn(client, session.filePath(), interactive, newSession)) return false;

    // Reject damaged session files before constructing an HTTP header.
    if (googleToken_.isEmpty() || googleToken_.size() > 16384)
        return reconnect("The saved Google sign-in is invalid.");
    for (const char byte : googleToken_)
        if (byte < 33 || byte > 126) return reconnect("The saved Google sign-in is invalid.");
    QByteArray output;
    if (!googleRequest("GET", "about?fields=user(permissionId,emailAddress),storageQuota(limit,usage)", output))
        return false;
    const auto about = QJsonDocument::fromJson(output).object();
    const auto user = about.value("user").toObject();
    if (!verifyIdentity(user.value("permissionId").toString())) return false;
    if (!newSession.isEmpty() && !saveSession(session.filePath(), newSession))
        return fail("Could not save your Google sign-in on this computer.");
    account_.email = user.value("emailAddress").toString();
    const auto storage = about.value("storageQuota").toObject();
    account_.space.clear();
    if (storage.contains("limit") && storage.contains("usage")) {
        const qint64 limit = storage.value("limit").toString().toLongLong();
        const qint64 used = storage.value("usage").toString().toLongLong();
        if (limit >= 0 && used >= 0) account_.space = QLocale().formattedDataSize(qMax<qint64>(limit - used, 0));
    }
    return true;
}

bool Provider::googleRequest(const QByteArray &method, const QString &path, QByteArray &result,
                             const QByteArray &body, const QByteArray &contentType)
{
    QNetworkRequest request(path == "token" ? QUrl(tokens) : QUrl::fromEncoded(service + path.toUtf8()));
    if (method != "GET") request.setRawHeader("Content-Type", contentType);
    return transfer(request, method, body, result);
}

// Keep credentials on Google's fixed origins. Do not follow redirects or
// report reply bodies, which can include a private token or upload address.
bool Provider::transfer(QNetworkRequest request, const QByteArray &method, const QByteArray &body,
                        QByteArray &response, QIODevice *download, QUrl *uploadAddress, qint64 *receivedBytes)
{
    if (cancelled()) return fail("The transfer was canceled.");
    const auto url = request.url();
    const bool signingIn = url == QUrl(tokens);
    if (!signingIn) {
        if (!url.isValid() || url.scheme() != "https" || url.host() != "www.googleapis.com" ||
            url.port(443) != 443 || !url.userInfo().isEmpty() ||
            !(url.path().startsWith("/drive/v3/") || url.path().startsWith("/upload/drive/v3/files")))
            return fail("Google returned an unexpected transfer address.");
        request.setRawHeader("Authorization", "Bearer " + googleToken_);
    }
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(90000);
    if (!network_) network_ = std::make_shared<QNetworkAccessManager>();
    auto *reply = method == "GET" ? network_->get(request) : network_->sendCustomRequest(request, method, body);
    reply->setReadBufferSize(512 * 1024);
    QEventLoop loop;
    QTimer interrupt;
    QObject::connect(&interrupt, &QTimer::timeout, &loop, [this, reply] {
        if (cancelled()) reply->abort();
    });
    response.clear();
    bool failed = false;
    const auto read = [&] {
        while (!failed && reply->bytesAvailable() > 0) {
            const QByteArray bytes = reply->read(128 * 1024);
            if (bytes.isEmpty()) break;
            if (download) failed = download->write(bytes) != bytes.size();
            else if (response.size() + bytes.size() > 16 * 1024 * 1024) failed = true;
            else response += bytes;
        }
        if (failed && !reply->isFinished()) reply->abort();
    };
    QObject::connect(reply, &QNetworkReply::readyRead, &loop, read);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    interrupt.start(200);
    if (!reply->isFinished()) loop.exec();
    read();
    reply->deleteLater();
    if (cancelled()) return fail("The transfer was canceled.");
    if (failed) return fail(download ? "Could not save the download. Check the available space on this computer."
                                     : "Google Drive returned too much information for one request.");
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 308 && receivedBytes && reply->error() == QNetworkReply::NoError) {
        // For a partial upload Google reports the last byte received, inclusive.
        static const QRegularExpression pattern(R"(\Abytes=0-([0-9]{1,18})\z)");
        auto range = pattern.match(QString::fromLatin1(reply->rawHeader("Range")));
        if (!range.hasMatch()) return fail("Google Drive did not confirm the uploaded data.");
        *receivedBytes = range.captured(1).toLongLong() + 1;
        return true;
    }
    if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
        if (signingIn && (status == 400 || status == 401))
            return reconnect("Google rejected the sign-in. Check google-client.json.");
        if (status == 401) return reconnect("Your Google Drive sign-in has expired.");
        if (status == 403) return fail("Google Drive refused the request. Check the folder permissions and available space.");
        if (status == 404 || status == 412) return fail("The item has changed or moved on Google Drive.");
        return fail("Google Drive did not complete the request. Check your connection and try again.");
    }
    if (uploadAddress) *uploadAddress = QUrl::fromEncoded(reply->rawHeader("Location"), QUrl::StrictMode);
    return true;
}

bool Provider::googleChildren(const QString &id, QList<Item> &items, const QString &name)
{
    QString query = "'" + id + "' in parents and trashed = false";
    if (!name.isEmpty()) {
        auto escaped = name;
        escaped.replace("'", "\\'");
        query += " and name = '" + escaped + "'";
    }
    QString next;
    QSet<QString> pages;
    do {
        QString path = "files?pageSize=1000&fields=nextPageToken,incompleteSearch,files(id,name,mimeType,size,modifiedTime,version)&q="
                     + QString::fromLatin1(QUrl::toPercentEncoding(query));
        if (!next.isEmpty()) path += "&pageToken=" + QString::fromLatin1(QUrl::toPercentEncoding(next));
        QByteArray bytes;
        if (!googleRequest("GET", path, bytes)) return false;
        const auto response = QJsonDocument::fromJson(bytes).object();
        if (!response.value("files").isArray() || response.value("incompleteSearch").toBool())
            return fail("Google Drive did not return the complete folder listing.");
        for (const auto &value : response.value("files").toArray()) {
            const auto child = value.toObject();
            Item item;
            item.id = child.value("id").toString();
            item.entry.name = child.value("name").toString();
            const auto type = child.value("mimeType").toString();
            item.folder = type == folderMime;
            item.blocked = type.startsWith("application/vnd.google-apps.");
            const auto version = child.value("version").toString();
            if (!validId(item.id) || item.entry.name.isEmpty() || type.isEmpty() || (!item.blocked && version.isEmpty()))
                return fail("Google Drive returned incomplete information about an item.");
            if (!name.isEmpty() && name != item.entry.name) continue;
            item.entry.revision = item.id + "/" + version;
            item.entry.size = child.value("size").toString("-1").toLongLong();
            item.entry.modified = QDateTime::fromString(child.value("modifiedTime").toString(), Qt::ISODateWithMs);
            items.append(item);
        }
        next = response.value("nextPageToken").toString();
        if (pages.contains(next)) return fail("Google Drive repeated a page of results.");
        pages.insert(next);
    } while (!next.isEmpty());
    return true;
}

bool Provider::googleCreate(const QString &parent, const QString &name, QString &id)
{
    QByteArray bytes;
    if (!googleRequest("POST", "files?fields=id", bytes, metadata(parent, name, folderMime))) return false;
    id = QJsonDocument::fromJson(bytes).object().value("id").toString();
    return validId(id) || fail("Google Drive did not confirm the new folder.");
}

bool Provider::googleDownload(const Item &file, const QString &path)
{
    QSaveFile destination(path);
    if (!destination.open(QIODevice::WriteOnly))
        return fail("Could not open a local file for the Google Drive download.");
    QNetworkRequest request(QUrl(service + QString("files/") + file.id + "?alt=media"));
    QByteArray response;
    if (!transfer(request, "GET", {}, response, &destination)) return false;
    if (file.entry.size >= 0 && destination.pos() != file.entry.size)
        return fail("The download of “" + file.entry.name + "” has a different size than expected.");
    return destination.commit() || fail("Could not finish saving the Google Drive download on this computer.");
}

bool Provider::googleUpload(const QString &id, const QString &name, const QString &path)
{
    QFile source(path);
    if (!QFileInfo(path).isFile() || !source.open(QIODevice::ReadOnly))
        return fail("Could not open “" + name + "” for upload.");
    const auto size = source.size();
    const QString target = id.isEmpty() ? QString(uploads) : uploads + QString("/") + id;
    QNetworkRequest start(QUrl(target + "?uploadType=resumable&fields=id,size"));
    start.setRawHeader("Content-Type", "application/json; charset=UTF-8");
    start.setRawHeader("X-Upload-Content-Length", QByteArray::number(size));
    start.setRawHeader("X-Upload-Content-Type", "application/octet-stream");
    const auto fields = id.isEmpty() ? metadata(folderId_, name, "application/octet-stream") : QByteArray("{}");
    QUrl address;
    QByteArray response;
    if (!transfer(start, id.isEmpty() ? "POST" : "PATCH", fields, response, nullptr, &address)) return false;
    if (!address.isValid() || !address.path().startsWith("/upload/drive/v3/files"))
        return fail("Google Drive did not supply an upload address.");

    // A snapshot can be much larger than a normal batch of changes. Keep
    // one chunk in memory and advance only as far as Google acknowledges.
    constexpr qint64 chunkSize = 4 * 1024 * 1024;
    qint64 offset = 0;
    for (;;) {
        const auto count = qMin(chunkSize, size - offset);
        if (!source.seek(offset)) return fail("Could not read the file for upload.");
        const auto bytes = source.read(count);
        if (bytes.size() != count) return fail("Could not read all of “" + name + "”.");
        QNetworkRequest part(address);
        part.setRawHeader("Content-Type", "application/octet-stream");
        if (size > 0)
            part.setRawHeader("Content-Range", "bytes " + QByteArray::number(offset) + "-"
                              + QByteArray::number(offset + count - 1) + "/" + QByteArray::number(size));
        qint64 received = -1;
        if (!transfer(part, "PUT", bytes, response, nullptr, nullptr, &received)) return false;
        if (received == -1) {
            const auto saved = QJsonDocument::fromJson(response).object();
            const auto savedId = saved.value("id").toString();
            return (offset + count == size && validId(savedId) && (id.isEmpty() || id == savedId)
                    && saved.value("size").toString() == QString::number(size))
                || fail("Google Drive did not confirm the upload of “" + name + "”.");
        }
        if (received <= offset || received > offset + count || received >= size)
            return fail("Google Drive did not confirm the expected part of the upload.");
        offset = received;
    }
}
}
