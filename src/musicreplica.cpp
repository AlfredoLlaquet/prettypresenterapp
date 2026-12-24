#include "musicreplica.h"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QUrl>
#include <QUuid>
#include <QVariant>

namespace MusicReplica {
namespace {
struct Failure {
    QString reason;
};

void require(bool valid, const QString &reason = QStringLiteral("The downloaded music database is incomplete or invalid."))
{
    if (!valid)
        throw Failure{reason};
}

void checkCancellation()
{
    if (QThread::currentThread()->isInterruptionRequested())
        throw Failure{"The music transfer was canceled."};
}

template<typename Work>
bool attempt(QString &error, Work work)
{
    error.clear();
    try {
        work();
        return true;
    } catch (const Failure &problem) {
        error = problem.reason;
        return false;
    }
}

class Statement : public QSqlQuery {
public:
    Statement(QSqlDatabase database, const QString &sql) : QSqlQuery(database)
    {
        setForwardOnly(true);
        if (!prepare(sql)) failed();
    }

    void run(const QVariantList &values = {})
    {
        for (int i = 0; i < values.size(); ++i)
            bindValue(i, values.at(i));
        if (!exec()) failed();
    }

    bool advance()
    {
        if (next()) return true;
        if (lastError().isValid()) failed();
        return false;
    }

private:
    [[noreturn]] void failed() const
    {
        throw Failure{"Could not process the music database. " + lastError().text()};
    }
};

void execute(QSqlDatabase database, const QString &sql, const QVariantList &values = {})
{
    Statement query(database, sql);
    query.run(values);
}

qint64 number(QSqlDatabase database, const QString &sql, const QVariantList &values = {})
{
    Statement query(database, sql);
    query.run(values);
    require(query.advance(), "Could not read the music database.");
    return query.value(0).toLongLong();
}

// This scope also works inside the transaction that records the downloaded files.
class Savepoint {
    QSqlDatabase database;
    bool complete = false;
public:
    explicit Savepoint(QSqlDatabase connection) : database(connection)
    {
        execute(database, "SAVEPOINT presenter_music");
    }

    void commit()
    {
        execute(database, "RELEASE presenter_music");
        complete = true;
    }

