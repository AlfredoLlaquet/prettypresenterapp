#include "musicreplica.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>

#include <cstdio>

namespace {
QString error;

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr,"Check failed on line %d: %s. %s\n", __LINE__, #expression, qPrintable(error)); \
    return 1; \
} } while (false)

QSqlDatabase open(const QString &name, const QString &path)
{
    auto database = QSqlDatabase::addDatabase("QSQLITE",name);
    database.setDatabaseName(path);
    if (!database.open()) error = database.lastError().text();
    return database;
}

bool run(QSqlDatabase database, const QString &sql, const QVariantList &args = {})
{
    QSqlQuery query(database);
    if (query.prepare(sql)) {
        for (const auto &arg : args) query.addBindValue(arg);
        if (query.exec()) return true;
    }
    error = query.lastError().text();
    return false;
}

QVariant first(QSqlDatabase database, const QString &sql)
{
    QSqlQuery query(database);
    if (query.exec(sql) && query.next()) return query.value(0);
    error = query.lastError().text();
    return {};
}

bool edit(QSqlDatabase database, const QJsonObject &facts, const QJsonObject &edits,
          const QString &name = R"(["Example"])")
{
    return run(database, "INSERT OR REPLACE INTO catalog_entries VALUES(?,?,?)",
               {name, QJsonDocument(facts).toJson(QJsonDocument::Compact),
                      QJsonDocument(edits).toJson(QJsonDocument::Compact)});
}

