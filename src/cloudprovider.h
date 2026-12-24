#pragma once

#include <QDateTime>
#include <QJsonDocument>
#include <QList>
#include <QStringList>
#include <functional>
#include <memory>
#include <utility>

class QIODevice;
class QNetworkAccessManager;
class QNetworkRequest;
class QUrl;

namespace Cloud {
struct Account {
    QString provider; // Google Drive or Proton Drive.
    QString folder;   // Relative to My Drive or My files.
    QString identity; // The service identifies the account independently of its email address.
    QString email;
    QString space;
    QString folderIdentity; // A folder recreated with the same name is a different destination.
};

struct Entry {
    QString name;
    qint64 size = 0;
    QDateTime modified;
    QString revision; // Empty if the name belongs to a folder or an unsupported document.
};

// Create and use a connection on one transfer thread. Only an explicit
// connection from Settings can ask someone to sign in through a browser.
class Provider {
public:
    virtual ~Provider() = default;
    explicit Provider(const Account &account) : account_(account) {}
    // Tests supply simulated replies and a private folder for connection files.
    Provider(const Account &account, std::shared_ptr<QNetworkAccessManager> network, const QString &dataRoot)
        : network_(std::move(network)), testRoot_(dataRoot), account_(account) {}
    void setCancellationCheck(std::function<bool()> check) { cancelled_ = std::move(check); }
    virtual bool connectDrive(bool interactive, bool &folderExists);
    virtual bool createFolder();
    virtual bool list(QList<Entry> &entries);
    virtual bool download(const QString &name, const QString &localPath);
    // An empty expected revision means the name must be unused.
    virtual bool upload(const QString &name, const QString &localPath, const QString &expectedRevision);
    virtual bool trash(const QString &name, const QString &expectedRevision);
    virtual bool hasFolder() const { return !folderId_.isEmpty(); }
    virtual bool needsSignIn() const { return needsSignIn_; }
    virtual Account account() const { return account_; }
    virtual QString error() const { return error_; }

private:
    struct Item {
        Entry entry;
        QString id;
        bool folder = false;
        bool blocked = false;
    };
    bool cancelled() const;
    bool fail(const QString &message) { error_ = message; return false; }
    bool reconnect(const QString &message) { needsSignIn_ = true; return fail(message); }
    QString dataRoot() const;
    QString executable(const QString &name) const;
    bool google() const { return account_.provider == "Google Drive"; }
    bool verifyIdentity(const QString &identity);
    bool resolveFolder(bool create, bool &exists);
    bool children(const QString &id, QList<Item> &items, const QString &name = {});
    bool findFile(const QString &name, Item &file);
    bool proton(QStringList arguments, QJsonDocument &result, bool login = false);
    bool copyFile(const QString &source, const QString &destination, qint64 size);
    bool googleSignIn(bool interactive);
    bool desktopSignIn(const QString &clientFile, const QString &session, bool interactive,
                       QByteArray &newSession);
    bool browserGrant(const QString &client, QByteArray &grant);
    bool googleChildren(const QString &id, QList<Item> &items, const QString &name);
    bool googleCreate(const QString &parent, const QString &name, QString &id);
    bool googleUpload(const QString &id, const QString &name, const QString &path);
    bool googleDownload(const Item &file, const QString &path);
    bool googleRequest(const QByteArray &method, const QString &path, QByteArray &result,
                       const QByteArray &body = {}, const QByteArray &contentType = "application/json");
    bool transfer(QNetworkRequest request, const QByteArray &method, const QByteArray &body,
                  QByteArray &response, QIODevice *download = nullptr,
                  QUrl *uploadAddress = nullptr, qint64 *receivedBytes = nullptr);

    std::function<bool()> cancelled_;
    std::shared_ptr<QNetworkAccessManager> network_;
    QString testRoot_;
    QString tool_;
    QString folderId_;
    QByteArray googleToken_;
    Account account_;
    QString error_;
    bool connected_ = false;
    bool needsSignIn_ = false;
};
}