    ~Savepoint()
    {
        if (complete) return;
        QSqlQuery query(database);
        query.exec("ROLLBACK TO presenter_music");
        query.exec("RELEASE presenter_music");
    }
};

QString identifier()
{
    return QUuid::createUuid().toString(QUuid::Id128);
}

bool validIdentifier(const QString &id)
{
    if (id.size() != 32) return false;
    for (QChar c : id)
        if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f')) return false;
    return true;
}

QByteArray compact(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QJsonObject parse(const QByteArray &bytes)
{
    const auto document = QJsonDocument::fromJson(bytes);
    require(document.isObject(), "Could not read an entry in the music encyclopedia.");
    return document.object();
}

QString keyFor(const QJsonArray &parts)
{
    return QString::fromUtf8(QJsonDocument(parts).toJson(QJsonDocument::Compact));
}

QJsonArray partsOf(const QString &name)
{
    auto parts = QJsonDocument::fromJson(name.toUtf8()).array();
    require(!parts.isEmpty() && parts.size() <= 3 && keyFor(parts) == name);
    for (const auto &part : parts) require(part.isString());
    return parts;
}

// Keep device preferences, spending limits and the results of failed requests on this computer.
const QMap<QString, QString> &fields()
{
    static const QMap<QString, QString> names{
        {"country", "Artist’s country"}, {"related", "Related artists"},
        {"biography", "Artist history"}, {"formed", "Year formed"},
        {"genre", "Genre"}, {"year", "First release year"}, {"albumYear", "Album year"},
        {"coverUrl", "Album cover address"}, {"photoUrl", "Artist photo address"},
        {"musicbrainz", "MusicBrainz artist identifier"}
    };
    return names;
}

void validateValue(const QString &field, const QJsonValue &value)
{
    require(value.isString());
    const QString text = value.toString();
    if (text.isEmpty()) return;
    if (field == "coverUrl" || field == "photoUrl") {
        const QUrl url(text, QUrl::StrictMode);
        require(url.isValid() && url.scheme() == "https" && !url.host().isEmpty() && url.userInfo().isEmpty());
    }
    if (field == "musicbrainz") require(!QUuid(text).isNull());
}

// A protected value has its own identity, even when two people typed the same text.
// Null means the editor explicitly cleared Keep. An empty string is a protected blank.
// Each edit remembers which earlier choices it replaced. A late copy of an earlier
// database therefore cannot resurrect a choice that has already been resolved.
QList<QJsonValue> choices(const QJsonObject &field)
{
    QMap<QString,QJsonValue> unique;
    const auto candidates = field.value("choices").toObject();
    for (auto it = candidates.begin(); it != candidates.end(); ++it)
        unique[it.value().isNull() ? "1" : "0" + it.value().toString()] = it.value();
    return unique.values();
}

bool hasConflicts(const QJsonObject &state)
{
    for (auto it = state.begin(); it != state.end(); ++it)
        if (choices(it.value().toObject()).size() > 1) return true;
    return false;
}

void project(const QJsonObject &state, QJsonObject &facts, QJsonObject &edits)
{
    for (auto it = state.begin(); it != state.end(); ++it) {
        const auto field = it.value().toObject();
        if (field.contains("fact")) facts[it.key()] = field.value("fact");
        const auto values = choices(field);
        if (values.isEmpty() || values.first().isNull()) edits.remove(it.key());
        else edits[it.key()] = values.first();
    }
}

void protect(QJsonObject &field, const QJsonValue &choice, bool resolveAll)
{
    auto replaced = field.value("replaced").toObject();
    auto candidates = field.value("choices").toObject();
    const auto previous = choices(field);
    for (auto it = candidates.begin(); it != candidates.end();) {
        if (resolveAll || it.value() == previous.first()) {
            replaced[it.key()] = true;
            it = candidates.erase(it);
        } else {
            ++it;
        }
    }
    candidates[identifier()] = choice;
    field["choices"] = candidates;
    field["replaced"] = replaced;
}

void recordChanges(QJsonObject &state, const QJsonObject &facts, const QJsonObject &edits)
{
    QJsonObject oldFacts, oldEdits;
    project(state, oldFacts, oldEdits);
    for (const auto &name : fields().keys()) {
        auto field = state.value(name).toObject();
        if (facts.contains(name) && facts.value(name) != oldFacts.value(name)) {
            validateValue(name, facts.value(name));
            field["fact"] = facts.value(name);
            field["generation"] = field.value("generation").toInteger() + 1;
            field["author"] = identifier();
        }
        if (edits.value(name) != oldEdits.value(name)) {
            if (edits.contains(name)) validateValue(name, edits.value(name));
            protect(field, edits.contains(name) ? edits.value(name) : QJsonValue(QJsonValue::Null), false);
        }
        if (!field.isEmpty()) state[name] = field;
    }
}

QJsonObject merge(const QJsonObject &left, const QJsonObject &right)
{
    QJsonObject state = left;
    for (auto it = right.begin(); it != right.end(); ++it) {
        checkCancellation();
        const auto name = it.key();
        const auto incoming = it.value().toObject();
        require(fields().contains(name) && !incoming.isEmpty());
        auto field = left.value(name).toObject();

        // For each automatic fact, keep the newest observed generation.
        // Break simultaneous ties identically on every machine.
        if (incoming.contains("fact")) {
            validateValue(name, incoming.value("fact"));
            const auto generation = incoming.value("generation").toInteger();
            const auto author = incoming.value("author").toString();
            require(generation > 0 && generation < (qint64(1) << 53) && validIdentifier(author));
            if (generation > field.value("generation").toInteger() ||
                (generation == field.value("generation").toInteger() && author > field.value("author").toString())) {
                for (const auto &key : {"generation", "author", "fact"}) field[key] = incoming.value(key);
            }
        }
        if (incoming.contains("choices")) {
            require(incoming.value("choices").isObject() && incoming.value("replaced").isObject());
            auto replaced = field.value("replaced").toObject();
            auto candidates = field.value("choices").toObject();
            const auto retired = incoming.value("replaced").toObject();
            const auto fresh = incoming.value("choices").toObject();
            require(!fresh.isEmpty());
            for (auto item = retired.begin(); item != retired.end(); ++item) {
                require(validIdentifier(item.key()) && item.value().toBool());
                replaced[item.key()] = true;
                candidates.remove(item.key());
            }
            for (auto item = fresh.begin(); item != fresh.end(); ++item) {
                require(validIdentifier(item.key()) && !retired.contains(item.key()));
                if (!item.value().isNull()) validateValue(name, item.value());
                if (replaced.contains(item.key())) continue;
                require(!candidates.contains(item.key()) || candidates.value(item.key()) == item.value());
                candidates[item.key()] = item.value();
            }
            require(!candidates.isEmpty());
            field["choices"] = candidates;
            field["replaced"] = replaced;
        }
        require(incoming.contains("choices") || incoming.contains("fact"));
        state[name] = field;
    }
    return state;
}

QJsonObject readState(QSqlDatabase database, const QString &name)
{
    Statement query(database, "SELECT state FROM music_catalog WHERE name=?");
    query.run({name});
    return query.advance() ? parse(query.value(0).toByteArray()) : QJsonObject();
}

void storeState(QSqlDatabase database, const QString &name, const QJsonObject &state, qint64 changed)
{
    execute(database, R"(
        INSERT INTO music_catalog(name,state,changed,conflict) VALUES(?,?,?,?)
        ON CONFLICT(name) DO UPDATE SET state=excluded.state, conflict=excluded.conflict,
            changed=max(music_catalog.changed,excluded.changed)
    )", {name, compact(state), changed, int(hasConflicts(state))});
}

void materialize(QSqlDatabase database, const QString &name, const QJsonObject &state, qint64 changed);

// Local application writes can replace an entire catalog entry. Compare its visible
// fields with the last synchronized values before importing or writing a package.
void captureEdits(QSqlDatabase database, bool conflictsOnly = false)
{
    const QString scope = conflictsOnly
        ? " WHERE d.name IN (SELECT name FROM music_catalog WHERE conflict=1)" : "";
    Statement pending(database, QString(R"(
        SELECT d.name,d.changed,e.facts,e.edits FROM music_dirty d
        LEFT JOIN catalog_entries e ON e.name=d.name
    )") + scope);
    QStringList handled, review;
    pending.run();
    while (pending.advance()) {
        checkCancellation();
        const auto name = pending.value(0).toString();
        const auto previous = readState(database, name);
        auto state = previous;
        recordChanges(state, parse(pending.value(2).toByteArray()), parse(pending.value(3).toByteArray()));
        if (previous != state) {
            storeState(database, name, state, pending.value(1).toLongLong());
            if (hasConflicts(previous)) review.append(name);
        }
        if (conflictsOnly) handled.append(name);
    }
    if (!conflictsOnly) execute(database, "DELETE FROM music_dirty");
    else for (const auto &name : handled) execute(database, "DELETE FROM music_dirty WHERE name=?", {name});
    // Editing one candidate may change which value the app displays while
    // the other choices await review. Keep the display consistent on every computer.
    for (const auto &name : review) materialize(database, name, readState(database, name), 0);
}

void beginImport(QSqlDatabase database)
{
    execute(database, "UPDATE music_clock SET loading=1");
    captureEdits(database);
}

void endImport(QSqlDatabase database)
{
    execute(database, "UPDATE music_clock SET loading=0");
}

QString searchTerms(const QString &artist, const QString &title, const QString &album,
                    const QString &genre, const QString &year)
{
    return QStringList{title,artist,album,genre,year}.join('\n')
        .normalized(QString::NormalizationForm_C).toCaseFolded();
}

QJsonObject visible(QSqlDatabase database, const QString &name)
{
    Statement read(database, "SELECT facts,edits FROM catalog_entries WHERE name=?");
    read.run({name});
    if (!read.advance()) return {};
    auto facts = parse(read.value(0).toByteArray());
    const auto edits = parse(read.value(1).toByteArray());
    for (auto it = edits.begin(); it != edits.end(); ++it) facts[it.key()] = it.value();
    return facts;
}

void indexArtist(QSqlDatabase database, const QString &artist, const QString &country)
{
    if (artist.isEmpty()) return;
    execute(database, R"(
        INSERT INTO history_artist(artist,country,country_search) VALUES(?,?,?)
        ON CONFLICT(artist) DO UPDATE SET country=excluded.country,country_search=excluded.country_search
        WHERE history_artist.country<>excluded.country
    )", {artist, country, country.toCaseFolded().normalized(QString::NormalizationForm_C)});
}

void refreshSearch(QSqlDatabase database, const QString &name)
{
    const auto parts = partsOf(name);
    if (parts.size() == 2) return;
    const auto artist = parts.first().toString();
    const auto artistInfo = visible(database, keyFor({artist}));
    if (parts.size() == 1) indexArtist(database, artist, artistInfo.value("country").toString(""));
    QString filter = "SELECT id,album,title FROM history_recording WHERE artist=?";
    QVariantList args{artist};
    if (parts.size() == 3) {
        filter += " AND title=? AND album=?";
        args << parts.at(2).toString() << parts.at(1).toString();
    }
    Statement recordings(database, filter);
    Statement update(database, R"(
        UPDATE history_recording SET genre=?,year=?,search_terms=? WHERE id=?
        AND (genre<>? OR year<>?)
    )");
    recordings.run(args);
    while (recordings.advance()) {
        checkCancellation();
        const auto album = recordings.value(1).toString();
        const auto title = recordings.value(2).toString();
        const auto info = visible(database, keyFor({artist,album,title}));
        const auto genre = info.value("genre").toString(artistInfo.value("genre").toString(""));
        const auto year = info.value("year").toString("");
        update.run({genre, year, searchTerms(artist,title,album,genre,year), recordings.value(0), genre, year});
    }
}

void materialize(QSqlDatabase database, const QString &name, const QJsonObject &state, qint64 changed)
{
    QJsonObject facts, edits;
    Statement current(database, "SELECT facts,edits FROM catalog_entries WHERE name=?");
    current.run({name});
    if (current.advance()) {
        facts = parse(current.value(0).toByteArray());
        edits = parse(current.value(1).toByteArray());
    }
    current.finish();
    project(state, facts, edits);
    execute(database, "INSERT OR REPLACE INTO catalog_entries(name,facts,edits) VALUES(?,?,?)",
            {name, compact(facts), compact(edits)});
    storeState(database, name, state, changed);
    refreshSearch(database, name);
}

void installTables(QSqlDatabase database)
{
    // A temporary database used to assemble a backup has no player or encyclopedia yet.
    const QStringList definitions{
        R"(CREATE TABLE IF NOT EXISTS history_recording(
            id INTEGER PRIMARY KEY,artist TEXT NOT NULL,title TEXT NOT NULL,album TEXT NOT NULL,
            length_ms INTEGER NOT NULL,search_terms TEXT NOT NULL,
            genre TEXT NOT NULL DEFAULT '',year TEXT NOT NULL DEFAULT '',UNIQUE(artist,title,album)))",
        R"(CREATE TABLE IF NOT EXISTS history_artist(
            artist TEXT PRIMARY KEY,country TEXT NOT NULL,country_search TEXT NOT NULL))",
        R"(CREATE TABLE IF NOT EXISTS history_play(
            id INTEGER PRIMARY KEY,recording INTEGER NOT NULL REFERENCES history_recording(id),
            started INTEGER NOT NULL,source TEXT NOT NULL,heard_ms INTEGER NOT NULL))",
        R"(CREATE TABLE IF NOT EXISTS catalog_entries(
            name TEXT PRIMARY KEY,facts BLOB NOT NULL,edits BLOB NOT NULL))",
        "CREATE TABLE IF NOT EXISTS catalog_usage(day TEXT PRIMARY KEY,requests INTEGER NOT NULL)",
        R"(CREATE TABLE IF NOT EXISTS music_clock(
            id INTEGER PRIMARY KEY CHECK(id=1), tick INTEGER NOT NULL, loading INTEGER NOT NULL))",
        R"(CREATE TABLE IF NOT EXISTS music_listens(
            play INTEGER PRIMARY KEY REFERENCES history_play(id) ON DELETE CASCADE,
            identity TEXT NOT NULL UNIQUE, version INTEGER NOT NULL, changed INTEGER NOT NULL))",
        R"(CREATE TABLE IF NOT EXISTS music_recordings(
            recording INTEGER PRIMARY KEY REFERENCES history_recording(id) ON DELETE CASCADE,changed INTEGER NOT NULL))",
        R"(CREATE TABLE IF NOT EXISTS music_catalog(
            name TEXT PRIMARY KEY,state BLOB NOT NULL,changed INTEGER NOT NULL,conflict INTEGER NOT NULL))",
        "CREATE TABLE IF NOT EXISTS music_dirty(name TEXT PRIMARY KEY,changed INTEGER NOT NULL)",
        "CREATE INDEX IF NOT EXISTS music_listens_by_change ON music_listens(changed)",
        "CREATE INDEX IF NOT EXISTS music_recordings_by_change ON music_recordings(changed)",
        "CREATE INDEX IF NOT EXISTS music_catalog_by_change ON music_catalog(changed)",
        "CREATE INDEX IF NOT EXISTS music_catalog_by_conflict ON music_catalog(conflict) WHERE conflict=1"
    };
    for (const auto &definition : definitions) execute(database, definition);

    // Allocate an identity once, in the same transaction that creates the listen.
    // Repeated five-second updates move one marker instead of growing a work queue.
    if (!number(database, "SELECT EXISTS(SELECT 1 FROM music_clock)")) {
        execute(database, "INSERT INTO music_clock VALUES(1,1,0)");
        execute(database, "INSERT INTO music_listens SELECT id,lower(hex(randomblob(16))),1,1 FROM history_play");
        execute(database, "INSERT INTO music_recordings SELECT id,1 FROM history_recording");
        execute(database, "INSERT INTO music_dirty SELECT name,1 FROM catalog_entries");
        captureEdits(database);
    }

    auto trigger = [&](const QString &name, const QString &event, const QString &body) {
        execute(database, "CREATE TRIGGER IF NOT EXISTS music_" + name + " AFTER " + event +
            " WHEN (SELECT loading FROM music_clock)=0 BEGIN "
            "UPDATE music_clock SET tick=tick+1; " + body + "; END");
    };
    trigger("listen_start","INSERT ON history_play",
        "INSERT INTO music_listens SELECT NEW.id,lower(hex(randomblob(16))),1,tick FROM music_clock");
    trigger("listen_update","UPDATE OF heard_ms,recording,started,source ON history_play",
        "UPDATE music_listens SET version=version+1,changed=(SELECT tick FROM music_clock) WHERE play=NEW.id");
    for (const QString &event : {QString("INSERT"), QString("UPDATE")}) {
        trigger("recording_" + event, (event == "UPDATE" ? "UPDATE OF length_ms" : event) + " ON history_recording",
            "INSERT INTO music_recordings VALUES(NEW.id,(SELECT tick FROM music_clock)) "
            "ON CONFLICT(recording) DO UPDATE SET changed=excluded.changed");
        trigger("entry_" + event, event + " ON catalog_entries",
            "INSERT INTO music_dirty VALUES(NEW.name,(SELECT tick FROM music_clock)) "
            "ON CONFLICT(name) DO UPDATE SET changed=excluded.changed");
    }
}

