#include "history.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QTableWidget>
#include <QTimer>
#include <QVariant>
#include <QVBoxLayout>

#include <deque>
#include <utility>

namespace {

QString label(const QString &value)
{
    // Null QStrings must not bind to SQL NULL, even when a player omits an album.
    return value.trimmed().isEmpty() ? QStringLiteral("") : value.trimmed().normalized(QString::NormalizationForm_C);
}

Track normalized(Track track)
{
    track.title = label(track.title);
    track.artist = label(track.artist);
    track.album = label(track.album);
    track.source = label(track.source);
    return track;
}

bool sameRecording(const Track &a, const Track &b)
{
    return a.title == b.title && a.artist == b.artist && a.album == b.album;
}

bool compatible(const QString &a, const QString &b)
{
    return a.isEmpty() || b.isEmpty() || a == b;
}

bool repeats(const Track &previous, const Track &next, qint64 interval)
{
    // A natural repeat crosses the end of the recording. A backward seek alone
    // provides no evidence that the player reached the end.
    if (!previous.playing || !next.playing || previous.durationMs < 3500 ||
        previous.positionMs < 0 || next.positionMs < 0 ||
        next.positionMs > 1800 || previous.positionMs <= next.positionMs)
        return false;
    const auto left = previous.durationMs - previous.positionMs;
    return left >= -500 && left <= 2000 && left + next.positionMs <= interval + 600;
}

QString searchable(const Track &track, const Info &info = {})
{
    return QStringList{track.title, track.artist, track.album, info.genre, info.year}
        .join(QLatin1Char('\n')).normalized(QString::NormalizationForm_C).toCaseFolded();
}

bool run(QSqlQuery &query, const QString &sql, const QVariantList &values)
{
    if (!query.prepare(sql))
        return false;
    for (const auto &value : values)
        query.addBindValue(value);
    return query.exec();
}

bool ensureRecording(QSqlQuery &query, const Track &track, bool fromPlayer)
{
    // A delayed encyclopedia response can still carry an earlier duration.
    // Only the player can revise an existing recording's playback time.
    return run(query, R"(
        INSERT INTO history_recording(artist, title, album, length_ms, search_terms)
        VALUES(?, ?, ?, ?, ?)
        ON CONFLICT(artist, title, album) DO UPDATE SET length_ms=excluded.length_ms
        WHERE ? AND excluded.length_ms > 0 AND excluded.length_ms <> history_recording.length_ms
    )", {track.artist, track.title, track.album, track.durationMs, searchable(track), int(fromPlayer)});
}

// Build this index only for the history window. Its rows disappear when the
// connection closes. Existing databases and incoming albums need no conversion.
bool loadAlbumYears(QSqlDatabase database, QString &error)
{
    QSqlQuery read(database), insert(database);
    read.setForwardOnly(true);
    if (!read.exec("DELETE FROM temp.history_album_years")) {
        error = read.lastError().text();
        return false;
    }
    if (!database.tables().contains("catalog_entries")) return true;
    if (!read.exec(R"(
            SELECT name,facts,edits FROM catalog_entries
            WHERE instr(facts,'"albumYear"') OR instr(edits,'"albumYear"')
        )") || !insert.prepare("INSERT INTO temp.history_album_years VALUES(?,?,?)")) {
        error = read.lastError().isValid() ? read.lastError().text() : insert.lastError().text();
        return false;
    }
    while (read.next()) {
        const auto parts = QJsonDocument::fromJson(read.value(0).toByteArray()).array();
        if (parts.size() != 2) continue;
        const auto edits = QJsonDocument::fromJson(read.value(2).toByteArray()).object();
        const auto source = edits.contains("albumYear") ? edits :
            QJsonDocument::fromJson(read.value(1).toByteArray()).object();
        const auto year = source.value("albumYear").toString();
        if (year.isEmpty()) continue;
        insert.bindValue(0, parts.at(0).toString());
        insert.bindValue(1, parts.at(1).toString());
        insert.bindValue(2, year);
        if (!insert.exec()) {
            error = insert.lastError().text();
            return false;
        }
    }
    if (read.lastError().isValid()) {
        error = read.lastError().text();
        return false;
    }
    return true;
}

QString formattedTime(qint64 milliseconds)
{
    const qint64 seconds = milliseconds / 1000;
    return QStringLiteral("%1:%2:%3").arg(seconds / 3600)
        .arg((seconds / 60) % 60, 2, 10, QLatin1Char('0')).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

QString formattedDate(const QDateTime &date)
{
    return date.isValid() ? date.toLocalTime().toString(QStringLiteral("MMM d, yyyy h:mm AP"))
                          : QStringLiteral("None");
}

struct Session {
    Track track;
    qint64 started = 0;
    qint64 id = 0;
    qint64 heard = 0;
    qint64 saved = 0;
    bool labelsChanged = false;
};

} // namespace

struct History::Data {
    QElapsedTimer clock;
    QSqlDatabase database;
    QPointer<QDialog> window;
    QString error;
    bool ready = false, pausedForRestore = false;
    bool albumYearsLoaded = false;
    qint64 thresholdMs = 0;
    qint64 lastObservation = 0;
    qint64 missingSince = -1;
    qint64 retryAfter = 0;
    Session current;
    std::deque<Session> pending;

