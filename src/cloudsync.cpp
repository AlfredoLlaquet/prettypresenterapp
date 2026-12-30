#include "cloudsync.h"
#include "musicreplica.h"

#include <algorithm>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>

namespace Cloud {
namespace {
QString uniqueId()
{
    return QUuid::createUuid().toString(QUuid::Id128);
}

QString digest(const QByteArray &bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QString destination(const Account &account)
{
    return digest(QJsonDocument(QJsonArray{account.provider, account.identity, account.folder,
                                           account.folderIdentity}).toJson(QJsonDocument::Compact));
}

// A worker always opens its own named connection. Never move the player's
// connection to another thread or replace the open music.sqlite on disk.
struct Database {
    QString name = uniqueId();
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", name);

    bool open(const QString &path, QString &error, bool create = false)
    {
        if (!create && !QFileInfo(path).isFile()) {
            error = "The music database is missing. Check the location in General.";
            return false;
        }
        db.setDatabaseName(path);
        db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=3000");
        if (!db.open() || !QSqlQuery(db).exec("PRAGMA foreign_keys=ON")) {
            error = "Could not open the music database. Check the folder permissions and free space.";
            return false;
        }
        return true;
    }

    ~Database()
    {
        db.close();
        db = {};
        QSqlDatabase::removeDatabase(name);
    }
};

bool execute(QSqlQuery &query, const QString &sql, const QVariantList &values, QString &error)
{
    if (query.prepare(sql)) {
        for (const auto &value : values) query.addBindValue(value);
        if (query.exec()) return true;
    }
    error = "Could not update the local synchronization record. " + query.lastError().text();
    return false;
}

struct Link {
    QString owner;
    qint64 generation = 0;
    qint64 sent = -1;
    QMap<QString, QString> seen;

    bool read(QSqlDatabase db, QString &error, bool includeFiles)
    {
        QSqlQuery query(db);
        if (!execute(query, "SELECT owner,generation,sent FROM cloud_connection", {}, error)) return false;
        if (!query.next()) return !query.lastError().isValid();
        owner = query.value(0).toString();
        generation = query.value(1).toLongLong();
        sent = query.value(2).toLongLong();
        if (!includeFiles) return true;
        if (!execute(query, "SELECT name,revision FROM cloud_received", {}, error)) return false;
        while (query.next()) seen.insert(query.value(0).toString(), query.value(1).toString());
        return !query.lastError().isValid();
    }

    bool save(QSqlDatabase db, QString &error) const
    {
        QSqlQuery query(db);
        if (!execute(query, "INSERT OR REPLACE INTO cloud_connection VALUES(1,?,?,?)",
                     {owner, generation, sent}, error) ||
            !execute(query, "DELETE FROM cloud_sending WHERE owner<>?", {owner}, error) ||
            !execute(query, "DELETE FROM cloud_cleanup WHERE owner<>?", {owner}, error) ||
            !execute(query, "DELETE FROM cloud_received", {}, error)) return false;
        for (auto it = seen.cbegin(); it != seen.cend(); ++it) {
            if (!execute(query, "INSERT INTO cloud_received VALUES(?,?)", {it.key(), it.value()}, error))
                return false;
        }
        return true;
    }
};

struct Listing {
    qint64 generation = 0;
    QMap<QString, Entry> files;
    int snapshots = 0;

    QString fingerprint() const
    {
        QJsonArray rows;
        for (const auto &item : files) rows.append(QJsonArray{item.name, item.revision});
        return digest(QJsonDocument(rows).toJson(QJsonDocument::Compact));
    }
};

bool full(const QString &name)
{
    return name.contains("-full-");
}

class Transfer {
    const Request &request;
    Provider &drive;
    Result result;
    Database local;
    QSqlDatabase &db = local.db;
    QString &error = result.detail;
    QString owner;
    Link link;
    Listing remote;
    QTemporaryDir work;
    QString cache;
    QStringList downloads;

    void report(const QString &message)
    {
        if (request.activity) request.activity(message);
    }

    bool stop(const QString &message, Result::Status status = Result::Failure)
    {
        error = message;
        result.status = status;
        return false;
    }

    bool canceled()
    {
        if (!request.canceled || !request.canceled()) return false;
        stop("Synchronization canceled. Changes saved on this computer are still available.", Result::Canceled);
        return true;
    }

    bool providerError()
    {
        if (canceled()) return false;
        return stop(drive.error(), drive.needsSignIn() ? Result::Reconnect : Result::Failure);
    }

    bool transaction(const std::function<bool()> &write)
    {
        QSqlQuery begin(db);
        if (!execute(begin, "BEGIN IMMEDIATE", {}, error)) return false;
        if (write() && db.commit()) return true;
        if (error.isEmpty()) error = "Could not commit the music changes. " + db.lastError().text();
        db.rollback();
        return false;
    }

    bool prepare()
    {
        if (!work.isValid()) return stop("Could not create a temporary folder. Check the free space on this computer.");
        if (!local.open(request.databasePath, error) || !MusicReplica::initialize(db, error)) return false;
        QSqlQuery query(db);
        for (const auto &statement : {
                 "CREATE TABLE IF NOT EXISTS cloud_connection(singleton INTEGER PRIMARY KEY CHECK(singleton=1), "
                 "owner TEXT NOT NULL, generation INTEGER NOT NULL, sent INTEGER NOT NULL)",
                 "CREATE TABLE IF NOT EXISTS cloud_received(name TEXT PRIMARY KEY, revision TEXT NOT NULL)",
                 "CREATE TABLE IF NOT EXISTS cloud_cleanup(owner TEXT NOT NULL, name TEXT PRIMARY KEY,"
                 "revision TEXT NOT NULL, replacement TEXT NOT NULL, verified TEXT NOT NULL)",
                 "CREATE TABLE IF NOT EXISTS cloud_sending(owner TEXT PRIMARY KEY, generation INTEGER NOT NULL, "
                 "name TEXT NOT NULL, through INTEGER NOT NULL)"}) {
            if (!execute(query, statement, {}, error)) return false;
        }
        if (!link.read(db, error, true)) return false;
        report("Checking the account and cloud folder…");
        bool exists = false;
        const bool signIn = request.connect && !request.createFolder && request.confirmation.isEmpty();
        if (!drive.connectDrive(signIn, exists)) return providerError();
        result.account = drive.account();
        if (!exists) {
            if (!request.connect)
                return stop("The connected cloud folder is missing. Check the folder and reconnect.", Result::Reconnect);
            if (!request.createFolder)
                return stop("The folder does not exist on the drive.", Result::MissingFolder);
            if (!drive.createFolder()) return providerError();
            result.account = drive.account();
        }
        owner = destination(result.account);
        cache = QFileInfo(request.databasePath).absolutePath() + "/cloud-transfers";
        return true;
    }

    // A replacement publishes a complete database under the next generation.
    // Older computers cannot accidentally write changes into its history.
    bool list(Listing &listing)
    {
        static const QRegularExpression format(
            R"(\App1-([1-9][0-9]{0,14})-(full|changes)-[0-9a-f]{32}-[0-9a-f]{64}\.sqlite\z)");
        QList<Entry> entries;
        if (canceled()) return false;
        if (!drive.list(entries)) return providerError();
        for (const auto &item : entries) {
            if (!item.name.startsWith("pp1-")) continue;
            const auto match = format.match(item.name);
            if (!match.hasMatch()) continue;
            if (item.revision.isEmpty() || item.size == 0)
                return stop("A Pretty Presenter™ file on the drive is incomplete. "
                            "Check the cloud folder before reconnecting.", Result::Reconnect);
            const auto generation = match.captured(1).toLongLong();
            if (generation < listing.generation) continue;
            if (generation > listing.generation) {
                listing = {};
                listing.generation = generation;
            }
            if (listing.files.contains(item.name))
                return stop("Two copies of the same transfer have the same name. Check the cloud folder before reconnecting.",
                            Result::Reconnect);
            listing.files.insert(item.name, item);
            if (full(item.name)) ++listing.snapshots;
        }
        if (listing.generation && !listing.snapshots)
            return stop("The cloud folder contains changes without a complete database. Restore the missing database before reconnecting.",
                        Result::Reconnect);
        return true;
    }

    QString hashFile(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return {};
        QCryptographicHash hash(QCryptographicHash::Sha256);
        while (!file.atEnd()) {
            if (canceled()) return {};
            const auto bytes = file.read(512 * 1024);
            if (bytes.isEmpty()) return {};
            hash.addData(bytes);
        }
        return file.error() == QFile::NoError ? QString::fromLatin1(hash.result().toHex()) : QString();
    }

    QString incomingPath(const QString &name) const
    {
        // A full cloud filename plus a separate account folder can exceed
        // SQLite's path limit on Windows. Keep both identities in one digest.
        return cache + "/" + digest((owner + "/" + name).toUtf8()) + ".sqlite";
    }

    bool download(const QString &name)
    {
        if (canceled()) return false;
        const auto expected = name.right(71).left(64);
        const auto path = incomingPath(name);
        if (QFileInfo(path).isSymLink() || !QDir().mkpath(cache) || QFileInfo(cache).isSymLink())
            return stop("Cannot prepare the private folder for incoming music. Check the local database folder.");
#ifdef Q_OS_UNIX
        if (!QFile::setPermissions(cache, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
            return stop("Could not keep the downloaded music private. Check the local folder permissions.");
#endif
        // A completed download remains usable across a lost connection or a restart.
        if (hashFile(path) != expected) {
            if (canceled()) return false;
            if (!drive.download(name, path)) return providerError();
            if (hashFile(path) != expected) {
                QFile::remove(path);
                if (canceled()) return false;
                return stop("A downloaded database failed its checksum. Your local music is safe.");
            }
        }
        return true;
    }

    bool sameListing()
    {
        Listing now;
        if (!list(now)) return false;
        if (now.fingerprint() == remote.fingerprint()) return true;
        return stop("The database on the drive changed during setup. Connect again to review the latest copy.",
                    Result::Reconnect);
    }

    bool backup(QSqlDatabase source, const QString &which)
    {
        const auto folder = QFileInfo(request.databasePath).absolutePath() + "/backups";
        const auto path = folder + "/" + which + "-" +
            QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss") + "-" + uniqueId() + ".sqlite";
        QSqlQuery query(source);
        if (!QDir().mkpath(folder) || QFileInfo(folder).isSymLink()
#ifdef Q_OS_UNIX
            || !QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)
#endif
            || !execute(query, "VACUUM INTO ?", {path}, error)) {
            return stop("Could not save a backup in " + folder + ". Neither database was replaced. " + error);
        }
        report("Saved a backup in " + QDir::toNativeSeparators(path) + ".");
        return true;
    }

    bool receive()
    {
        for (const auto &entry : remote.files) {
            if (link.seen.value(entry.name) != entry.revision) downloads.append(entry.name);
        }
        if (downloads.isEmpty()) return true;
        int count = 0;
        for (const auto &name : downloads) {
            report(QString("Checking download %1 of %2…").arg(++count).arg(downloads.size()));
            if (request.progress) request.progress(count - 1, downloads.size());
            if (!download(name)) return false;
            if (request.progress) request.progress(count, downloads.size());
        }
        return true;
    }

    bool importMusic(QSqlDatabase target)
    {
        // Read complete databases first. A concurrent upload can leave more
        // than one complete copy. Merge all of them before any consolidation.
        for (bool snapshot : {true, false}) {
            for (const auto &name : downloads) {
                if (full(name) != snapshot) continue;
                if (canceled() || !MusicReplica::applyPackage(target, incomingPath(name), error, snapshot))
                    return false;
            }
        }
        return true;
    }

    bool prepareReplacement(Choice choice)
    {
        report("Checking the complete database on the drive…");
        Database staged;
        if (!staged.open(work.filePath("drive.sqlite"), error, true) ||
            !MusicReplica::initialize(staged.db, error) || !importMusic(staged.db)) return false;
        if (choice == Choice::UseComputer) {
            if (!backup(staged.db, "drive")) return false;
            link = {owner, remote.generation + 1, -1, {}};
            return true;
        }
        const auto replacement = work.filePath("replacement.sqlite");
        qint64 unused = 0;
        if (!MusicReplica::writePackage(staged.db, replacement, -1, unused, error) ||
            !sameListing() || canceled()) return false;
        if (request.beforeReplace && !request.beforeReplace())
            return stop("Close any music information editors and check that the current listen can be saved. Both copies are unchanged.");
        if (canceled() || !backup(db, "computer")) return false;
        report("Restoring music from the verified copy…");
        if (!transaction([&] {
            if (canceled() || !MusicReplica::clearMusic(db, error) ||
                !MusicReplica::applyPackage(db, replacement, error, true)) return false;
            link.sent = MusicReplica::watermark(db, error);
            return link.sent >= 0 && !canceled() && link.save(db, error);
        })) return false;
        result.changed = result.replaced = true;
        return true;
    }

    bool integrate(bool joining, bool localMusic, Choice choice)
    {
        if (!receive()) return false;
        if (joining && choice == Choice::UseComputer) return prepareReplacement(choice);
        QMap<QString, QString> seen;
        for (const auto &entry : remote.files) seen.insert(entry.name, entry.revision);
        const bool different = link.seen != seen;
        link.seen = seen;
        if (joining && choice == Choice::UseDrive) return prepareReplacement(choice);
        if (!joining && !different) return true;
        if (joining && localMusic && remote.generation && !backup(db, "computer")) return false;
        if (!downloads.isEmpty()) report("Combining listening history and music information…");
        if (!transaction([&] {
            return importMusic(db) && !canceled() && link.save(db, error);
        })) return false;
        result.changed = !downloads.isEmpty();
        return true;
    }

    bool confirmUpload(const QString &name, const QString &revision, qint64 through)
    {
        link.sent = through;
        link.seen[name] = revision;
        return transaction([&] {
            QSqlQuery query(db);
            return link.save(db, error) &&
                execute(query, "DELETE FROM cloud_sending WHERE owner=?", {owner}, error);
        });
    }

    bool recoverUpload()
    {
        QSqlQuery query(db);
        if (!execute(query, "SELECT generation,name,through FROM cloud_sending WHERE owner=?", {owner}, error))
            return false;
        if (!query.next()) return !query.lastError().isValid();
        const auto generation = query.value(0).toLongLong();
        const auto name = query.value(1).toString();
        const auto through = query.value(2).toLongLong();
        query.finish();
        if (generation != remote.generation || !remote.files.contains(name)) return true;
        report("Checking an upload that the drive did not confirm last time…");
        if (!download(name)) return false;
        if (link.generation != generation || link.owner != owner) link = {owner, generation, -1, {}};
        if (!confirmUpload(name, remote.files.value(name).revision, through)) return false;
        QFile::remove(incomingPath(name));
        return true;
    }

    // A slow drive can take several attempts to move the old files to the
    // trash. Persist exactly which versions the verified snapshot includes.
    bool retire(const Listing &now, bool &unfinished)
    {
        QSqlQuery query(db);
        if (!execute(query, "SELECT name,revision,replacement,verified FROM cloud_cleanup WHERE owner=?",
                     {owner}, error)) return false;
        QMap<QString, QString> safe;
        bool recorded = false;
        while (query.next()) {
            recorded = true;
            const auto name = query.value(0).toString();
            const auto revision = query.value(1).toString();
            const auto replacement = query.value(2).toString();
            if (now.files.value(replacement).revision == query.value(3).toString() &&
                now.files.value(name).revision == revision)
                safe.insert(name,revision);
        }
        if (query.lastError().isValid()) return stop("Could not check earlier transfers. Try again.");
        query.finish();
        if (!recorded) return true;
        int handled = 0;
        for (auto it = safe.cbegin(); it != safe.cend(); ++it) {
            if (canceled()) return false;
            report(QString("Moving earlier music files to the trash, %1 of %2…").arg(++handled).arg(safe.size()));
            if (request.progress) request.progress(handled - 1, safe.size());
            if (!drive.trash(it.key(), it.value())) {
                if (canceled()) return false;
                unfinished = true;
                report("The drive kept an earlier copy. The next synchronization will retry the cleanup.");
                break;
            }
            link.seen.remove(it.key());
        }
        return transaction([&] {
            return link.save(db, error) && (unfinished || execute(query, "DELETE FROM cloud_cleanup", {}, error));
        });
    }

    bool publish(bool replace)
    {
        bool unfinished = false;
        if (!replace && !retire(remote, unfinished)) return false;
        const auto count = MusicReplica::changesSince(db, qMax<qint64>(link.sent, 0), error);
        if (count < 0) return false;
        const bool consolidate = !replace && !unfinished &&
            (link.seen.size() >= 96 || std::count_if(link.seen.keyBegin(), link.seen.keyEnd(), full) > 3);
        if (link.sent >= 0 && !count && !consolidate) return true;
        const bool snapshot = consolidate || link.sent < 0;
        report(snapshot ? "Preparing a complete copy of the music database…"
                        : "Preparing the changes saved on this computer…");
        const auto path = work.filePath("outgoing.sqlite");
        qint64 through = 0;
        if (canceled() || !MusicReplica::writePackage(db, path, snapshot ? -1 : link.sent, through, error))
            return false;
        // Saving a lookup attempt by itself changes only local retry information.
        if (!snapshot) {
            const auto remaining = MusicReplica::changesSince(db, link.sent, error);
            if (remaining <= 0) return remaining == 0;
        }
        const auto hash = hashFile(path);
        if (canceled()) return false;
        if (hash.isEmpty()) return stop("Could not read the music prepared for upload. Check the disk.");
        const QString name = QString("pp1-%1-%2-%3-%4.sqlite").arg(link.generation)
            .arg(snapshot ? "full" : "changes", uniqueId(), hash);
        if (replace && !sameListing()) return false;
        QSqlQuery query(db);
        if (!execute(query, "INSERT OR REPLACE INTO cloud_sending VALUES(?,?,?,?)",
                     {owner, link.generation, name, through}, error)) return false;
        report(snapshot ? "Uploading a complete music database…" : "Uploading changes…");
        if (canceled()) return false;
        if (!drive.upload(name, path, {})) return providerError();
        report("Waiting for the drive to confirm the upload…");
        Listing now;
        if (!list(now)) return false;
        if (now.generation != link.generation)
            return stop("Another computer replaced the cloud database. Reconnect to choose which music to keep.",
                        Result::Reconnect);
        if (!now.files.contains(name) || (now.files[name].size >= 0 && now.files[name].size != QFileInfo(path).size()))
            return stop("The drive has not confirmed the upload. The app will check again before retrying.");
        if (!confirmUpload(name, now.files[name].revision, through)) return false;
        if (!consolidate) return true;

        // Only retire files in the exact set this snapshot includes. A play
        // uploaded by a different computer during consolidation must survive.
        report("Checking the new complete copy before retiring earlier changes…");
        if (!download(name)) return false;
        QFile::remove(incomingPath(name));
        if (!transaction([&] {
            if (!execute(query, "DELETE FROM cloud_cleanup", {}, error)) return false;
            for (const auto &old : remote.files) {
                if (link.seen.value(old.name) != old.revision) continue;
                if (!execute(query, "INSERT INTO cloud_cleanup VALUES(?,?,?,?,?)",
                             {owner, old.name, old.revision, name, now.files[name].revision}, error)) return false;
            }
            return true;
        })) return false;
        return retire(now, unfinished);
    }

    bool run()
    {
        if (canceled() || !prepare() || !list(remote) || !recoverUpload()) return false;
        const bool startingEmpty = !remote.generation && link.generation == 1 && link.sent < 0 && link.seen.isEmpty();
        const bool joining = owner != link.owner || (!startingEmpty && remote.generation != link.generation);
        if (joining && !request.connect)
            return stop("The connected database changed or disappeared. Choose Connect to review the drive before sharing music again.",
                        Result::Reconnect);
        const bool localMusic = joining && MusicReplica::hasMusic(db, error);
        if (!error.isEmpty()) return false;
        Choice choice = Choice::Merge;
        if (joining) {
            if (remote.generation && localMusic) {
                result.confirmation = digest((owner + remote.fingerprint()).toUtf8());
                if (request.choice == Choice::Ask || request.confirmation != result.confirmation)
                    return stop("Both this computer and the cloud folder contain music. Choose which music to keep.",
                                Result::ChooseDatabase);
                choice = request.choice;
            } else if (request.choice != Choice::Ask) {
                return stop("The music changed during setup. Connect again to review both databases.", Result::Reconnect);
            }
            link = {owner, qMax<qint64>(1, remote.generation), localMusic || !remote.generation ? -1 : 0, {}};
        }
        if (!integrate(joining, localMusic, choice)) return false;
        result.linked = choice != Choice::UseComputer;
        for (const auto &name : downloads) QFile::remove(incomingPath(name));
        if (!publish(choice == Choice::UseComputer)) return false;
        result.pending = MusicReplica::changesSince(db, link.sent, error);
        if (result.pending < 0) return false;
        result.linked = true;
        result.status = Result::Success;
        result.detail = result.pending > 0
            ? "Synchronization finished. Newer local changes will go in the next upload."
            : "Listening history and the music encyclopedia are synchronized.";
        return true;
    }

public:
    Transfer(const Request &input, Provider &provider) : request(input), drive(provider)
    {
        result.account = request.account;
        drive.setCancellationCheck(request.canceled);
    }

    Result executeTransfer()
    {
        if (!run() && !canceled() && error.isEmpty()) error = "Could not finish synchronization. Check your connection and free space.";
        return result;
    }
};
}

Result synchronizeWith(const Request &request, Provider &drive)
{
    return Transfer(request, drive).executeTransfer();
}

Result synchronize(const Request &request)
{
    Provider drive(request.account);
    return synchronizeWith(request, drive);
}

qint64 pendingChanges(const QString &databasePath, const Account &account)
{
    QString error;
    Database local;
    Link link;
    if (!local.open(databasePath, error) || !link.read(local.db, error, false) ||
        link.owner != destination(account)) return -1;
    if (link.sent < 0) return -1;
    QSqlQuery check(local.db);
    if (!execute(check, "SELECT 1 FROM cloud_sending WHERE owner=? UNION ALL "
                        "SELECT 1 FROM cloud_cleanup WHERE owner=? LIMIT 1",
                 {link.owner, link.owner}, error) || check.next() || check.lastError().isValid()) return -1;
    return MusicReplica::changesSince(local.db, link.sent, error);
}
}