QJsonObject manual(QSqlDatabase database)
{
    return QJsonDocument::fromJson(first(database, R"(SELECT edits FROM catalog_entries
        WHERE name='["Example"]')").toByteArray()).object();
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir directory;
    CHECK(directory.isValid());
    auto file = [&](const QString &name) { return directory.filePath(name + ".sqlite"); };
    auto desktop = open("desktop",file("desktop"));
    auto laptop = open("laptop",file("laptop"));
    auto fresh = open("fresh",file("fresh"));
    CHECK(desktop.isOpen() && laptop.isOpen() && fresh.isOpen());
    using namespace MusicReplica;

    // Model an upgrade from a database with preexisting plays and edits.
    CHECK(run(desktop, "CREATE TABLE history_play(id INTEGER PRIMARY KEY,recording INTEGER NOT NULL,"
                       "started INTEGER NOT NULL,source TEXT NOT NULL,heard_ms INTEGER NOT NULL)"));
    CHECK(run(desktop, "CREATE TABLE history_recording(id INTEGER PRIMARY KEY,artist TEXT NOT NULL,"
                       "title TEXT NOT NULL,album TEXT NOT NULL,length_ms INTEGER NOT NULL,"
                       "search_terms TEXT NOT NULL,genre TEXT NOT NULL DEFAULT '',year TEXT NOT NULL DEFAULT '',"
                       "UNIQUE(artist,title,album))"));
    CHECK(run(desktop, "CREATE TABLE catalog_entries(name TEXT PRIMARY KEY,facts BLOB NOT NULL,edits BLOB NOT NULL)"));
    const QString recording = "INSERT INTO history_recording VALUES(1,'Example','One','',20000,'one','','')";
    const QString listen = "INSERT INTO history_play VALUES(1,1,1000,'Radio',3000)";
    CHECK(run(desktop, recording) && run(desktop, listen));
    const QJsonObject initial{{"country","France"},{"nextSearch",5555},{"requested",true}};
    CHECK(edit(desktop, initial, {{"country","Spain"}}));
    CHECK(initialize(desktop,error) && initialize(laptop,error) && initialize(fresh,error));
    CHECK(!hasMusic(laptop,error) && error.isEmpty());
    CHECK(hasMusic(desktop,error));
    CHECK(run(desktop,"INSERT INTO catalog_usage VALUES('2026-04-04',7)"));
    const auto identity = first(desktop,"SELECT identity FROM music_listens");
    CHECK(identity.toString().size() == 32);
    CHECK(initialize(desktop,error));
    CHECK(identity == first(desktop,"SELECT identity FROM music_listens"));

    // Coincident listens from independent computers must remain separate.
    CHECK(run(laptop,recording) && run(laptop,listen));
    CHECK(first(laptop,"SELECT identity FROM music_listens") != identity);
    qint64 start = -1, local = -1;
    CHECK(writePackage(desktop,file("first"),-1,start,error));
    CHECK(!applyPackage(laptop,file("first"),error,false));
    CHECK(applyPackage(laptop,file("first"),error,true));
    CHECK(applyPackage(laptop,file("first"),error));
    CHECK(first(laptop,"SELECT count(*) FROM history_play").toInt() == 2);
    CHECK(first(laptop,"SELECT count(*) FROM catalog_usage").toInt() == 0);
    CHECK(first(laptop,"SELECT country FROM history_artist").toString() == "Spain");
    CHECK(manual(laptop).value("country") == QString("Spain"));
    auto facts = QJsonDocument::fromJson(first(laptop,"SELECT facts FROM catalog_entries").toByteArray()).object();
    CHECK(facts.value("country") == QString("France") && !facts.contains("nextSearch") && !facts.contains("requested"));
    CHECK(writePackage(laptop,file("second"),0,local,error));
    CHECK(applyPackage(desktop,file("second"),error,false));
    CHECK(first(desktop,"SELECT count(*) FROM history_play").toInt() == 2);
    CHECK(changesSince(desktop,start,error) == 0);
    CHECK(changesSince(laptop,local,error) == 0);

    // Repeated timing updates and the eventual album credit belong to one listen.
    CHECK(run(desktop,"UPDATE history_play SET heard_ms=8000 WHERE id=1"));
    CHECK(run(desktop,"UPDATE history_play SET heard_ms=13000 WHERE id=1"));
    CHECK(changesSince(desktop,start,error) == 1);
    qint64 middle = -1, after = -1;
    CHECK(writePackage(desktop,file("middle"),start,middle,error));
    CHECK(run(desktop,"INSERT INTO history_recording VALUES(2,'Example','One','New Album',20000,'one','','')"));
    CHECK(run(desktop,"UPDATE history_play SET recording=2 WHERE id=1"));
    CHECK(edit(desktop, {{"genre","Rock"},{"year","1981"}}, {{"genre","Metal"}},
               R"(["Example","New Album","One"])"));
    CHECK(writePackage(desktop,file("later"),middle,after,error));
    CHECK(applyPackage(laptop,file("later"),error));
    CHECK(applyPackage(laptop,file("middle"),error));
    CHECK(applyPackage(laptop,file("first"),error));
    CHECK(first(laptop,"SELECT count(*) FROM history_play").toInt() == 2);
    CHECK(first(laptop,"SELECT sum(heard_ms) FROM history_play").toInt() == 16000);
    CHECK(first(laptop,"SELECT count(*) FROM history_play p JOIN history_recording r ON r.id=p.recording "
                       "WHERE p.heard_ms=13000 AND r.album='New Album' AND r.year='1981' "
                       "AND instr(r.search_terms,'metal')>0").toInt() == 1);
    CHECK(changesSince(laptop,local,error) == 0);

    // Different protected fields combine. A blank is distinct from clearing Keep.
    CHECK(edit(desktop, initial, {{"country",""},{"formed","1990"}}));
    CHECK(edit(laptop, {{"country","Chile"}}, {{"biography","Example formed in London."}}));
    qint64 left = -1, right = -1;
    CHECK(writePackage(desktop,file("desktop-edit"),after,left,error));
    CHECK(writePackage(laptop,file("laptop-edit"),local,right,error));
    CHECK(applyPackage(laptop,file("desktop-edit"),error));
    CHECK(applyPackage(desktop,file("laptop-edit"),error));
    CHECK(manual(laptop) == manual(desktop));
    CHECK(manual(laptop).value("formed") == QString("1990"));
    CHECK(manual(laptop).value("biography") == QString("Example formed in London."));
    CHECK(manual(laptop).contains("country") && manual(laptop).value("country").toString().isEmpty());
    const auto pending = conflicts(desktop,error);
    CHECK(pending.size() == 1 && pending.first().choices.size() == 2);
    CHECK(pending.first().entry.contains("Example") && pending.first().field.contains("country"));
    CHECK(!resolve(desktop,pending.first().id,-1,error));
    CHECK(resolve(desktop,pending.first().id,1,error));
    CHECK(!resolve(desktop,pending.first().id,0,error));
    CHECK(conflicts(desktop,error).isEmpty() && error.isEmpty());
    CHECK(!manual(desktop).contains("country"));
    CHECK(first(desktop,"SELECT country FROM history_artist").toString() == "Chile");
    CHECK(changesSince(desktop,left,error) == 1);
    qint64 solved = -1, snapshot = -1;
    CHECK(writePackage(desktop,file("resolution"),left,solved,error));
    CHECK(applyPackage(laptop,file("resolution"),error));
    CHECK(applyPackage(laptop,file("desktop-edit"),error));
    CHECK(applyPackage(laptop,file("laptop-edit"),error));
    CHECK(conflicts(laptop,error).isEmpty() && error.isEmpty());
    CHECK(!manual(laptop).contains("country"));
    CHECK(changesSince(laptop,right,error) == 0);

    // A consolidated snapshot must restore received rows as well as local ones.
    CHECK(writePackage(laptop,file("combined"),-1,snapshot,error));
    CHECK(!writePackage(laptop,file("combined"),-1,snapshot,error));
    CHECK(applyPackage(fresh,file("combined"),error,true));
    CHECK(first(fresh,"SELECT count(*) FROM history_play").toInt() == 2);
    CHECK(manual(fresh) == manual(desktop));
    CHECK(changesSince(fresh,0,error) == 0);
    CHECK(applyPackage(fresh,file("first"),error));
    CHECK(conflicts(fresh,error).isEmpty() && !manual(fresh).contains("country"));
    CHECK(first(fresh,"SELECT country FROM history_artist").toString() == "Chile");

    CHECK(QFile::copy(file("combined"),file("broken")));
    {
        auto broken = open("broken",file("broken"));
        CHECK(run(broken,"UPDATE encyclopedia SET state='broken'"));
        broken.close();
    }
    QSqlDatabase::removeDatabase("broken");
    CHECK(desktop.transaction());
    CHECK(clearMusic(desktop,error));
    CHECK(!applyPackage(desktop,file("broken"),error));
    CHECK(!hasMusic(desktop,error) && error.isEmpty());
    CHECK(desktop.rollback());
    CHECK(first(desktop,"SELECT count(*) FROM history_play").toInt() == 2);
    CHECK(clearMusic(desktop,error));
    CHECK(watermark(desktop,error) > solved);
    CHECK(first(desktop,"SELECT requests FROM catalog_usage").toInt() == 7);
    CHECK(!hasMusic(desktop,error) && error.isEmpty());
    CHECK(applyPackage(desktop,file("combined"),error));
    CHECK(changesSince(desktop,solved,error) == 0);
    CHECK(run(desktop,"UPDATE history_play SET heard_ms=16000 WHERE id=1"));
    CHECK(changesSince(desktop,solved,error) == 1);

    // An incoming transfer must see unsent edits, including long and non-ASCII text.
    // A choice shown in an old dialog must never overwrite a later correction.
    auto edits = manual(laptop);
    const auto biography = QString("A musician from Montréal. ").repeated(5000);
    edits["country"] = "Canada";
    edits["biography"] = biography;
    CHECK(edit(laptop, facts, edits));
    edits = manual(fresh);
    edits["country"] = "Austria";
    CHECK(edit(fresh, facts, edits));
    qint64 transfer = -1;
    CHECK(writePackage(laptop,file("remote-edit"),right,transfer,error));
    CHECK(applyPackage(fresh,file("remote-edit"),error,false));
    CHECK(manual(fresh).value("biography").toString() == biography);
    auto review = conflicts(fresh,error);
    CHECK(review.size() == 1 && review.first().choices.size() == 2);
    const auto stale = review.first().id;
    edits = manual(fresh);
    edits["country"] = "Denmark";
    CHECK(edit(fresh, facts, edits));
    CHECK(!resolve(fresh,stale,0,error));
    review = conflicts(fresh,error);
    CHECK(review.size() == 1 && review.first().id != stale && review.first().choices.size() == 2);
    CHECK(review.first().choices.at(0).contains("Canada") && review.first().choices.at(1).contains("Denmark"));
    CHECK(resolve(fresh,review.first().id,1,error));
    CHECK(writePackage(fresh,file("final-choice"),0,transfer,error));
    CHECK(applyPackage(laptop,file("final-choice"),error));
    CHECK(manual(laptop).value("country") == QString("Denmark"));
    CHECK(conflicts(laptop,error).isEmpty() && error.isEmpty());

    for (auto *database : {&desktop,&laptop,&fresh}) {
        const auto connection = database->connectionName();
        database->close();
        *database = {};
        QSqlDatabase::removeDatabase(connection);
    }
    return 0;
}