    // Cache one calculation. The clock on the panel can advance every second
    // without scanning every play by the same artist again.
    Track cachedTrack;
    Stats cachedStats;
    qint64 cachedHeard = 0;
};

History::History(QObject *parent) : QObject(parent), data(std::make_unique<Data>())
{
    data->clock.start();
}

History::~History()
{
    delete data->window.data();
    data->retryAfter = 0;
    finish();
}

QString History::lastError() const
{
    return data->error;
}

void History::report(const QString &message)
{
    if (data->error == message)
        return;
    data->error = message;
    emit problem(message);
}

bool History::open(const QString &databasePath)
{
    auto &d = *data;
    if (d.ready)
        return d.database.databaseName() == databasePath;
    if (!d.database.isValid())
        d.database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    d.database.setDatabaseName(databasePath);
    d.database.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=350"));
    if (!d.database.open()) {
        report(tr("Could not open the listening history in %1. %2").arg(databasePath, d.database.lastError().text()));
        return false;
    }

    QSqlQuery query(d.database);
    const QStringList statements = {
        QStringLiteral("PRAGMA journal_mode=WAL"),
        QStringLiteral("PRAGMA foreign_keys=ON"),
        QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS history_recording(
                id INTEGER PRIMARY KEY,
                artist TEXT NOT NULL, title TEXT NOT NULL, album TEXT NOT NULL,
                length_ms INTEGER NOT NULL, search_terms TEXT NOT NULL,
                genre TEXT NOT NULL DEFAULT '', year TEXT NOT NULL DEFAULT '',
                UNIQUE(artist, title, album))
        )"),
        QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS history_artist(
                artist TEXT PRIMARY KEY, country TEXT NOT NULL, country_search TEXT NOT NULL)
        )"),
        QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS history_play(
                id INTEGER PRIMARY KEY,
                recording INTEGER NOT NULL REFERENCES history_recording(id),
                started INTEGER NOT NULL, source TEXT NOT NULL, heard_ms INTEGER NOT NULL)
        )"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS history_by_recording ON history_play(recording, heard_ms, started)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS history_by_time ON history_play(started)")
    };
    for (const auto &statement : statements) {
        if (!query.exec(statement)) {
            report(tr("Could not prepare the listening history in %1. %2").arg(databasePath, query.lastError().text()));
            return false;
        }
    }
    d.error.clear();
    d.ready = true;
    return true;
}

void History::setThreshold(int seconds)
{
    auto &d = *data;
    const qint64 milliseconds = qMax(0, seconds) * 1000LL;
    if (d.thresholdMs == milliseconds)
        return;
    d.thresholdMs = milliseconds;
    d.cachedTrack = {};
    if (d.current.id && d.current.saved != d.current.heard)
        save();
    emit changed();
}

void History::finish()
{
    auto &d = *data;
    if (d.current.track.valid()) {
        if (!d.current.id || d.current.saved != d.current.heard || d.current.labelsChanged)
            d.pending.push_back(d.current);
        d.current = {};
        d.cachedTrack = {};
        d.missingSince = -1;
    }
    if (!d.pending.empty())
        save();
}

bool History::finishListening(bool pauseWrites)
{
    data->retryAfter = 0;
    finish();
    if (!data->pending.empty()) return false;
    data->pausedForRestore = pauseWrites;
    return true;
}