QString conflictId(const QString &name, const QString &key, const QJsonObject &field)
{
    return QString::fromLatin1(QCryptographicHash::hash(
        QJsonDocument(QJsonArray{name,key,field}).toJson(QJsonDocument::Compact),
        QCryptographicHash::Sha256).toHex());
}

struct ChoiceGroup {
    QString name;
    QString key;
    QJsonObject state;
    QList<QJsonValue> values;
    QString id;
};

template<typename Visitor>
void forEachConflict(QSqlDatabase database, Visitor visit)
{
    Statement query(database, "SELECT name,state FROM music_catalog WHERE conflict=1 ORDER BY name");
    query.run();
    while (query.advance()) {
        const auto name = query.value(0).toString();
        const auto state = parse(query.value(1).toByteArray());
        for (auto it = state.begin(); it != state.end(); ++it) {
            const auto field = it.value().toObject();
            const auto values = choices(field);
            if (values.size() < 2) continue;
            if (!visit(ChoiceGroup{name,it.key(),state,values,conflictId(name,it.key(),field)})) return;
        }
    }
}

Conflict describe(const ChoiceGroup &group)
{
    Conflict review;
    review.id = group.id;
    const auto parts = partsOf(group.name);
    const auto artist = parts.at(0).toString();
    if (parts.size() == 1) review.entry = "Artist — " + artist;
    if (parts.size() == 2) review.entry = "Album — " + parts.at(1).toString() + " by " + artist;
    if (parts.size() == 3) {
        review.entry = "Recording — " + parts.at(2).toString();
        if (!artist.isEmpty()) review.entry += " by " + artist;
        if (!parts.at(1).toString().isEmpty()) review.entry += " on " + parts.at(1).toString();
    }
    review.field = fields().value(group.key);
    for (const auto &choice : group.values) {
        if (choice.isNull()) review.choices.append("Clear Keep and use the automatic value");
        else if (choice.toString().isEmpty()) review.choices.append("Keep this field blank");
        else review.choices.append("Keep “" + choice.toString() + "”");
    }
    return review;
}

