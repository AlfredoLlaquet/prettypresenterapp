#include "cloudprovider.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QThread>
#include <QUrl>

namespace Cloud {
namespace {
bool validPart(const QString &part)
{
    return !part.trimmed().isEmpty() && part != "." && part != ".." && !part.contains('/')
           && !part.contains('\\') && !part.contains(QChar::Null);
}

QDateTime fromTime(const QJsonValue &value)
{
    return QDateTime::fromString(value.toString(), Qt::ISODateWithMs);
}

QString protonPath(const QString &id)
{
    return id.isEmpty() ? QString("/my-files") : "/my-files/" + id;
}

QString verifiedValue(const QJsonValue &value)
{
    const auto object = value.toObject();
    return object.value("ok").toBool() ? object.value("value").toString() : QString();
}

}

QString Provider::dataRoot() const
{
    return testRoot_.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                               : testRoot_;
}

QString Provider::executable(const QString &name) const
{
    const auto data = dataRoot();
    QStringList paths;
    if (QDir::isAbsolutePath(data)) paths.append(QDir(data).filePath("prettypresenter/tools"));
    // Never select a program from the current working directory. Tests
    // must use only the simulated helper in their own temporary folder.
    if (testRoot_.isEmpty()) {
        for (const auto &path : qEnvironmentVariable("PATH").split(QDir::listSeparator()))
            if (QDir::isAbsolutePath(path)) paths.append(path);
#ifdef Q_OS_UNIX
        paths << "/usr/local/bin" << "/opt/homebrew/bin";
#endif
    }
    if (paths.isEmpty()) return {};
#ifdef Q_OS_WIN
    // Do not run a command script selected by PATHEXT in place of a helper.
    return QStandardPaths::findExecutable(name + ".exe", paths);
#else
    return QStandardPaths::findExecutable(name, paths);
#endif
}

bool Provider::cancelled() const
{
    return QThread::currentThread()->isInterruptionRequested() || (cancelled_ && cancelled_());
}

// Keep the helper's output private. It may include a sign-in URL.
bool Provider::proton(QStringList arguments, QJsonDocument &result, bool login)
{
    if (cancelled()) return fail("The transfer was canceled.");
    const auto cache = QDir(dataRoot()).filePath("prettypresenter/cache/proton-drive");
    if (!QDir::isAbsolutePath(cache) || !QDir().mkpath(cache))
        return fail("Cannot open the Proton Drive cache folder at " + cache + ".");
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("PROTON_DRIVE_CACHE_DIR", QDir::toNativeSeparators(cache));
    QProcess process;
    process.setProcessEnvironment(environment);
    process.setStandardInputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(tool_, arguments << "--json");
    QElapsedTimer clock;
    clock.start();
    if (!process.waitForStarted(5000))
        return reconnect("Could not start Proton Drive CLI. Check the location and permissions of proton-drive. See Cloud Storage in Help.");
    QByteArray output;
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    bool usePortal = login && executable("xdg-open").isEmpty();
#endif
    for (;;) {
        const bool finished = process.waitForFinished(150) || process.state() == QProcess::NotRunning;
        output += process.readAllStandardOutput();
        if (cancelled() || clock.elapsed() > (login ? 300000 : 900000) || output.size() > 64 * 1024 * 1024) {
            if (!finished) {
                process.kill();
                process.waitForFinished(1000);
            }
            if (cancelled()) return fail("The transfer was canceled.");
            if (output.size() > 64 * 1024 * 1024)
                return fail("The Proton Drive response was too large. Use a separate folder for Pretty Presenter™.");
            return fail("Proton Drive timed out. Check your connection and try again.");
        }
        if (finished) break;
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
        // The helper normally opens the browser itself. Inside a sandbox
        // without xdg-open, ask Qt to open Proton's sign-in page instead.
        if (usePortal && !output.isEmpty()) {
            const auto response = QJsonDocument::fromJson(output).object();
            const QUrl url(response.value("signInUrl").toString());
            if (url.scheme() == "https" && url.host() == "account.proton.me"
                && url.userInfo().isEmpty() && url.port(443) == 443) {
                usePortal = false;
                QMetaObject::invokeMethod(qApp, [url] { QDesktopServices::openUrl(url); }, Qt::QueuedConnection);
            }
        }
#endif
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (login) return reconnect("Proton sign-in failed. Check your browser and unlock your computer’s password store.");
        return fail("Proton Drive could not complete the request. Check the connection, password store, "
                    "available space and access to the folder. Reconnect in Cloud Storage if you signed out.");
    }
    if (login) return true;
    result = QJsonDocument::fromJson(output);
    return !result.isNull() || fail("Proton Drive returned an unreadable response. Check your Proton Drive CLI version.");
}

bool Provider::verifyIdentity(const QString &identity)
{
    if (identity.isEmpty()) return fail("Could not identify the account on " + account_.provider + ".");
    if (!account_.identity.isEmpty() && account_.identity != identity)
        return reconnect("The account on " + account_.provider + " has changed. Use the original account to continue.");
    account_.identity = identity;
    return true;
}

bool Provider::connectDrive(bool interactive, bool &folderExists)
{
    error_.clear();
    connected_ = false;
    needsSignIn_ = false;
    googleToken_.clear();
    folderId_.clear();
    folderExists = false;
    for (const auto &part : account_.folder.split('/'))
        if (!validPart(part)) return fail("Enter a folder path such as Music/Pretty Presenter.");
    if (cancelled()) return fail("The transfer was canceled.");
    if (!google() && account_.provider != "Proton Drive") return fail("Choose a storage provider.");
#ifdef Q_OS_OPENBSD
    if (!google()) return reconnect("Proton Drive is currently unavailable on OpenBSD.");
#endif
    if (google()) {
        if (!googleSignIn(interactive)) return false;
    } else {
        tool_ = executable("proton-drive");
        if (tool_.isEmpty()) return reconnect("Install proton-drive to connect to Proton Drive. See Cloud Storage in Help.");
        QJsonDocument data;
        // Reuse a session established by Proton Drive CLI without replacing it.
        if (!proton({"filesystem", "info", "/my-files"}, data)) {
            if (!interactive) return false;
            error_.clear();
            if (!proton({"auth", "login"}, data, true) ||
                !proton({"filesystem", "info", "/my-files"}, data)) return false;
        }
        const auto root = data.object();
        if (!verifyIdentity(root.value("uid").toString())) return false;
        account_.email = root.value("ownedBy").toObject().value("email").toString();
        if (account_.email.isEmpty()) account_.email = verifiedValue(root.value("keyAuthor"));
        account_.space.clear();
    }
    connected_ = resolveFolder(false, folderExists);
    return connected_;
}

bool Provider::createFolder()
{
    bool exists = false;
    if (!connected_ || account_.identity.isEmpty())
        return fail("Connect to your drive first.");
    if (hasFolder()) return true;
    return resolveFolder(true, exists) && exists;
}

bool Provider::resolveFolder(bool create, bool &exists)
{
    exists = false;
    QString parent = google() ? "root" : QString();
    for (const auto &part : account_.folder.split('/')) {
        QList<Item> matches;
        if (!children(parent, matches, part)) return false;
        if (matches.size() > 1 || (!matches.isEmpty() && !matches.first().folder))
            return reconnect("The name “" + part + "” does not identify a single folder on " + account_.provider
                             + ". Check that the folder name is unique.");
        if (!matches.isEmpty()) {
            parent = matches.first().id;
            continue;
        }
        if (!account_.folderIdentity.isEmpty())
            return reconnect("The connected cloud folder is missing. Restore the original folder or choose "
                             "another folder in Cloud Storage.");
        if (!create) return true;
        if (google()) {
            QString id;
            if (!googleCreate(parent, part, id)) return false;
            parent = id;
        } else {
            QJsonDocument result;
            if (!proton({"filesystem", "create-folder", protonPath(parent), part}, result)) return false;
            parent = result.object().value("uid").toString();
            if (!validPart(parent)) return fail("Proton Drive did not confirm the new folder.");
        }
    }
    if (!account_.folderIdentity.isEmpty() && account_.folderIdentity != parent)
        return reconnect("Another folder has taken the place of the connected cloud folder. Restore the original "
                         "folder or choose the new folder in Cloud Storage.");
    account_.folderIdentity = parent;
    folderId_ = parent;
    exists = true;
    return true;
}

bool Provider::children(const QString &id, QList<Item> &items, const QString &name)
{
    if (google()) return googleChildren(id, items, name);
    QJsonDocument result;
    if (!proton({"filesystem", "list", protonPath(id)}, result)) return false;
    if (!result.isArray()) return fail("Proton Drive did not return a folder listing.");
    for (const auto &value : result.array()) {
        const auto node = value.toObject();
        Item item;
        item.id = node.value("uid").toString();
        item.entry.name = verifiedValue(node.value("name"));
        if (!validPart(item.id) || item.entry.name.isEmpty())
            return fail("Proton Drive could not identify an item in this folder.");
        if (!name.isEmpty() && name != item.entry.name) continue;
        item.folder = node.value("type") == QStringLiteral("folder");
        const auto revision = node.value("activeRevision").toObject();
        item.blocked = node.value("type") != QStringLiteral("file") || revision.isEmpty();
        item.entry.size = revision.value("claimedSize").toInteger(-1);
        item.entry.modified = fromTime(revision.value("claimedModificationTime"));
        if (!item.entry.modified.isValid()) item.entry.modified = fromTime(revision.value("creationTime"));
        if (!item.entry.modified.isValid()) item.entry.modified = fromTime(node.value("creationTime"));
        // Include only stable data. Verification flags can change after a download.
        const auto content = QJsonArray{item.id, revision.value("uid"), revision.value("creationTime"),
                                        revision.value("claimedDigests").toObject().value("sha1"),
                                        revision.value("claimedModificationTime"), item.entry.size};
        item.entry.revision = QString::fromLatin1(QCryptographicHash::hash(
            QJsonDocument(content).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex());
        items.append(item);
    }
    return true;
}

bool Provider::list(QList<Entry> &entries)
{
    entries.clear();
    if (folderId_.isEmpty()) return fail("Connect to a cloud folder first.");
    QList<Item> items;
    if (!children(folderId_, items)) return false;
    for (const auto &item : items) {
        if (!validPart(item.entry.name)) continue;
        // A folder or a native cloud document still reserves its name.
        // An empty revision prevents replacement.
        entries.append(item.blocked ? Entry{item.entry.name, -1, {}, {}} : item.entry);
    }
    return true;
}

bool Provider::findFile(const QString &name, Item &file)
{
    if (folderId_.isEmpty()) return fail("Connect to a cloud folder first.");
    if (!validPart(name)) return fail("Enter a filename without a folder path.");
    QList<Item> matches;
    if (!children(folderId_, matches, name)) return false;
    if (matches.size() > 1) return fail("Several items have the name “" + name + "”. Rename one on the drive.");
    if (!matches.isEmpty()) {
        file = matches.first();
        if (file.blocked) return fail("The name “" + name + "” belongs to a folder or an unsupported document.");
    }
    return true;
}

// Prepare a complete file before replacing the destination. A transfer
// interrupted during the copy leaves the previous version intact.
bool Provider::copyFile(const QString &source, const QString &destination, qint64 size)
{
    QFile input(source);
    QSaveFile output(destination);
    if (!QFileInfo(source).isFile() || !input.open(QIODevice::ReadOnly) ||
        !output.open(QIODevice::WriteOnly))
        return fail("Could not open a local transfer file. Check your folder permissions and free space.");
    if (size >= 0 && input.size() != size)
        return fail("The downloaded file has a different size than expected.");
    QByteArray buffer(256 * 1024, Qt::Uninitialized);
    while (!input.atEnd()) {
        if (cancelled()) return fail("The transfer was canceled.");
        const auto count = input.read(buffer.data(), buffer.size());
        if (count <= 0 || output.write(buffer.constData(), count) != count)
            return fail("Could not copy the transfer file. Check the available space on this computer.");
    }
    if (cancelled()) return fail("The transfer was canceled.");
    return (output.pos() == input.size() && output.commit())
        || fail("Could not finish saving the transfer file on this computer.");
}

bool Provider::download(const QString &name, const QString &localPath)
{
    Item item;
    if (!findFile(name, item)) return false;
    if (item.id.isEmpty()) return fail("The file “" + name + "” is no longer on " + account_.provider + ".");
    const QStorageInfo disk(QFileInfo(localPath).absolutePath());
    if (disk.isValid() && disk.isReady() && disk.bytesAvailable() >= 0 && item.entry.size > disk.bytesAvailable())
        return fail("This computer needs more free space to download the music data.");
    if (google()) return googleDownload(item, localPath);

    QTemporaryDir directory;
    if (!directory.isValid()) return fail("Could not create a temporary folder for the download.");
    QJsonDocument result;
    if (!proton({"filesystem", "download", protonPath(item.id), directory.path()}, result)) return false;
    const auto summary = result.object();
    if (summary.value("failedItems").toInt(-1) != 0 || summary.value("transferredItems").toInt() != 1)
        return fail("Proton Drive did not download “" + name + "”.");
    // The helper can translate names for the local file system.
    const auto names = QDir(directory.path()).entryList(QDir::Files | QDir::Hidden | QDir::NoSymLinks);
    if (names.size() != 1) return fail("Could not identify the downloaded file.");
    return copyFile(directory.filePath(names.first()), localPath, item.entry.size);
}

bool Provider::upload(const QString &name, const QString &localPath, const QString &expectedRevision)
{
    Item existing;
    if (!findFile(name, existing)) return false;
    if (existing.entry.revision != expectedRevision)
        return fail("The file “" + name + "” changed on " + account_.provider + ". Both copies have been kept.");
    if (google()) return googleUpload(existing.id, name, localPath);

    // Proton uses the local basename and expands patterns even without a shell.
    // Stage exactly one regular file and never let a pattern select another file.
    QTemporaryDir directory;
    const auto staged = directory.filePath(name);
    static const QRegularExpression pattern(R"([*?\[{])");
    if (!directory.isValid() || directory.path().contains(pattern) || name.contains(':'))
        return fail("Could not prepare “" + name + "” for Proton Drive. Check the filename and free space.");
    if (!copyFile(localPath, staged, -1)) return false;
    QStringList args{"filesystem", "upload", "--skip-thumbnails"};
    if (!existing.id.isEmpty()) args << "--file-conflict-strategy" << "create-new-revision";
    // If the name contains a character the helper treats as a pattern, ask
    // Proton for the only file inside this private staging directory.
    args << (name.contains(pattern) ? directory.filePath("*") : staged) << protonPath(folderId_);
    QJsonDocument result;
    if (!proton(args, result)) return false;
    const auto summary = result.object();
    const bool transferred = summary.value("transferredItems").toInt() == 1;
    const bool identical = summary.value("skippedItems").toInt() == 1 && !existing.id.isEmpty();
    return (summary.value("failedItems").toInt(-1) == 0 && (transferred || identical))
        || fail("Proton Drive did not confirm the upload of “" + name + "”.");
}

bool Provider::trash(const QString &name, const QString &expectedRevision)
{
    Item existing;
    if (!findFile(name, existing)) return false;
    if (expectedRevision.isEmpty() || existing.entry.revision != expectedRevision)
        return fail("The file “" + name + "” changed on " + account_.provider + ". It was kept.");
    if (google()) {
        QByteArray result;
        if (!googleRequest("PATCH", "files/" + existing.id + "?fields=trashed", result, R"({"trashed":true})"))
            return false;
        if (QJsonDocument::fromJson(result).object().value("trashed").toBool()) return true;
    } else {
        QJsonDocument result;
        if (!proton({"filesystem", "trash", protonPath(existing.id)}, result)) return false;
        const auto items = result.array();
        if (items.size() == 1 && items.first().toObject().value("ok").toBool()) return true;
    }
    return fail(account_.provider + " did not confirm that “" + name + "” was moved to the trash.");
}
}