void History::save()
{
    auto &d = *data;
    if (!d.ready || d.pausedForRestore || d.clock.elapsed() < d.retryAfter)
        return;

    while (!d.pending.empty() || d.current.track.valid()) {
        const bool current = d.pending.empty();
        auto &session = current ? d.current : d.pending.front();
        auto &track = session.track;
        const bool newRow = !session.id;
        const bool findRecording = newRow || session.labelsChanged;
        QSqlQuery query(d.database);
        auto failed = [&](const QString &reason) {
            d.retryAfter = d.clock.elapsed() + 3000;
            report(tr("Could not save listening history. The app will try again while it is running. %1").arg(reason));
        };

        if (findRecording) {
            if (!d.database.transaction()) {
                failed(d.database.lastError().text());
                return;
            }
            if (!ensureRecording(query, track, true) ||
                !run(query, "SELECT id FROM history_recording WHERE artist=? AND title=? AND album=?",
                     {track.artist, track.title, track.album}) || !query.next()) {
                d.database.rollback();
                failed(query.lastError().text());
                return;
            }
            const auto recording = query.value(0);
            query.finish();
            const bool ok = newRow
                ? run(query, "INSERT INTO history_play(recording,started,source,heard_ms) VALUES(?,?,?,?)",
                      {recording, session.started, track.source, session.heard})
                : run(query, "UPDATE history_play SET recording=?, heard_ms=? WHERE id=?",
                      {recording, session.heard, session.id});
            const qint64 playId = newRow && ok ? query.lastInsertId().toLongLong() : session.id;
            if (!ok || !playId || !d.database.commit()) {
                const auto reason = ok ? d.database.lastError().text() : query.lastError().text();
                d.database.rollback();
                failed(reason);
                return;
            }
            session.id = playId;
            session.labelsChanged = false;
            d.cachedTrack = {};
        } else if (session.saved != session.heard &&
                   !run(query, "UPDATE history_play SET heard_ms=? WHERE id=?", {session.heard, session.id})) {
            failed(query.lastError().text());
            return;
        }

        if (!current || (session.saved < d.thresholdMs && session.heard >= d.thresholdMs))
            d.cachedTrack = {};
        session.saved = session.heard;
        d.error.clear();
        if (current)
            break;
        d.pending.pop_front();
    }
    emit changed();
}

void History::observe(const Track &track)
{
    observeAt(track, data->clock.elapsed(), QDateTime::currentMSecsSinceEpoch());
}

void History::observeAt(Track track, qint64 now, qint64 wallTime)
{
    auto &d = *data;
    if (!d.ready)
        return;
    track = normalized(track);
    auto &session = d.current;
    auto &previous = session.track;
    const qint64 interval = qBound<qint64>(0LL, now - d.lastObservation, 4000LL);
    d.lastObservation = now;
    if (previous.playing && d.missingSince < 0)
        session.heard += interval;

    if (!d.pending.empty() && now >= d.retryAfter)
        save();

    if (!track.valid()) {
        if (previous.valid() && d.missingSince < 0) {
            d.missingSince = now;
            save();
        } else if (d.missingSince >= 0 && now - d.missingSince >= 2500) {
            finish();
        }
        return;
    }

    if (previous.valid()) {
        const bool afterStop = d.missingSince >= 0 &&
            (now - d.missingSince >= 2500 ||
             (previous.positionMs > 3000 && track.positionMs >= 0 && track.positionMs < 1000));
        const bool compatibleLabels = previous.title == track.title &&
            compatible(previous.artist, track.artist) && compatible(previous.album, track.album);
        if (!compatibleLabels || afterStop || repeats(previous, track, interval)) {
            finish();
        } else {
            if (track.artist.isEmpty())
                track.artist = previous.artist;
            if (track.album.isEmpty())
                track.album = previous.album;
            if (track.durationMs <= 0)
                track.durationMs = previous.durationMs;
            session.labelsChanged |= !sameRecording(previous, track) ||
                (track.durationMs > 0 && (previous.durationMs <= 0 ||
                 (track.source == "YouTube Music" && track.durationMs != previous.durationMs)));
        }
    }
    d.missingSince = -1;
    if (!previous.valid()) {
        if (!track.playing)
            return;
        session.started = wallTime;
    }
    const bool paused = previous.playing && !track.playing;
    previous = std::move(track);
    if (!session.id || session.labelsChanged || paused || session.heard - session.saved >= 5000 ||
        (session.saved < d.thresholdMs && session.heard >= d.thresholdMs))
        save();
}