qint64 currentTick(QSqlDatabase database)
{
    return number(database, "SELECT tick FROM music_clock");
}

bool editsWaiting(QSqlDatabase database)
{
    return number(database, "SELECT EXISTS(SELECT 1 FROM music_dirty)");
}

} // namespace

bool initialize(QSqlDatabase database, QString &error)
{
    return attempt(error, [&] {
        Savepoint transaction(database);
        installTables(database);
        transaction.commit();
    });
}

bool hasMusic(QSqlDatabase database, QString &error)
{
    bool found = false;
    return attempt(error, [&] {
        found = number(database, "SELECT EXISTS(SELECT 1 FROM history_play) "
            "OR EXISTS(SELECT 1 FROM history_recording) OR EXISTS(SELECT 1 FROM music_catalog) "
            "OR EXISTS(SELECT 1 FROM music_dirty)");
    }) && found;
}

qint64 watermark(QSqlDatabase database, QString &error)
{
    qint64 value = -1;
    attempt(error, [&] { value = currentTick(database); });
    return value;
}

qint64 changesSince(QSqlDatabase database, qint64 since, QString &error)
{
    qint64 count = -1;
    attempt(error, [&] {
        count = number(database, R"(
            SELECT (SELECT count(*) FROM music_listens WHERE changed > ?)
                + (SELECT count(*) FROM music_recordings WHERE changed > ?)
                + (SELECT count(*) FROM music_catalog WHERE changed > ?)
                + (SELECT count(*) FROM music_dirty d LEFT JOIN music_catalog c ON c.name=d.name
                   WHERE d.changed > ? AND (c.name IS NULL OR c.changed <= ?))
        )", {since,since,since,since,since});
    });
    return count;
}

