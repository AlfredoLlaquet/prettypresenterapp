#include "cloudsync.h"
#include "musicreplica.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <cstdio>
#include <utility>

using namespace Cloud;
namespace {
QString problem;
#define CHECK(test) do { if (!(test)) { \
    std::fprintf(stderr,"Cloud sync check failed at line %d: %s. %s\n",__LINE__,#test,qPrintable(problem)); \
    return 1; \
} } while (false)

// Keep the files on a pretend drive when a computer closes its database.
class Drive final : public Provider {
public:
    Drive() : Provider({"Google Drive","Pretty Presenter","one","test@example.com",{},"folder"}) {}
    bool exists = false, offline = false, loseReply = false, corrupt = false;
    bool signedIn = false, postponeTrash = false;
    int uploads = 0, downloads = 0, retired = 0;
    qsizetype longestDownloadName = 0;
    QMap<QString, QByteArray> files;
    std::function<void()> duringUpload;

    bool connectDrive(bool interactive, bool &found) override
    {
        signedIn = interactive;
        found = exists;
        return !offline;
    }

    bool createFolder() override { return exists = true; }
    QString error() const override { return "The simulated connection was interrupted."; }

    bool list(QList<Entry> &entries) override
    {
        entries.clear();
        for (auto it = files.cbegin(); it != files.cend(); ++it)
            entries.append({it.key(), it.value().size(), {}, "one"});
        return true;
    }

    bool upload(const QString &name, const QString &path, const QString &revision) override
    {
        QFile input(path);
        if (!revision.isEmpty() || files.contains(name) || !input.open(QIODevice::ReadOnly)) return false;
        ++uploads;
        files.insert(name, input.readAll());
        auto hook = std::exchange(duringUpload, {});
        if (hook) hook();
        if (!loseReply) return true;
        loseReply = false;
        return false;
    }

    bool download(const QString &name, const QString &path) override
    {
        ++downloads;
        longestDownloadName = qMax(longestDownloadName, QFileInfo(path).fileName().size());
        if (!files.contains(name)) return false;
        QFile output(path);
        auto data = files.value(name);
        if (corrupt) data[0] = 'X';
        return output.open(QIODevice::WriteOnly) && output.write(data) == data.size();
    }

    bool trash(const QString &name, const QString &revision) override
    {
        if (postponeTrash) return false;
        ++retired;
        return revision == "one" && files.remove(name) == 1;
    }
};