void History::rememberInfo(const Track &input, const Info &info)
{
    auto &d = *data;
    if (!d.ready || d.pausedForRestore || !input.valid())
        return;
    const auto track = normalized(input);
    QSqlQuery query(d.database);
    bool changedArtist = false;
    bool changedAlbum = false;
    if (d.albumYearsLoaded && !track.album.isEmpty()) {
        const auto year = label(info.albumYear);
        const bool ok = year.isEmpty()
            ? run(query, "DELETE FROM temp.history_album_years WHERE artist=? AND album=?",
                  {track.artist, track.album})
            : run(query, R"(
                INSERT INTO temp.history_album_years VALUES(?,?,?)
                ON CONFLICT(artist,album) DO UPDATE SET year=excluded.year
                WHERE history_album_years.year<>excluded.year
            )", {track.artist, track.album, year});
        if (!ok) d.albumYearsLoaded = false;
        changedAlbum = !ok || query.numRowsAffected() > 0;
    }
    if (!track.artist.isEmpty()) {
        const auto country = label(info.country);
        if (!run(query, R"(
            INSERT INTO history_artist(artist,country,country_search) VALUES(?,?,?)
            ON CONFLICT(artist) DO UPDATE SET country=excluded.country, country_search=excluded.country_search
            WHERE history_artist.country<>excluded.country
        )", {track.artist, country, label(country.toCaseFolded())})) {
            report(tr("Could not save the artist’s country in the listening history. %1").arg(query.lastError().text()));
            return;
        }
        changedArtist = query.numRowsAffected() > 0;
    }
    if (!ensureRecording(query, track, false) ||
        !run(query, R"(
            UPDATE history_recording SET genre=?, year=?, search_terms=?
            WHERE artist=? AND title=? AND album=? AND (genre<>? OR year<>?)
        )", {label(info.genre), label(info.year), searchable(track, info), track.artist,
             track.title, track.album, label(info.genre), label(info.year)})) {
        report(tr("Could not save the song details in the listening history. %1").arg(query.lastError().text()));
    } else if (changedArtist || changedAlbum || query.numRowsAffected() > 0) {
        emit changed();
    }
}

Stats History::stats(const Track &input)
{
    auto &d = *data;
    if (!d.ready || !input.valid())
        return {};
    const auto track = normalized(input);
    const bool sameArtist = !track.artist.isEmpty() && d.current.track.artist == track.artist;
    if (sameRecording(track, d.cachedTrack)) {
        auto result = d.cachedStats;
        if (sameArtist)
            result.artistMs += d.current.heard - d.cachedHeard;
        return result;
    }

    QSqlQuery query(d.database);
    auto sql = QStringLiteral(R"(
        SELECT r.title, r.album, COUNT(CASE WHEN p.heard_ms>=? THEN 1 END),
               MIN(CASE WHEN p.heard_ms>=? THEN p.started END),
               MAX(CASE WHEN p.heard_ms>=? AND p.id<>? THEN p.started END),
               SUM(p.heard_ms)
        FROM history_recording r JOIN history_play p ON p.recording=r.id
        WHERE r.artist=?
    )");
    QVariantList values{d.thresholdMs, d.thresholdMs, d.thresholdMs, d.current.id, track.artist};
    if (track.artist.isEmpty()) {
        sql += " AND r.title=? AND r.album=?";
        values.append(track.title);
        values.append(track.album);
    }
    if (!run(query, sql + " GROUP BY r.id", values)) {
        report(tr("Could not read the listening statistics. %1").arg(query.lastError().text()));
        return {};
    }

    Stats result;
    while (query.next()) {
        if (!track.artist.isEmpty())
            result.artistMs += query.value(5).toLongLong();
        if (query.value(0).toString() == track.title && query.value(1).toString() == track.album) {
            result.plays = query.value(2).toLongLong();
            if (!query.isNull(3))
                result.first = QDateTime::fromMSecsSinceEpoch(query.value(3).toLongLong());
            if (!query.isNull(4))
                result.previous = QDateTime::fromMSecsSinceEpoch(query.value(4).toLongLong());
        }
    }
    if (sameArtist)
        result.artistMs += d.current.heard - d.current.saved;

    d.cachedTrack = track;
    d.cachedStats = result;
    d.cachedHeard = d.current.heard;
    return result;
}