bool clearMusic(QSqlDatabase database, QString &error)
{
    return attempt(error, [&] {
        Savepoint transaction(database);
        execute(database, "UPDATE music_clock SET tick=tick+1");
        for (const auto &table : {"music_dirty","music_catalog","music_listens","music_recordings",
                                  "history_play","history_recording","history_artist","catalog_entries"})
            execute(database, QString("DELETE FROM ") + table);
        transaction.commit();
    });
}

QList<Conflict> conflicts(QSqlDatabase database, QString &error)
{
    QList<Conflict> results;
    if (!attempt(error, [&] {
        if (!number(database, "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE name='music_catalog')")) return;
        if (number(database, "SELECT EXISTS(SELECT 1 FROM music_catalog c JOIN music_dirty d "
                             "ON d.name=c.name WHERE c.conflict=1)")) {
            Savepoint transaction(database);
            execute(database, "UPDATE music_clock SET loading=1");
            captureEdits(database, true);
            endImport(database);
            transaction.commit();
        }
        forEachConflict(database, [&](const ChoiceGroup &item) {
            results.append(describe(item));
            return true;
        });
    })) results.clear();
    return results;
}

bool resolve(QSqlDatabase database, const QString &id, int index, QString &error)
{
    return attempt(error, [&] {
        Savepoint transaction(database);
        execute(database, "UPDATE music_clock SET loading=1");
        captureEdits(database, true);
        ChoiceGroup selection;
        forEachConflict(database, [&](const ChoiceGroup &group) {
            if (group.id != id) return true;
            selection = group;
            return false;
        });
        require(!selection.id.isEmpty() && index >= 0 && index < selection.values.size(),
                "The entry has changed. Reopen the list of conflicts and review its current values.");
        auto field = selection.state.value(selection.key).toObject();
        protect(field, selection.values.at(index), true);
        selection.state[selection.key] = field;
        execute(database, "UPDATE music_clock SET tick=tick+1");
        materialize(database, selection.name, selection.state, currentTick(database));
        endImport(database);
        transaction.commit();
    });
}

