#include "history.h"
#include "musicreplica.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QEventLoop>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdio>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "History test failed at line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (false)

// Replay the player notifications in order without depending on processor speed.
class HistoryTestClock {
public:
    explicit HistoryTestClock(History &history) : owner(history) {}
    void send(const Track &track, qint64 elapsed = 1000)
    {
        now += elapsed;
        owner.observeAt(track, now, epoch + now);
    }
    const qint64 epoch = QDateTime(QDate(2025, 6, 8), QTime(12, 0)).toMSecsSinceEpoch();
    qint64 now = 0;
    History &owner;
};

static Track song(const QString &title, const QString &artist = "An Artist")
{
    Track track;
    track.title = title;
    track.artist = artist;
    track.album = "One";
    track.source = "Player A";
    track.durationMs = 180000;
    track.positionMs = 0;
    track.playing = true;
    return track;
}

static qint64 scalar(const QString &sql)
{
    QSqlQuery query;
    if (!query.exec(sql) || !query.next())
        return -1;
    return query.value(0).toLongLong();
}

static void waitForSearch()
{
    QEventLoop loop;
    QTimer::singleShot(310, &loop, &QEventLoop::quit);
    loop.exec();
}

int main(int argc, char **argv)
{
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
        && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
#endif
    QApplication app(argc, argv);
    QTemporaryDir directory;
    CHECK(directory.isValid());
    const auto path = directory.filePath("Listening history.sqlite");
    int failures = 0;
    {
        History history;
        QObject::connect(&history, &History::problem, [&failures](const QString &message) {
            std::fprintf(stderr, "%s\n", qPrintable(message));
            ++failures;
        });
        CHECK(history.open(path));
        QString error;
        CHECK(MusicReplica::initialize(QSqlDatabase::database(), error));
        HistoryTestClock clock(history);
        auto first = song("It’s a song");
        first.playing = false;
        clock.send(first, 0);
        CHECK(scalar("SELECT COUNT(*) FROM history_play") == 0);

        history.setThreshold(3);
        first.playing = true;
        clock.send(first, 0);
        CHECK(scalar("SELECT COUNT(*) FROM history_play") == 1);
        CHECK(history.stats(first).plays == 0);
        first.positionMs = 90000;
        clock.send(first);
        first.positionMs = 25000; // Seeking backward must not create another play.
        clock.send(first);
        CHECK(history.stats(first).artistPlays == 0);
        first.playing = false;
        clock.send(first);
        clock.send(first, 100000);
        first.playing = true;
        clock.send(first);
        Stats results = history.stats(first);
        CHECK(results.plays == 1 && results.artistPlays == 1);
        CHECK(results.first.toMSecsSinceEpoch() == clock.epoch);
        CHECK(!results.previous.isValid());

        // A brief loss of the media session leaves no duplicate row or invented listening time.
        clock.send({});
        first.id = "new transient identifier";
        first.source = "Player B";
        clock.send(first);
        CHECK(history.stats(first).artistPlays == 1);
        first.positionMs = 179600;
        clock.send(first);
        first.positionMs = 600;
        clock.send(first);
        CHECK(scalar("SELECT COUNT(*) FROM history_play") == 2);
        CHECK(history.stats(first).plays == 1);
        CHECK(history.stats(first).previous.toMSecsSinceEpoch() == clock.epoch);
        clock.send(first, 3000);
        CHECK(history.stats(first).plays == 2);
        CHECK(history.stats(first).artistPlays == 2);

        auto second = song("Más música");
        second.album.clear();
        clock.send(second);
        CHECK(history.stats(second).plays == 0);
        second.album = "Two";
        clock.send(second);
        CHECK(scalar("SELECT COUNT(*) FROM history_play") == 3);
        clock.send({});
        clock.send({}, 3000);
        CHECK(history.stats(second).plays == 0);
        CHECK(history.stats(second).artistPlays == 2);
        history.setThreshold(2);
        CHECK(history.stats(second).plays == 1);
        history.setThreshold(0);
        CHECK(history.stats(first).plays == 2);
        CHECK(history.stats(first).artistPlays == 3);
        CHECK(scalar("SELECT COUNT(*) FROM history_play") == 3);

        Info facts;
        facts.genre = "Rock 'n' roll";
        facts.country = "España";
        facts.year = "1967";
        history.rememberInfo(second, facts);
        CHECK(scalar("SELECT COUNT(*) FROM history_recording WHERE year='1967'") == 1);
        CHECK(scalar("SELECT COUNT(*) FROM history_artist WHERE country='España'") == 1);

        // A recording on a different album and an artist with a different spelling stay separate.
        auto live = first;
        live.album = "Live";
        clock.send(live);
        clock.send(song("It’s a song", "AN ARTIST"));
        CHECK(history.stats(first).plays == 2 && history.stats(live).plays == 1);
        CHECK(history.stats(song("It’s a song", "AN ARTIST")).plays == 1);
        CHECK(history.stats(live).artistPlays == 4 && history.stats(first).artistPlays == 4);
        CHECK(history.stats(song("It’s a song", "AN ARTIST")).artistPlays == 1);
        auto anonymous = song("Don't drop me [100%_]", {});
        anonymous.album.clear();
        clock.send(anonymous);
        clock.send(anonymous);
        CHECK(history.stats(anonymous).plays == 1);
        // These album dates were already saved before the history window first opened.
        QSqlQuery album;
        CHECK(album.exec(R"(INSERT INTO catalog_entries VALUES
            ('["An Artist","One"]',CAST('{"albumYear":"2005"}' AS BLOB),CAST('{"albumYear":"1995"}' AS BLOB)),
            ('["An Artist","Two"]',CAST('{"albumYear":"1980"}' AS BLOB),CAST('{}' AS BLOB)))"));
        CHECK(!failures);
    }
    // Close the default SQL connection explicitly to check persistence across launches.
    const auto connection = QSqlDatabase::database().connectionName();
    QSqlDatabase::database().close();
    QSqlDatabase::removeDatabase(connection);
    {
        History history;
        CHECK(history.open(path));
        CHECK(scalar("SELECT COUNT(*) FROM history_play") == 6);
        CHECK(scalar("SELECT heard_ms FROM history_play ORDER BY id DESC LIMIT 1") == 1000);
        CHECK(history.stats(song("It’s a song")).plays == 2);
        QString error;
        CHECK(MusicReplica::initialize(QSqlDatabase::database(), error));
        HistoryTestClock clock(history);
        // The second session begins after the first session's long pause.
        clock.now = 180000;
        for (int i = 0; i < 101; ++i)
            clock.send(song(QStringLiteral("Track %1").arg(i), "Guest artist"));
        // A later import contains an earlier listen. An insertion order sort
        // puts this song first and loses the correct boundary between pages.
        CHECK(history.finishListening(true));
        clock.now = 0;
        clock.send(song("Imported earlier"));
        CHECK(scalar("SELECT COUNT(*) FROM history_play") == 107);
        history.refreshMusic(true);
        CHECK(scalar("SELECT COUNT(*) FROM music_listens") == 108);
        history.showWindow();
        QDialog *window = nullptr;
        for (auto *widget : QApplication::topLevelWidgets())
            if (widget->isVisible() && widget->findChild<QTableWidget *>())
                window = qobject_cast<QDialog *>(widget);
        CHECK(window);
        auto *table = window->findChild<QTableWidget *>();
        auto *search = window->findChild<QLineEdit *>("historySearch");
        auto *kind = window->findChild<QComboBox *>();
        auto buttons = window->findChildren<QPushButton *>();
        auto button = [buttons](const QString &text) -> QPushButton * {
            for (auto *candidate : buttons)
                if (candidate->text() == text)
                    return candidate;
            return nullptr;
        };
        CHECK(table && search && kind && button("Older") && button("Newer"));
        CHECK(table->rowCount() == 100 && table->item(0, 1)->text() == "Track 100");
        button("Older")->click();
        CHECK(table->rowCount() == 8 && table->item(0, 1)->text() == "Track 0" && !button("Older")->isEnabled());
        button("Newer")->click();
        CHECK(table->rowCount() == 100);
        search->setText(QStringLiteral("ESPAN\u0303A 1967 MÁS MÚSIC"));
        waitForSearch();
        CHECK(table->rowCount() == 1 && table->item(0, 1)->text() == "Más música");
        Track selected;
        QObject::connect(&history, &History::selected, [&selected](const Track &track) { selected = track; });
        CHECK(button("Show song details"));
        button("Show song details")->click();
        CHECK(selected.title == "Más música" && selected.album == "Two");
        for (auto *label : window->findChildren<QLabel *>())
            CHECK(!label->text().contains("Rank", Qt::CaseInsensitive));
        search->setText("1967 1980");
        waitForSearch();
        CHECK(table->rowCount() == 1 && table->item(0, 5)->text() == "1967");
        search->setText("1995");
        waitForSearch();
        // "Imported earlier" shares this album with the two listens to "It’s a song".
        CHECK(table->rowCount() == 3);
        for (int row = 0; row < table->rowCount(); ++row)
            CHECK(table->item(row, 5)->text() == "1995");
        CHECK(scalar("SELECT COUNT(*) FROM history_recording WHERE year<>''") == 1);
        CHECK(scalar("SELECT COUNT(*) FROM sqlite_master WHERE name='history_album_years'") == 0);
        Info replacement;
        replacement.albumYear = "1998";
        replacement.country = "España";
        history.rememberInfo(song("It’s a song"), replacement);
        waitForSearch();
        CHECK(table->rowCount() == 0);
        search->setText("1998");
        waitForSearch();
        CHECK(table->rowCount() == 3 && table->item(0, 5)->text() == "1998");
        // Cloud replacements and protected blank album dates must also update the search.
        QSqlQuery album;
        CHECK(album.exec(R"(UPDATE catalog_entries SET edits='{"albumYear":""}'
                            WHERE name='["An Artist","One"]')"));
        history.refreshMusic(false);
        waitForSearch();
        CHECK(table->rowCount() == 0);
        search->setText("2005");
        waitForSearch();
        CHECK(table->rowCount() == 0);
        CHECK(album.exec(R"(UPDATE catalog_entries SET edits='{}' WHERE name='["An Artist","One"]')"));
        history.refreshMusic(false);
        waitForSearch();
        CHECK(table->rowCount() == 3 && table->item(0, 5)->text() == "2005");
        CHECK(history.stats(song("It’s a song")).plays == 2);
        search->setText("100%_");
        waitForSearch();
        CHECK(table->rowCount() == 1 && table->item(0, 1)->text().contains("Don't"));
        search->setText("Guest");
        history.setThreshold(3);
        kind->setCurrentIndex(1);
        waitForSearch();
        CHECK(table->rowCount() == 0);
        kind->setCurrentIndex(2);
        auto *dates = window->findChild<QCheckBox *>();
        CHECK(dates);
        dates->setChecked(true);
        for (auto *date : window->findChildren<QDateEdit *>())
            date->setDate(QDate(2025, 6, 8));
        waitForSearch();
        CHECK(table->rowCount() == 100);
        for (auto *date : window->findChildren<QDateEdit *>())
            date->setDate(QDate(2025, 6, 7));
        waitForSearch();
        CHECK(table->rowCount() == 0);
        CHECK(button("Clear filters"));
        button("Clear filters")->click();
        CHECK(table->rowCount() == 100);
        auto late = song("New playback bar");
        late.source = "YouTube Music";
        late.durationMs = 0;
        late.positionMs = -1;
        clock.send(late);
        late.durationMs = 125000;
        late.positionMs = 1000;
        clock.send(late);
        const auto earlier = late;
        CHECK(scalar("SELECT length_ms FROM history_recording WHERE title='New playback bar'") == 125000);
        late.durationMs = 122000;
        late.positionMs = 2000;
        clock.send(late);
        history.rememberInfo(earlier, {});
        CHECK(scalar("SELECT length_ms FROM history_recording WHERE title='New playback bar'") == 122000);
        CHECK(scalar("SELECT COUNT(*) FROM history_play") == 109);
        CHECK(history.lastError().isEmpty());
    }
    std::puts("Listening history and its window passed all checks.");
    return 0;
}