class ListeningWindow final : public QDialog {
public:
    explicit ListeningWindow(History &owner) : history(owner)
    {
        setWindowTitle(tr("Listening history — Pretty Presenter™"));
        setAttribute(Qt::WA_QuitOnClose, false);
        resize(1040, 575);
        auto *layout = new QVBoxLayout(this);
        auto *filters = new QHBoxLayout;
        auto *dates = new QHBoxLayout;
        auto *controls = new QHBoxLayout;
        auto *clear = new QPushButton(tr("Clear filters"));
        auto *closeButton = new QPushButton(tr("Close"));
        search->setAccessibleName(tr("Search listening history"));
        search->setObjectName("historySearch");
        search->setClearButtonEnabled(true);
        search->setPlaceholderText(tr("Search by title, artist, album, genre, country, recording year or album year"));
        kind->addItems({tr("All listens"), tr("Counted plays"), tr("Below the play threshold")});
        kind->setAccessibleName(tr("Which listens to show"));
        filters->addWidget(search, 1);
        filters->addWidget(kind);
        filters->addWidget(clear);
        dates->addWidget(useDates);
        for (auto *field : {from, through}) {
            field->setCalendarPopup(true);
            field->setEnabled(false);
            field->setDisplayFormat(QStringLiteral("MMM d, yyyy"));
            connect(useDates, &QCheckBox::toggled, field, &QWidget::setEnabled);
        }
        from->setAccessibleName(tr("First listening date"));
        through->setAccessibleName(tr("Last listening date"));
        dates->addWidget(from);
        dates->addWidget(new QLabel(tr("through")));
        dates->addWidget(through);
        dates->addStretch();
        dates->addWidget(threshold);

        table->setColumnCount(9);
        table->setHorizontalHeaderLabels({tr("Started"), tr("Title"), tr("Artist"), tr("Album"),
            tr("Time heard"), tr("Year"), tr("Genre"), tr("Country"), tr("Player")});
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setAlternatingRowColors(true);
        table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionsMovable(true);
        table->setAccessibleName(tr("Listens, most recent first"));
        const int unit = fontMetrics().horizontalAdvance(QLatin1Char('0'));
        const QList<int> widths{24, 23, 18, 19, 13, 8, 16, 16, 16};
        for (int i = 0; i < widths.size(); ++i)
            table->setColumnWidth(i, widths.at(i) * unit);

        summary->setWordWrap(true);
        summary->setTextFormat(Qt::PlainText);
        summary->setTextInteractionFlags(Qt::TextSelectableByMouse);
        controls->addWidget(newer);
        controls->addWidget(older);
        controls->addWidget(page);
        controls->addStretch();
        controls->addWidget(details);
        controls->addWidget(closeButton);
        layout->addLayout(filters);
        layout->addLayout(dates);
        layout->addWidget(table, 1);
        layout->addWidget(summary);
        layout->addLayout(controls);
        for (auto *button : {newer, older, details, closeButton, clear})
            button->setAutoDefault(false);

        refresh.setSingleShot(true);
        refresh.setInterval(200);
        connect(&refresh, &QTimer::timeout, this, &ListeningWindow::reload);
        connect(&owner, &History::changed, this, [this] {
            if (isVisible() && !refresh.isActive())
                refresh.start();
        });
        auto refilter = [this] {
            cursors.clear();
            refresh.start();
        };
        connect(search, &QLineEdit::textChanged, this, refilter);
        connect(kind, &QComboBox::currentIndexChanged, this, refilter);
        connect(useDates, &QCheckBox::toggled, this, refilter);
        connect(from, &QDateEdit::dateChanged, this, refilter);
        connect(through, &QDateEdit::dateChanged, this, refilter);
        connect(clear, &QPushButton::clicked, this, [this] {
            search->clear();
            kind->setCurrentIndex(0);
            useDates->setChecked(false);
            cursors.clear();
            reload();
            search->setFocus();
        });
        connect(newer, &QPushButton::clicked, this, [this] {
            if (!cursors.isEmpty())
                cursors.removeLast();
            reload();
        });
        connect(older, &QPushButton::clicked, this, [this] {
            if (!rows.isEmpty())
                cursors.append({rows.constLast().started, rows.constLast().id});
            reload();
        });
        connect(table, &QTableWidget::itemSelectionChanged, this, &ListeningWindow::describe);
        auto inspect = [this] {
            int row = table->currentRow();
            if (row >= 0 && row < rows.size())
                emit history.selected(rows.at(row).track);
        };
        connect(table, &QTableWidget::cellActivated, this, inspect);
        connect(details, &QPushButton::clicked, this, inspect);
        connect(closeButton, &QPushButton::clicked, this, &QWidget::hide);
    }