namespace {
// The drive receives only these four tables. No local settings, application
// bookkeeping, request counters or application triggers travel with the music.
const QStringList &packageSchema()
{
    static const QStringList definitions{
        "CREATE TABLE package(version INTEGER NOT NULL,full INTEGER NOT NULL)",
        "CREATE TABLE recordings(id INTEGER PRIMARY KEY,artist TEXT NOT NULL,title TEXT NOT NULL,"
        "album TEXT NOT NULL,length_ms INTEGER NOT NULL,genre TEXT NOT NULL,year TEXT NOT NULL,"
        "country TEXT NOT NULL,UNIQUE(artist,title,album))",
        "CREATE TABLE listens(identity TEXT PRIMARY KEY NOT NULL,version INTEGER NOT NULL,"
        "recording INTEGER NOT NULL REFERENCES recordings(id),started INTEGER NOT NULL,"
        "source TEXT NOT NULL,heard_ms INTEGER NOT NULL)",
        "CREATE TABLE encyclopedia(name TEXT PRIMARY KEY NOT NULL,state BLOB NOT NULL)"
    };
    return definitions;
}

struct Package {
    const QString name = "music-" + identifier();
    QSqlDatabase database = QSqlDatabase::addDatabase("QSQLITE", name);

    void open(const QString &path, bool readOnly)
    {
        if (readOnly) database.setConnectOptions("QSQLITE_OPEN_READONLY");
        database.setDatabaseName(path);
        require(database.open(), "Could not open the music transfer file. Check its location and permissions.");
        execute(database, "PRAGMA trusted_schema=OFF");
        if (readOnly) execute(database, "PRAGMA query_only=ON");
        execute(database, "PRAGMA foreign_keys=ON");
    }

