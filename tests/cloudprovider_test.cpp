#include "cloudprovider.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdio>
#include <cstring>

namespace {
bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

struct Response {
    QByteArray data;
    int status = 200;
    QByteArray header = {};
    QByteArray value = {};
};

class Reply final : public QNetworkReply {
public:
    Reply(const QNetworkRequest &request, const Response &response, QObject *parent)
        : QNetworkReply(parent), bytes(response.data)
    {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, response.status);
        if (!response.header.isEmpty()) setRawHeader(response.header, response.value);
        open(QIODevice::ReadOnly);
        QTimer::singleShot(0, this, [this] {
            if (isFinished()) return;
            setFinished(true);
            emit readyRead();
            emit finished();
        });
    }

    void abort() override {
        if (isFinished()) return;
        setFinished(true);
        emit finished();
    }
    qint64 bytesAvailable() const override {
        return bytes.size() + QNetworkReply::bytesAvailable();
    }

protected:
    qint64 readData(char *output, qint64 length) override {
        if (bytes.isEmpty()) return -1;
        const auto count = qMin(qint64(bytes.size()), length);
        std::memcpy(output, bytes.constData(), size_t(count));
        bytes.remove(0, count);
        return count;
    }

private:
    QByteArray bytes;
};

class Google final : public QNetworkAccessManager {
public:
    QList<Response> responses;
    QList<QNetworkRequest> requests;
    QList<QByteArray> bodies;
    void send(const QByteArray &data) { responses.append(Response{data}); }

protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &request, QIODevice *body) override
    {
        requests.append(request);
        bodies.append(body ? body->readAll() : QByteArray());
        return new Reply(request, responses.isEmpty() ? Response{"", 503} : responses.takeFirst(), this);
    }
};
}

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Check failed on line %d: %s\n", __LINE__, #expression); return 1; \
} } while (false)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir root;
    CHECK(root.isValid());
    CHECK(QDir(root.path()).mkpath("prettypresenter/tools"));
    CHECK(QDir(root.path()).mkpath("prettypresenter/google-session"));
    const auto tools = root.filePath("prettypresenter/tools/");
    const auto credentials = tools + "google-client.json";
    const auto session = root.filePath("prettypresenter/google-session/desktop.json");
    const auto target = root.filePath("download.sqlite");
    const auto source = root.filePath("upload.sqlite");

    auto google = std::make_shared<Google>();
    Cloud::Account account;
    account.provider = "Google Drive";
    account.folder = "../elsewhere";
    bool found = true;
    Cloud::Provider invalid(account, google, root.path());
    CHECK(!invalid.connectDrive(false, found) && !found && !invalid.createFolder());
    account.folder = "Pretty Presenter";
    Cloud::Provider drive(account, google, root.path());
    CHECK(!drive.connectDrive(false, found) && drive.needsSignIn());
    CHECK(writeFile(credentials, R"({"installed":{"client_id":"test.apps.googleusercontent.com","client_secret":"example"}})"));
    CHECK(writeFile(session, R"({"client_id":"test.apps.googleusercontent.com","refresh_token":"private","scope":"https://www.googleapis.com/auth/drive"})"));
    CHECK(!drive.connectDrive(false, found) && drive.needsSignIn());
    CHECK(google->requests.isEmpty());
    CHECK(writeFile(session, R"({"client_id":"test.apps.googleusercontent.com","refresh_token":"private","scope":"https://www.googleapis.com/auth/drive.file"})"));

    const QByteArray identity = R"({"user":{"permissionId":"owner","emailAddress":"test@example.com"},"storageQuota":{"limit":"5000","usage":"20"}})";
    const QByteArray folder = R"({"files":[{"id":"folder","name":"Pretty Presenter","mimeType":"application/vnd.google-apps.folder"}]})";
    const QByteArray empty = R"({"files":[]})";
    const QByteArray entry = R"({"files":[{"id":"music","name":"music.sqlite","mimeType":"application/octet-stream","version":"6","size":"5"}]})";
    google->send(R"({"access_token":"new","expires_in":3600,"scope":"https://www.googleapis.com/auth/drive.file"})");
    google->send(identity);
    google->send(empty);
    CHECK(drive.connectDrive(false, found) && !found && !drive.hasFolder());
    CHECK(google->requests.size() == 3 && !google->requests.first().hasRawHeader("Authorization"));
    CHECK(google->requests.first().url() == QUrl("https://oauth2.googleapis.com/token"));
    CHECK(google->bodies.first().contains("grant_type=refresh_token"));
    CHECK(google->requests.last().rawHeader("Authorization") == "Bearer new");
    CHECK(readFile(session).contains("access_token"));
#ifdef Q_OS_UNIX
    CHECK(!(QFile::permissions(session) & (QFile::ReadGroup | QFile::ReadOther)));
#endif
    CHECK(drive.account().identity == "owner" && !drive.account().space.isEmpty());
    google->send(empty);
    google->send(R"({"id":"folder"})");
    CHECK(drive.createFolder() && drive.hasFolder() && drive.account().folderIdentity == "folder");
    CHECK(google->bodies.last().contains("Pretty Presenter"));
    CHECK(!drive.upload("../invalid", source, {}));
    CHECK(!drive.download("bad/path", target));

    QList<Cloud::Entry> entries;
    google->send(R"({"files":[],"nextPageToken":"a+b"})");
    google->send(entry);
    CHECK(drive.list(entries) && entries.size() == 1 && entries.first().revision == "music/6");
    CHECK(google->requests.last().url().toEncoded().contains("pageToken=a%2Bb"));
    google->send(R"({"files":[],"incompleteSearch":true})");
    CHECK(!drive.list(entries) && entries.isEmpty());
    google->send(entry);
    CHECK(!drive.upload("music.sqlite", source, "music/4"));
    google->send(entry);
    CHECK(!drive.trash("music.sqlite", {}));

    CHECK(writeFile(target, "previous"));
    google->send(entry);
    google->send("bad");
    CHECK(!drive.download("music.sqlite", target) && readFile(target) == "previous");
    google->send(entry);
    google->send("music");
    CHECK(drive.download("music.sqlite", target) && readFile(target) == "music");
    CHECK(google->requests.last().url().path() == "/drive/v3/files/music");

    // A snapshot spans two requests. No authorization leaves the Google origin.
    const QByteArray first(4194304, 'x');
    CHECK(writeFile(source, first + "end"));
    google->send(empty);
    google->responses.append(Response{"", 200, "Location", "https://example.com/upload/drive/v3/files"});
    CHECK(!drive.upload("new.sqlite", source, {}));
    CHECK(google->requests.last().url().host() == "www.googleapis.com");
    google->send(empty);
    google->responses.append(Response{"", 200, "Location", "https://www.googleapis.com/upload/drive/v3/files?upload_id=test"});
    google->responses.append(Response{"", 308, "Range", "bytes=0-4194303"});
    google->send(R"({"id":"saved","size":"4194307"})");
    CHECK(drive.upload("new.sqlite", source, {}));
    CHECK(google->bodies.at(google->bodies.size() - 2) == first && google->bodies.last() == "end");
    CHECK(google->requests.last().rawHeader("Content-Range") == "bytes 4194304-4194306/4194307");
    google->send(entry);
    google->send(R"({"trashed":true})");
    CHECK(drive.trash("music.sqlite", "music/6"));
    const auto calls = google->requests.size();
    drive.setCancellationCheck([] { return true; });
    CHECK(!drive.list(entries) && google->requests.size() == calls);

    Cloud::Provider resume(drive.account(), google, root.path());
    google->send(R"({"user":{"permissionId":"other"}})");
    CHECK(!resume.connectDrive(false, found) && resume.needsSignIn() && !resume.createFolder());
    google->send(identity);
    google->send(empty);
    CHECK(!resume.connectDrive(false, found) && resume.needsSignIn() && !resume.createFolder());
    google->send(identity);
    google->send(R"({"files":[{"id":"other","name":"Pretty Presenter","mimeType":"application/vnd.google-apps.folder"}]})");
    CHECK(!resume.connectDrive(false, found) && resume.needsSignIn());
    google->send(identity);
    google->send(folder);
    CHECK(resume.connectDrive(false, found) && found && !resume.needsSignIn());
    google->responses.append(Response{"private", 401});
    CHECK(!resume.list(entries) && resume.needsSignIn() && !resume.error().contains("private"));
    CHECK(google->responses.isEmpty());

    account.provider = "Proton Drive";
    Cloud::Provider proton(account, nullptr, root.path());
    CHECK(!proton.connectDrive(false, found) && proton.needsSignIn());
#ifdef Q_OS_OPENBSD
    CHECK(proton.error().contains("OpenBSD"));
#elif defined(Q_OS_UNIX)
    const auto helper = tools + "proton-drive";
    CHECK(writeFile(helper, R"shell(#!/bin/sh
set -eu
cd "${0%/*}"
test "$PROTON_DRIVE_CACHE_DIR" = "${0%/tools/*}/cache/proton-drive"
test -d "$PROTON_DRIVE_CACHE_DIR"
test "$1" = filesystem
case "$2" in
  info)
    test "$3" = /my-files
    echo '{"uid":"account","ownedBy":{"email":"test@example.com"}}' ;;
  list)
    if test "$3" = /my-files; then
      echo '[{"name":{"ok":true,"value":"Pretty Presenter"},"type":"folder","uid":"folder"}]'
    elif test -f music; then
      echo '[{"name":{"ok":true,"value":"music.sqlite"},"type":"file","uid":"song","activeRevision":{"uid":"r","claimedSize":5}}]'
    else
      echo '[]'
    fi ;;
  upload)
    test "$3" = --skip-thumbnails
    test "$5" = /my-files/folder
    test "${4##*/}" = music.sqlite
    cp "$4" music
    echo '{"failedItems":0,"transferredItems":1}' ;;
  download)
    test "$3" = /my-files/song
    cp music "$4/music.sqlite"
    echo '{"failedItems":0,"transferredItems":1}' ;;
  trash)
    test "$3" = /my-files/song
    rm music
    echo '[{"ok":true}]' ;;
  *) exit 1 ;;
esac
)shell"));
    CHECK(QFile::setPermissions(helper, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    CHECK(proton.connectDrive(false, found) && found && proton.account().identity == "account");
    CHECK(proton.list(entries) && entries.isEmpty());
    CHECK(writeFile(source, "song1"));
    CHECK(proton.upload("music.sqlite", source, {}));
    CHECK(proton.list(entries) && entries.size() == 1 && entries.first().size == 5);
    CHECK(!proton.upload("music.sqlite", source, {}));
    CHECK(proton.download("music.sqlite", target) && readFile(target) == "song1");
    CHECK(proton.trash("music.sqlite", entries.first().revision));
    CHECK(proton.list(entries) && entries.isEmpty());
#endif
    return 0;
}