    void resetPages()
    {
        cursors.clear();
        rows.clear();
        if (isVisible()) reload();
    }

    void reload()
    {
        refresh.stop();
        auto &d = *history.data;
        const int oldRow = table->currentRow();
        const qint64 selectedId = oldRow >= 0 && oldRow < rows.size() ? rows.at(oldRow).id : 0;
        const int horizontal = table->horizontalScrollBar()->value();
        const int vertical = table->verticalScrollBar()->value();
        threshold->setText(d.thresholdMs == 0 ? tr("Every listen counts as a play.")
            : d.thresholdMs == 1000 ? tr("A play counts after one second.")
                                    : tr("A play counts after %1 seconds.").arg(d.thresholdMs / 1000));
        table->blockSignals(true);
        table->setUpdatesEnabled(false);
        rows.clear();
        table->setRowCount(0);
        details->setEnabled(false);
        newer->setEnabled(!cursors.isEmpty());
        older->setEnabled(false);
        page->clear();
        QString filter = QStringLiteral(R"(
            SELECT p.id, p.started, r.title, r.artist, r.album, p.heard_ms,
                   coalesce(nullif(r.year,''),y.year,''), r.genre, a.country, p.source, r.length_ms
            FROM history_play p JOIN history_recording r ON p.recording=r.id
            LEFT JOIN history_artist a ON a.artist=r.artist
            LEFT JOIN temp.history_album_years y ON y.artist=r.artist AND y.album=r.album
            WHERE 1=1
        )");
        QVariantList values;
        if (!cursors.isEmpty()) {
            filter += " AND (p.started,p.id) < (?,?)";
            values.append(cursors.constLast().first);
            values.append(cursors.constLast().second);
        }
        const auto term = search->text().simplified().normalized(QString::NormalizationForm_C).toCaseFolded();
        if (!term.isEmpty()) {
            // Search each recording once, even if it has thousands of listens.
            filter += " AND p.recording IN (SELECT t.id FROM history_recording t "
                      "LEFT JOIN history_artist b ON b.artist=t.artist "
                      "LEFT JOIN temp.history_album_years z ON z.artist=t.artist AND z.album=t.album WHERE 1=1";
            for (const auto &word : term.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                filter += " AND (instr(t.search_terms, ?) > 0 OR instr(b.country_search, ?) > 0 OR instr(z.year, ?) > 0)";
                values.append(word);
                values.append(word);
                values.append(word);
            }
            filter += ")";
        }
        if (useDates->isChecked()) {
            filter += " AND p.started >= ? AND p.started <= ?";
            values.append(from->date().startOfDay().toMSecsSinceEpoch());
            values.append(through->date().endOfDay().toMSecsSinceEpoch());
        }
        if (kind->currentIndex()) {
            filter += kind->currentIndex() == 1 ? " AND p.heard_ms >= ?" : " AND p.heard_ms < ?";
            values.append(d.thresholdMs);
        }
        filter += " ORDER BY p.started DESC, p.id DESC LIMIT 101";

        int selectedRow = 0;
        QSqlQuery query(d.database);
        QString error;
        if (!d.albumYearsLoaded) {
            if (!query.exec("CREATE TEMP TABLE IF NOT EXISTS history_album_years("
                            "artist TEXT,album TEXT,year TEXT,PRIMARY KEY(artist,album)) WITHOUT ROWID"))
                error = query.lastError().text();
            else
                d.albumYearsLoaded = loadAlbumYears(d.database, error);
        }
        if (!d.albumYearsLoaded) {
            error = tr("Could not read album release years. %1").arg(error);
            history.report(error);
        } else if (useDates->isChecked() && from->date() > through->date()) {
            error = tr("Choose an end date on or after the start date.");
        } else if (!run(query, filter, values)) {
            error = tr("Could not read the listening history. %1").arg(query.lastError().text());
            history.report(error);
        } else {
            while (query.next()) {
                const int index = table->rowCount();
                if (index == 100) {
                    older->setEnabled(true);
                    break;
                }
                const qint64 id = query.value(0).toLongLong();
                if (id == selectedId)
                    selectedRow = index;
                Track track;
                track.title = query.value(2).toString();
                track.artist = query.value(3).toString();
                track.album = query.value(4).toString();
                track.source = query.value(9).toString();
                track.durationMs = query.value(10).toLongLong();
                rows.append({id, query.value(1).toLongLong(), track});
                table->insertRow(index);
                for (int column = 0; column < table->columnCount(); ++column) {
                    const auto value = query.value(column + 1);
                    const auto text = column == 0 ? formattedDate(QDateTime::fromMSecsSinceEpoch(value.toLongLong()))
                                    : column == 4 ? formattedTime(value.toLongLong()) : value.toString();
                    auto *item = new QTableWidgetItem(text);
                    item->setToolTip(QStringLiteral("<qt>%1</qt>").arg(text.toHtmlEscaped()));
                    table->setItem(index, column, item);
                }
            }
        }
        query.finish();
        table->setUpdatesEnabled(true);
        table->blockSignals(false);
        if (!rows.isEmpty()) {
            table->setCurrentCell(selectedRow, 0);
            table->horizontalScrollBar()->setValue(horizontal);
            if (rows.at(selectedRow).id == selectedId)
                table->verticalScrollBar()->setValue(vertical);
            else
                table->scrollToTop();
            describe();
            page->setText(tr("Page %1").arg(cursors.size() + 1));
        } else {
            summary->setText(!error.isEmpty() ? error :
                tr("No listens to show. Start playing music or clear the filters."));
        }
    }

private:
    struct Row {
        qint64 id, started;
        Track track;
    };
    void describe()
    {
        const int index = table->currentRow();
        const bool valid = index >= 0 && index < rows.size();
        details->setEnabled(valid);
        if (!valid)
            return;
        const auto &track = rows.at(index).track;
        const Stats stats = history.stats(track);
        const bool active = sameRecording(track, history.data->current.track);
        auto text = tr("All time    •    Plays: %1    •    First play: %2")
                        .arg(stats.plays).arg(formattedDate(stats.first));
        text += (active ? tr("    •    Previous play: %1") : tr("    •    Last play: %1"))
                    .arg(formattedDate(stats.previous));
        if (!track.artist.isEmpty())
            text += tr("\nTime with this artist: %1").arg(formattedTime(stats.artistMs));
        summary->setText(text);
    }
    History &history;
    QTableWidget *table = new QTableWidget;
    QLineEdit *search = new QLineEdit;
    QComboBox *kind = new QComboBox;
    QCheckBox *useDates = new QCheckBox(tr("From"));
    QDateEdit *from = new QDateEdit(QDate::currentDate().addDays(-30));
    QDateEdit *through = new QDateEdit(QDate::currentDate());
    QLabel *summary = new QLabel;
    QLabel *threshold = new QLabel;
    QLabel *page = new QLabel;
    QPushButton *details = new QPushButton(tr("Show song details"));
    QPushButton *older = new QPushButton(tr("Older"));
    QPushButton *newer = new QPushButton(tr("Newer"));
    QTimer refresh;
    QList<QPair<qint64, qint64>> cursors;
    QList<Row> rows;
};

void History::refreshMusic(bool replaced)
{
    data->cachedTrack = {};
    data->albumYearsLoaded = false;
    if (data->pausedForRestore) {
        data->pausedForRestore = false;
        save();
    }
    if (replaced && data->window)
        static_cast<ListeningWindow *>(data->window.data())->resetPages();
    emit changed();
}

void History::showWindow()
{
    auto &d = *data;
    if (!d.ready) {
        emit problem(d.error.isEmpty() ? tr("Listening history is unavailable.") : d.error);
        return;
    }
    if (d.current.id && d.current.saved != d.current.heard)
        save();
    if (!d.window)
        d.window = new ListeningWindow(*this);
    static_cast<ListeningWindow *>(d.window.data())->reload();
    d.window->showNormal();
    d.window->raise();
    d.window->activateWindow();
}