    ~Package()
    {
        database.close();
        database = {};
        QSqlDatabase::removeDatabase(name);
    }
};

void validate(QSqlDatabase incoming, std::optional<bool> requireFull)
{
    auto expected = packageSchema();
    Statement schema(incoming, "SELECT type,sql FROM sqlite_master WHERE name NOT GLOB 'sqlite_*'");
    schema.run();
    while (schema.advance())
        require(schema.value(0).toString() == "table" && expected.removeOne(schema.value(1).toString()));
    require(expected.isEmpty());
    Statement header(incoming, "SELECT version,full,typeof(full) FROM package");
    header.run();
    require(header.advance() && header.value(0).toInt() == 1, "This music database uses an unsupported format.");
    const auto full = header.value(1).toInt();
    require(header.value(2).toString() == "integer" && (full == 0 || full == 1) && !header.advance());
    require(!requireFull.has_value() || *requireFull == bool(full),
            "This transfer does not contain the expected type of music data.");
    Statement integrity(incoming, "PRAGMA quick_check(1)");
    integrity.run();
    require(integrity.advance() && integrity.value(0).toString() == "ok");
    Statement links(incoming, "PRAGMA foreign_key_check");
    links.run();
    require(!links.advance());
}

void copyRows(QSqlDatabase database, QSqlDatabase output, const QString &select, const QVariantList &args,
              const QString &insert, int columns)
{
    Statement source(database, select);
    Statement target(output, insert);
    source.run(args);
    QVariantList row;
    row.reserve(columns);
    while (source.advance()) {
        checkCancellation();
        row.clear();
        for (int i = 0; i < columns; ++i) row.append(source.value(i));
        target.run(row);
    }
}

void exportMusic(QSqlDatabase database, QSqlDatabase output, qint64 since)
{
    Savepoint writing(output);
    for (const auto &definition : packageSchema()) execute(output, definition);
    execute(output, "INSERT INTO package VALUES (1,?)", {int(since < 0)});
    // A changed listen carries its recording, even when the previous change to
    // that recording was in an older package. It can therefore arrive first.
    copyRows(database, output, R"(
        SELECT r.id,r.artist,r.title,r.album,r.length_ms,r.genre,r.year,coalesce(a.country,'')
        FROM history_recording r LEFT JOIN history_artist a ON a.artist=r.artist
        WHERE r.id IN (
            SELECT recording FROM music_recordings WHERE changed>?
            UNION
            SELECT p.recording FROM music_listens l JOIN history_play p ON p.id=l.play WHERE l.changed>?
        )
    )", {since,since}, "INSERT INTO recordings VALUES(?,?,?,?,?,?,?,?)", 8);
    copyRows(database, output, R"(
        SELECT l.identity,l.version,p.recording,p.started,p.source,p.heard_ms
        FROM music_listens l JOIN history_play p ON p.id=l.play WHERE l.changed>?
    )", {since}, "INSERT INTO listens VALUES(?,?,?,?,?,?)", 6);
    copyRows(database, output, "SELECT name,state FROM music_catalog WHERE changed>?", {since},
             "INSERT INTO encyclopedia VALUES(?,?)", 2);
    writing.commit();
}

void importRecordings(QSqlDatabase database, QSqlDatabase incoming)
{
    execute(database, "CREATE TEMP TABLE music_mapping(remote INTEGER PRIMARY KEY,local INTEGER NOT NULL)");
    Statement read(incoming, "SELECT id,artist,title,album,length_ms,genre,year,country FROM recordings");
    Statement insert(database, R"(
        INSERT INTO history_recording(artist,title,album,length_ms,genre,year,search_terms)
        VALUES(?,?,?,?,?,?,?)
        ON CONFLICT(artist,title,album) DO UPDATE SET length_ms=excluded.length_ms
        WHERE excluded.length_ms>history_recording.length_ms
    )");
    Statement artistCountry(database, R"(
        INSERT OR IGNORE INTO history_artist(artist,country,country_search) VALUES(?,?,?)
    )");
    Statement mapping(database, R"(
        INSERT INTO music_mapping(remote,local)
        SELECT ?,id FROM history_recording WHERE artist=? AND title=? AND album=?
    )");
    Statement localFields(database, "SELECT EXISTS(SELECT 1 FROM music_catalog WHERE name IN (?,?))");
    const bool checkExisting = number(database, "SELECT EXISTS(SELECT 1 FROM music_catalog)");
    read.run();
    while (read.advance()) {
        checkCancellation();
        const auto artist = read.value(1).toString();
        const auto title = read.value(2).toString();
        const auto album = read.value(3).toString();
        const auto genre = read.value(5).toString();
        const auto year = read.value(6).toString();
        const auto country = read.value(7).toString();
        require(!title.isEmpty());
        insert.run({artist,title,album,read.value(4),genre,year,searchTerms(artist,title,album,genre,year)});
        if (!artist.isEmpty()) artistCountry.run({artist,country,country.toCaseFolded()});
        mapping.run({read.value(0),artist,title,album});
        require(mapping.numRowsAffected() == 1);
        if (checkExisting && insert.numRowsAffected() == 1) {
            const auto recording = keyFor({artist,album,title});
            localFields.run({recording,keyFor({artist})});
            require(localFields.advance());
            if (localFields.value(0).toBool()) refreshSearch(database, recording);
            localFields.finish();
        }
    }
    execute(database, "INSERT OR IGNORE INTO music_recordings SELECT local,0 FROM music_mapping");
}

void importListens(QSqlDatabase database, QSqlDatabase incoming)
{
    Statement read(incoming, "SELECT identity,version,recording,started,source,heard_ms FROM listens");
    Statement lookup(database, R"(
        SELECT l.play,l.version,p.started,p.source,p.heard_ms FROM music_listens l
        JOIN history_play p ON l.play=p.id WHERE l.identity=?
    )");
    Statement insert(database, R"(
        INSERT INTO history_play(recording,started,source,heard_ms)
        VALUES((SELECT local FROM music_mapping WHERE remote=?),?,?,?)
    )");
    Statement assign(database, "INSERT INTO music_listens(play,identity,version,changed) VALUES(?,?,?,0)");
    Statement update(database, R"(
        UPDATE history_play SET recording=(SELECT local FROM music_mapping WHERE remote=?),heard_ms=?
        WHERE id=?
    )");
    Statement version(database, "UPDATE music_listens SET version=? WHERE play=?");
    read.run();
    while (read.advance()) {
        checkCancellation();
        const auto id = read.value(0).toString();
        const auto revision = read.value(1).toLongLong();
        const auto heard = read.value(5).toLongLong();
        require(validIdentifier(id) && revision > 0 && heard >= 0);
        lookup.run({id});
        if (!lookup.advance()) {
            insert.run({read.value(2),read.value(3),read.value(4),heard});
            assign.run({insert.lastInsertId(),id,revision});
            continue;
        }
        const auto local = lookup.value(0);
        const auto previous = lookup.value(1).toLongLong();
        const auto elapsed = lookup.value(4).toLongLong();
        require(read.value(3).toLongLong() == lookup.value(2).toLongLong() &&
                read.value(4).toString() == lookup.value(3).toString());
        lookup.finish();
        // One machine owns a live listen. Its next save may add a late album
        // credit without changing the amount of time heard.
        if (revision > previous || (revision == previous && heard > elapsed)) {
            update.run({read.value(2),qMax(heard,elapsed),local});
            version.run({revision,local});
        }
    }
    execute(database, "DROP TABLE temp.music_mapping");
}

void importEncyclopedia(QSqlDatabase database, QSqlDatabase incoming)
{
    Statement read(incoming, "SELECT name,state FROM encyclopedia");
    read.run();
    while (read.advance()) {
        checkCancellation();
        const auto name = read.value(0).toString();
        const auto local = readState(database, name);
        const auto result = merge(local, parse(read.value(1).toByteArray()));
        require(!result.isEmpty());
        if (result != local) materialize(database, name, result, 0);
    }
}
} // namespace

