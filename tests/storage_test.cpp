#include "storage.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <cstdio>

namespace {
bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return QDir().mkpath(QFileInfo(path).absolutePath()) && file.open(QIODevice::WriteOnly)
        && file.write(bytes) == bytes.size();
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
}

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "Storage check failed at %d: %s. %s\n", __LINE__, #test, qPrintable(error)); return 1; } } while (false)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QString error, warning;
    for (int attempt = 0; attempt < 2; ++attempt) {
        QTemporaryDir root;
        CHECK(root.isValid());
        const auto old = root.filePath("Pretty Apps/Pretty Presenter");
        const auto path = root.filePath("prettypresenter");
        const auto config = root.filePath("config/Pretty Apps/Pretty Presenter.conf");
        Storage::useTestDirectory(path);
        CHECK(writeFile(path+"/tools/proton-drive","existing tool"));
        CHECK(writeFile(path+"/google-session/token","existing token"));
        CHECK(writeFile(old+"/backups/computer.sqlite","backup"));
        CHECK(writeFile(root.filePath("cache/Pretty Apps/Pretty Presenter/covers/data/1/image"),"cover"));
        if (attempt) CHECK(writeFile(root.filePath("Pretty Apps/Other app/my work"),"private"));
        {
            QSettings previous(config, QSettings::IniFormat);
            previous.setValue("design",QByteArray("custom"));
            previous.setValue("savedLayouts",QVariantMap{{"My layout",QByteArray("custom")}});
            previous.setValue("threshold", 41);
            previous.setValue("cloud/connected", true);
            previous.sync();
            CHECK(previous.status() == QSettings::NoError);
        }
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", "migration");
            db.setDatabaseName(old+"/music.sqlite");
            CHECK(db.open());
            QSqlQuery query(db);
            CHECK(query.exec("CREATE TABLE history_play (title TEXT)"));
            CHECK(query.exec("INSERT INTO history_play VALUES ('Test listen')"));
        }
        QSqlDatabase::removeDatabase("migration");
        const auto music = readFile(old+"/music.sqlite");
        CHECK(!music.isEmpty());
        {
            QLockFile lock(old+"/presenter.lock");
            CHECK(lock.tryLock(0));
            CHECK(!Storage::migrate(error, warning) && !error.isEmpty());
            CHECK(readFile(old+"/music.sqlite") == music);
        }
        CHECK(writeFile(path+"/music.sqlite", "different"));
        CHECK(!Storage::migrate(error, warning));
        CHECK(readFile(path+"/music.sqlite") == "different");
        CHECK(readFile(old+"/music.sqlite") == music);
        CHECK(QFile::remove(path+"/music.sqlite"));
        CHECK(writeFile(path+"/music.sqlite",music));
        CHECK(Storage::migrate(error, warning) && error.isEmpty() && warning.isEmpty());
        CHECK(readFile(path+"/music.sqlite") == music);
        CHECK(readFile(path+"/backups/computer.sqlite") == "backup");
        CHECK(readFile(path+"/cache/covers/data/1/image") == "cover");
        CHECK(readFile(path+"/tools/proton-drive") == "existing tool");
        CHECK(readFile(path+"/google-session/token") == "existing token");
        CHECK(!QFileInfo::exists(old));
        CHECK(!QFileInfo::exists(root.filePath("cache/Pretty Apps")));
        CHECK(!QFileInfo::exists(config));
        if (attempt) CHECK(readFile(root.filePath("Pretty Apps/Other app/my work")) == "private");
        else CHECK(!QFileInfo::exists(root.filePath("Pretty Apps")));
        PresenterSettings current;
        CHECK(!current.fallbacksEnabled());
        CHECK(current.value("threshold").toInt() == 41);
        CHECK(current.value("design").toByteArray() == "custom");
        CHECK(current.value("savedLayouts").toMap().value("My layout").toByteArray() == "custom");
        CHECK(current.value("cloud/connected").toBool());
        CHECK(writeFile(old+"/music.sqlite","subsequent copy"));
        CHECK(Storage::migrate(error, warning));
        CHECK(readFile(path+"/music.sqlite") == music);
        CHECK(readFile(old+"/music.sqlite") == "subsequent copy");
    }
    QTemporaryDir root;
    CHECK(root.isValid());
    const auto old = root.filePath("Pretty Apps/Pretty Presenter/music.sqlite");
    Storage::useTestDirectory(root.filePath("prettypresenter"));
    CHECK(QDir().mkpath(Storage::directory()));
    CHECK(writeFile(old,"damaged database"));
    CHECK(!Storage::migrate(error,warning));
    CHECK(!PresenterSettings().contains("storage/consolidated"));
    CHECK(readFile(old)=="damaged database");
    puts("Verified migration, locks, recovery, isolation and preservation of unrelated files.");
    return 0;
}