struct Computer {
    QTemporaryDir directory;
    QSqlDatabase database;
    Request request;
    Result last;
    explicit Computer(const QString &name, const Drive &drive)
        : database(QSqlDatabase::addDatabase("QSQLITE",name))
    {
        request.account = drive.account();
        request.databasePath = directory.filePath("music.sqlite");
        database.setDatabaseName(request.databasePath);
    }
    ~Computer()
    {
        auto name = database.connectionName();
        database.close();
        database = {};
        QSqlDatabase::removeDatabase(name);
    }
    bool open()
    {
        return database.open() && sql("PRAGMA journal_mode=WAL") &&
            sql("PRAGMA foreign_keys=ON") && MusicReplica::initialize(database, problem);
    }
    bool sql(const QString &statement)
    {
        QSqlQuery query(database);
        if (query.exec(statement)) return true;
        problem = query.lastError().text();
        return false;
    }
    bool listen(int n = 1)
    {
        if (!sql("INSERT OR IGNORE INTO history_recording(artist,title,album,length_ms,search_terms)"
                 " VALUES('Singer','Song','Album',45000,'song')")) return false;
        for (int i = 0; i < n; ++i)
            if (!sql(QString("INSERT INTO history_play(recording,started,source,heard_ms)"
                             " VALUES(1,%1,'Player',4000)").arg(i + 100))) return false;
        return true;
    }
    int count(const QString &table = "history_play")
    {
        QSqlQuery query(database);
        if (!query.exec("SELECT count(*) FROM " + table) || !query.next()) return -1;
        return query.value(0).toInt();
    }
    Result::Status sync(Drive &drive, bool connect = false, Choice choice = Choice::Ask)
    {
        request.connect = connect;
        request.createFolder = last.status == Result::MissingFolder && connect;
        request.confirmation = choice != Choice::Ask ? last.confirmation : QString();
        request.choice = choice;
        last = synchronizeWith(request, drive);
        problem = last.detail;
        return last.status;
    }
    bool backedUp(const QString &which, int count) const
    {
        QDir folder(directory.filePath("backups"));
        auto files = folder.entryList({which + "-*.sqlite"}, QDir::Files);
        if (files.size() != 1) return false;
        const QString connection = "checkBackup";
        bool matches = false;
        {
            auto copy = QSqlDatabase::addDatabase("QSQLITE", connection);
            copy.setDatabaseName(folder.filePath(files.first()));
            if (!copy.open()) return false;
            QSqlQuery query(copy);
            matches = query.exec("SELECT count(*) FROM history_play") && query.next()
                      && query.value(0).toInt() == count;
        }
        QSqlDatabase::removeDatabase(connection);
        return matches;
    }
};
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    Drive drive;
    drive.files.insert("my unrelated file", "unmodified");
    Computer desktop("desktop", drive), laptop("laptop", drive), fresh("fresh", drive);
    CHECK(desktop.open() && laptop.open() && fresh.open());
    CHECK(desktop.listen(37) && laptop.listen(23));
    CHECK(desktop.sync(drive, true) == Result::MissingFolder && drive.signedIn);
    CHECK(!drive.exists && drive.uploads == 0);
    drive.loseReply = true;
    CHECK(desktop.sync(drive, true) == Result::Failure && desktop.last.linked);
    CHECK(!drive.signedIn && drive.uploads == 1);
    desktop.database.close();
    CHECK(desktop.open());
    CHECK(desktop.sync(drive) == Result::Success && drive.uploads == 1);
    CHECK(desktop.last.pending == 0 && !drive.signedIn);
    CHECK(laptop.sync(drive, true) == Result::ChooseDatabase);
    CHECK(!laptop.last.confirmation.isEmpty() && laptop.count() == 23);
    CHECK(laptop.sync(drive, true, Choice::Merge) == Result::Success);
    CHECK(laptop.backedUp("computer",23));
    CHECK(desktop.sync(drive) == Result::Success);
    CHECK(desktop.count() == 60 && laptop.count() == 60);
    const int opened = drive.downloads;
    CHECK(laptop.sync(drive) == Result::Success && opened == drive.downloads && drive.uploads == 2);

    drive.offline = true;
    CHECK(desktop.listen() && desktop.sync(drive) == Result::Failure);
    CHECK(pendingChanges(desktop.request.databasePath, drive.account()) == 1);
    drive.offline = false;
    bool saved = false;
    drive.duringUpload = [&] { saved = desktop.listen(); };
    CHECK(desktop.sync(drive) == Result::Success && saved && desktop.last.pending == 1);
    CHECK(desktop.sync(drive) == Result::Success && desktop.last.pending == 0);
    CHECK(drive.files.keys().filter("-changes-").size() == 2);
    drive.corrupt = true;
    CHECK(laptop.sync(drive) == Result::Failure && laptop.count() == 60);
    drive.corrupt = false;
    CHECK(laptop.sync(drive) == Result::Success && laptop.count() == 62);
    CHECK(fresh.sync(drive, true) == Result::Success && fresh.count() == 62);
    CHECK(fresh.last.pending == 0 && drive.longestDownloadName <= 72);

    Computer replace("replace", drive);
    CHECK(replace.open() && replace.listen(3));
    CHECK(replace.sql("INSERT INTO catalog_usage VALUES('2026-01-01',4)"));
    CHECK(replace.sync(drive, true) == Result::ChooseDatabase);
    CHECK(desktop.listen() && desktop.sync(drive) == Result::Success);
    CHECK(replace.sync(drive, true, Choice::UseDrive) == Result::ChooseDatabase);
    replace.request.beforeReplace = [] { return false; };
    CHECK(replace.sync(drive, true, Choice::UseDrive) == Result::Failure && replace.count() == 3);
    CHECK(replace.sync(drive, true) == Result::ChooseDatabase);
    bool prepared = false;
    replace.request.beforeReplace = [&] { prepared = true; return true; };
    CHECK(replace.sync(drive, true, Choice::UseDrive) == Result::Success);
    CHECK(prepared && replace.last.replaced && replace.count() == 63 && replace.count("catalog_usage") == 1);
    CHECK(replace.backedUp("computer", 3));

    Computer restart("restart",drive);
    CHECK(restart.open() && restart.listen(2));
    CHECK(restart.sync(drive, true) == Result::ChooseDatabase);
    CHECK(restart.sync(drive, true, Choice::UseComputer) == Result::Success);
    CHECK(restart.backedUp("drive",63) && restart.count() == 2);
    CHECK(laptop.sync(drive) == Result::Reconnect && laptop.count() == 62);
    CHECK(laptop.sync(drive,true) == Result::ChooseDatabase);
    CHECK(laptop.sync(drive,true,Choice::UseDrive) == Result::Success && laptop.count() == 2);
    Computer newMachine("new",drive);
    CHECK(newMachine.open() && newMachine.sync(drive,true) == Result::Success && newMachine.count() == 2);

    // Check consolidation, including a change another computer submits after
    // the consolidating computer has taken its copy of the drive's contents.
    for (int i = 0; i < 95; ++i) {
        CHECK(restart.listen());
        CHECK(restart.sync(drive) == Result::Success);
    }
    CHECK(drive.retired == 0 && restart.count() == 97);
    const qint64 base = MusicReplica::watermark(laptop.database, problem);
    CHECK(base >= 0 && laptop.listen());
    const QString delta = laptop.directory.filePath("concurrent.sqlite");
    qint64 through = 0;
    CHECK(MusicReplica::writePackage(laptop.database, delta, base, through, problem));
    QFile file(delta);
    CHECK(file.open(QIODevice::ReadOnly));
    const auto bytes = file.readAll();
    const auto hash = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
    const auto name = QString("pp1-2-changes-0123456789abcdef0123456789abcdef-%1.sqlite")
                        .arg(QString::fromLatin1(hash));
    drive.duringUpload = [&] { drive.files.insert(name, bytes); };
    drive.postponeTrash = true;
    CHECK(restart.sync(drive) == Result::Success && drive.retired == 0);
    const int afterSnapshot = drive.uploads;
    restart.database.close();
    drive.postponeTrash = false;
    CHECK(restart.open() && restart.sync(drive) == Result::Success && drive.retired == 96);
    CHECK(drive.uploads == afterSnapshot);
    CHECK(drive.files.value(name) == bytes);
    CHECK(drive.files.value("my unrelated file") == "unmodified");
    CHECK(newMachine.sync(drive) == Result::Success && newMachine.count() == 98);
    CHECK(newMachine.listen());
    newMachine.request.canceled = [] { return true; };
    CHECK(newMachine.sync(drive) == Result::Canceled);
    newMachine.request.canceled = {};
    CHECK(newMachine.sync(drive) == Result::Success);
    CHECK(restart.sync(drive) == Result::Success && restart.count() == 99);
    std::puts("Merging, offline retries, interrupted uploads, both replacement choices and consolidation passed.");
    return 0;
}