bool writePackage(QSqlDatabase database, const QString &path, qint64 since, qint64 &through, QString &error)
{
    through = -1;
    bool created = false;
    bool success = attempt(error, [&] {
        require(since >= -1, "Could not determine which music changes to send.");
        QFile destination(path);
        require(destination.open(QIODevice::NewOnly | QIODevice::WriteOnly),
                "Could not create the music transfer file. Check the folder and available space.");
        destination.close();
        created = true;
        Package package;
        package.open(path, false);
        for (;;) {
            checkCancellation();
            if (editsWaiting(database)) {
                Savepoint capture(database);
                beginImport(database);
                endImport(database);
                capture.commit();
            }
            // Read the sequence and the rows in a single SQLite snapshot. If
            // another edit landed just before the snapshot, capture it too.
            Savepoint reading(database);
            const auto last = currentTick(database);
            if (editsWaiting(database)) {
                reading.commit();
                continue;
            }
            require(last >= since, "The local music database was restored from an earlier copy. Reconnect the drive.");
            exportMusic(database, package.database, since);
            reading.commit();
            through = last;
            break;
        }
    });
    if (!success && created) QFile::remove(path);
    return success;
}

bool applyPackage(QSqlDatabase database, const QString &path, QString &error, std::optional<bool> requireFull)
{
    return attempt(error, [&] {
        Package package;
        package.open(path, true);
        Savepoint reading(package.database);
        validate(package.database, requireFull);
        Savepoint transaction(database);
        beginImport(database);
        importRecordings(database, package.database);
        importListens(database, package.database);
        importEncyclopedia(database, package.database);
        endImport(database);
        reading.commit();
        transaction.commit();
    });
}
} // namespace MusicReplica
