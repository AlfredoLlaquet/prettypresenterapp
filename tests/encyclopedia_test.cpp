#include "encyclopedia.h"
#include "musicreplica.h"
#include "storage.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
class RecordedReply : public QNetworkReply {
public:
    RecordedReply(const QNetworkRequest &request, const QByteArray &data, QObject *parent)
        : QNetworkReply(parent), response(data) {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, data == "busy" ? 503 : 200);
        if (data == "busy") setRawHeader("Retry-After", "6");
        open(QIODevice::ReadOnly);
        QTimer::singleShot(5, this, [this] {
            if (isFinished()) return;
            setFinished(true);
            emit readyRead();
            emit finished();
        });
    }

    qint64 bytesAvailable() const override {
        return response.size() + QNetworkReply::bytesAvailable();
    }

    void abort() override {
        if (isFinished()) return;
        setFinished(true);
        emit finished();
    }
protected:
    qint64 readData(char *data, qint64 maxSize) override {
        if (response.isEmpty()) return -1;
        auto count = qMin(qint64(response.size()), maxSize);
        std::memcpy(data, response.constData(), size_t(count));
        response.remove(0, count);
        return count;
    }

private:
    QByteArray response;
};

class RecordedService : public QNetworkAccessManager {
public:
    QList<QNetworkRequest> requests;
    QList<QByteArray> bodies;
    QList<QByteArray> replies;
protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &request, QIODevice *payload) override {
        requests.append(request);
        bodies.append(payload ? payload->readAll() : QByteArray());
        return new RecordedReply(request, replies.isEmpty() ? QByteArray("{}") : replies.takeFirst(), this);
    }
};

template <typename Predicate>
bool waitFor(Predicate completed, int milliseconds = 6000) {
    QElapsedTimer clock;
    clock.start();
    do {
        QApplication::processEvents();
        if (completed()) return true;
        QThread::msleep(3);
    } while (clock.elapsed() < milliseconds);
    return false;
}

bool editCountry(Encyclopedia &book, const Track &song, const QString &value) {
    book.edit(song);
    for (auto *window : QApplication::topLevelWidgets()) {
        auto *dialog = qobject_cast<QDialog *>(window);
        if (!dialog || !dialog->isVisible()) continue;
        auto *country = dialog->findChild<QLineEdit *>("country");
        auto *buttons = dialog->findChild<QDialogButtonBox *>();
        if (!country || !buttons) continue;
        country->setText(value);
        buttons->button(QDialogButtonBox::Save)->click();
        return !dialog->isVisible();
    }
    return false;
}

bool checkYearHint(Encyclopedia &book, const Track &track, const QString &field, const QString &year) {
    book.edit(track);
    for (auto *window : QApplication::topLevelWidgets()) {
        auto *dialog = qobject_cast<QDialog *>(window);
        if (!dialog || !dialog->isVisible()) continue;
        auto *missing = dialog->findChild<QLineEdit *>(field);
        auto *genre = dialog->findChild<QLineEdit *>("genre");
        auto *buttons = dialog->findChild<QDialogButtonBox *>();
        if (!missing || !genre || !buttons) continue;
        if (!missing->text().isEmpty() || missing->placeholderText() != year) return false;
        genre->setText("Jazz");
        buttons->button(QDialogButtonBox::Save)->click();
        return !dialog->isVisible();
    }
    return false;
}
} // namespace

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Check failed on line %d: %s\n", __LINE__, #expression); return 1; \
} } while (false)

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QTemporaryDir directory;
    CHECK(directory.isValid());
    Storage::useTestDirectory(directory.path());
    auto database = QSqlDatabase::addDatabase("QSQLITE");
    database.setDatabaseName(directory.filePath("catalog.sqlite"));
    CHECK(database.open());

    Track song;
    song.title = "Little + Signs";
    song.album = "One";
    song.artist = "Example";
    song.durationMs = 212000;
    song.playing = true;
    song.id = "/private/queue-identifier";
    song.artUrl = "file:///private/album.jpg";

    RecordedService server;
    {
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        QString reason;
        CHECK(MusicReplica::initialize(database, reason));
        std::unique_ptr<QWidget> settings(book.settingsWidget());
        book.lookup(song);
        book.refresh(song);
        QApplication::processEvents();
        CHECK(server.requests.isEmpty());
    }
    PresenterSettings settings;
    // A key intended for other software must never authorize a request here.
    for (int provider = 1; provider <= 3; ++provider) {
        const char *names[] = {"", "OPENAI_API_KEY", "ANTHROPIC_API_KEY", "GEMINI_API_KEY"};
        const auto localName = QByteArray("PRETTYPRESENTER_") + names[provider];
        qunsetenv(localName.constData());
        qputenv(names[provider], "unused-credential");
        settings.setValue("catalog/provider", provider);
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        std::unique_ptr<QWidget> options(book.settingsWidget());
        bool named = false;
        for (auto *label : options->findChildren<QLabel *>())
            named |= label->text().contains(QString::fromLatin1(localName));
        CHECK(named);
        auto *save = options->findChild<QPushButton *>("catalogSave");
        CHECK(save);
        save->click();
        int problems = 0;
        QObject::connect(&book, &Encyclopedia::problem, &book, [&](QString) { ++problems; });
        book.lookup(song);
        CHECK(waitFor([&] { return problems == 1 || !server.requests.isEmpty(); }));
        CHECK(server.requests.isEmpty());
    }
    settings.setValue("catalog/musicBrainz", true);
    settings.setValue("catalog/provider", 0);
    settings.setValue("catalog/limit", 3);
    qputenv("PRETTYPRESENTER_OPENAI_API_KEY", "dummy-credential");
    qputenv("PRETTYPRESENTER_ANTHROPIC_API_KEY", "other-credential");
    qputenv("PRETTYPRESENTER_GEMINI_API_KEY", "third-credential");
    server.replies.append(R"({
        "recordings":[
            {"title":"Little + Signs","artist-credit":[{"name":"example","artist":{
              "id":"67761111-2222-3333-4444-555555555555"}}],"first-release-date":"1990"},
            {"title":"Little + Signs","artist-credit":[{"name":"Example","artist":{
              "id":"12341111-2222-3333-4444-555555555555"}}],
             "first-release-date":"1998","length":400000,
             "releases":[{"title":"One","date":"1999"}]},
            {"title":"Little + Signs","artist-credit":[{"name":"Example","artist":{
              "id":"12341111-2222-3333-4444-555555555555"}}],
             "first-release-date":"2018-05-04","length":212100,
             "releases":[{"id":"98761111-2222-3333-4444-555555555555","title":"One","date":"2019"}]}]
    })");
    server.replies.append(R"({
        "id":"12341111-2222-3333-4444-555555555555",
        "type":"Group","life-span":{"begin":"2010-03"},"country":"ES","area":{"name":"Barcelona"},
        "genres":[{"name":"pop","count":1},{"name":"blues","count":5}]
    })");
    server.replies.append(R"({"output":[{"type":"reasoning"},{"type":"message","content":[
        {"type":"output_text","text":"{\"biography\":\"A blues quartet.\",\"related\":\"Another Artist\",\"genre\":\"blues\"}"}]}]})");
    {
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        int updates = 0;
        Info received;
        QObject::connect(&book, &Encyclopedia::updated, &book, [&](Track, Info info) {
            ++updates;
            received = info;
        });
        auto changing = song;
        changing.source = "YouTube Music";
        changing.durationMs = 0;
        CHECK(book.lookup(changing).year.isEmpty());
        waitFor([] { return false; }, 25);
        CHECK(server.requests.isEmpty());
        changing.durationMs = song.durationMs;
        book.updateDuration(changing);
        changing.durationMs = 0;
        book.lookup(changing);
        CHECK(waitFor([&] { return updates == 2; }));
        CHECK(book.biographyStatus(song).isEmpty());
        std::unique_ptr<QWidget> options(book.settingsWidget());
        auto *choice = options->findChild<QComboBox *>("catalogProvider");
        auto *music = options->findChild<QCheckBox *>("catalogMusicBrainz");
        auto *save = options->findChild<QPushButton *>("catalogSave");
        auto *hint = options->findChild<QLabel *>("catalogKeyHint");
        CHECK(choice && music && save && hint && !save->isEnabled());
        CHECK(music->isChecked() && music->isEnabled());
        choice->setCurrentIndex(1);
        CHECK(!music->isChecked() && !music->isEnabled() && save->isEnabled());
        choice->setCurrentIndex(0);
        CHECK(music->isChecked() && music->isEnabled() && !save->isEnabled());
        choice->setCurrentIndex(1);
        save->click();
        CHECK(!save->isEnabled() && hint->text().startsWith("Using the API key from PRETTYPRESENTER_OPENAI"));
        CHECK(!hint->text().contains("credential"));
        book.lookup(song);
        CHECK(book.biographyStatus(song).contains("OpenAI"));
        auto unrelated = song;
        unrelated.artist = "Another artist";
        CHECK(book.biographyStatus(unrelated).isEmpty());
        CHECK(waitFor([&] { return updates == 3; }));
        CHECK(book.biographyStatus(song).isEmpty());
        CHECK(received.year == "2018" && received.albumYear == "2019");
        CHECK(received.displayYear() == "2018" && received.displayAlbumYear() == "2019");
        CHECK(received.coverUrl.startsWith("https://coverartarchive.org/"));
        CHECK(received.formed == "2010" && received.country == "Spain" && received.genre == "blues");
        CHECK(received.biography == "A blues quartet.");
        CHECK(received.related == "Another Artist");
        CHECK(server.requests.size() == 3);
        CHECK(server.requests.at(0).url().toEncoded().contains("%2B"));
        CHECK(server.requests.at(1).url().path().endsWith("12341111-2222-3333-4444-555555555555"));
        CHECK(server.requests.at(2).url().host() == "api.openai.com");
        CHECK(server.requests.at(2).rawHeader("Authorization") == "Bearer dummy-credential");
        CHECK(!server.bodies.at(2).contains("private"));
        CHECK(!server.bodies.at(2).contains("credential"));
        CHECK(editCountry(book, song, "Portugal"));
        CHECK(book.lookup(song).country == "Portugal");
    }

    database.close();
    CHECK(database.open());
    settings.setValue("catalog/musicBrainz", false);
    settings.setValue("catalog/provider", 2);
    {
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        auto other = song;
        other.title = "Another recording";
        other.playing = false;
        CHECK(book.lookup(song).country == "Portugal");
        CHECK(book.lookup(other).albumYear == "2019");
        CHECK(book.lookup(other).year.isEmpty());
        CHECK(book.lookup(other).displayYear() == "2019");
        CHECK(checkYearHint(book, other, "year", "2019"));
        CHECK(book.lookup(other).year.isEmpty() && book.lookup(other).genre == "Jazz");
        CHECK(book.lookup(other).biography == "A blues quartet.");
        // A subsequent lookup can still supply a year different from the hint.
        QSqlQuery repair;
        CHECK(repair.exec(R"(UPDATE catalog_entries SET facts='{"year":"2003"}'
                             WHERE name='["Example","One","Another recording"]')"));
        CHECK(book.lookup(other).displayYear() == "2003" && book.lookup(other).displayAlbumYear() == "2019");
        other.album = "Two";
        CHECK(repair.exec(R"(INSERT INTO catalog_entries VALUES(
            '["Example","Two","Another recording"]','{"year":"2005"}','{}'))"));
        CHECK(book.lookup(other).displayAlbumYear() == "2005");
        CHECK(checkYearHint(book, other, "albumYear", "2005"));
        CHECK(book.lookup(other).albumYear.isEmpty() && book.lookup(other).genre == "Jazz");
        other.artist = "example";
        CHECK(book.lookup(other).biography.isEmpty());
        CHECK(book.lookup(other).displayYear().isEmpty() && book.lookup(other).displayAlbumYear().isEmpty());
        waitFor([] { return false; }, 50);
        CHECK(server.requests.size() == 3);

        server.replies.append(R"({"content":[{"type":"text","text":"{\"country\":\"Wrong\",\"year\":\"2017\"}"}]})");
        book.refresh(song);
        CHECK(waitFor([&] { return book.lookup(song).year == "2017"; }));
        CHECK(book.lookup(song).country == "Portugal");
        CHECK(server.requests.last().rawHeader("x-api-key") == "other-credential");
        CHECK(!server.requests.last().hasRawHeader("Authorization"));
    }

    settings.setValue("catalog/provider", 3);
    {
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        server.replies.append(R"({"candidates":[{"content":{"parts":[{"text":"{\"genre\":\"Soul\"}"}]}}]})");
        book.refresh(song);
        CHECK(waitFor([&] { return book.lookup(song).genre == "Soul"; }));
        CHECK(server.requests.last().rawHeader("x-goog-api-key") == "third-credential");
        CHECK(!server.requests.last().url().toEncoded().contains("credential"));
    }

    settings.setValue("catalog/provider", 4);
    settings.setValue("catalog/model", "local-model");
    {
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        book.refresh(song);
        waitFor([] { return false; }, 50);
        CHECK(server.requests.size() == 5);
    }
    settings.setValue("catalog/limit", 5);
    {
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        server.replies.append(R"({"choices":[{"message":{"content":"{\"related\":\"Local Artist\"}"}}]})");
        book.refresh(song);
        CHECK(waitFor([&] { return book.lookup(song).related == "Local Artist"; }));
        CHECK(server.requests.last().url().host() == "127.0.0.1");
        CHECK(!server.requests.last().hasRawHeader("Authorization"));
        CHECK(!server.requests.last().hasRawHeader("x-api-key"));
        CHECK(!server.requests.last().hasRawHeader("x-goog-api-key"));
        auto bad = song;
        bad.title = "Bad reply";
        int problems = 0;
        QObject::connect(&book, &Encyclopedia::problem, &book, [&](QString) { ++problems; });
        server.replies.append("not JSON");
        book.lookup(bad);
        CHECK(waitFor([&] { return problems == 1; }));
    }
    settings.setValue("catalog/limit", 6);
    {
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        auto bad = song;
        bad.title = "Bad reply";
        book.lookup(bad);
        waitFor([] { return false; }, 50);
        CHECK(waitFor([&] { return server.requests.size() == 8; }));
        auto another = song;
        another.artist = "Limit";
        book.lookup(another);
        CHECK(waitFor([&] { return book.biographyStatus(another).contains("limit reached"); }));
        CHECK(server.requests.size() == 8);
    }

    for (const auto &name : settings.allKeys()) CHECK(!settings.value(name).toString().contains("credential"));
    QSqlQuery query("SELECT requests FROM catalog_usage");
    CHECK(query.next() && query.value(0).toInt() == 6);
    query.finish();
    {
        settings.setValue("catalog/provider", 1);
        settings.setValue("catalog/limit", 7);
        settings.setValue("catalog/musicBrainz", true);
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        std::unique_ptr<QWidget> options(book.settingsWidget());
        auto *key = options->findChild<QLineEdit *>("catalogKey");
        auto *save = options->findChild<QPushButton *>("catalogSave");
        auto *hint = options->findChild<QLabel *>("catalogKeyHint");
        auto *music = options->findChild<QCheckBox *>("catalogMusicBrainz");
        CHECK(key && save && hint && music && !music->isEnabled() && !music->isChecked());
        CHECK(!save->isEnabled());
        key->setText("pasted-credential");
        CHECK(save->isEnabled() && hint->text().contains("After you save"));
        key->clear();
        CHECK(!save->isEnabled());
        key->setText("pasted-credential");
        save->click();
        CHECK(key->text().isEmpty() && !save->isEnabled());
        CHECK(hint->text().contains("key you pasted") && !hint->text().contains("credential"));
        server.replies.append(R"({"output":[{"type":"message","content":[
            {"type":"output_text","text":"{\"year\":\"2016\"}"}]}]})");
        book.refresh(song);
        CHECK(waitFor([&] { return book.lookup(song, false).year == "2016"; }));
        CHECK(server.requests.last().rawHeader("Authorization") == "Bearer pasted-credential");
        for (const auto &name : settings.allKeys()) CHECK(!settings.value(name).toString().contains("credential"));
    }
    settings.setValue("catalog/provider", 0);
    Track pending = song;
    pending.artist = "Retry";
    pending.year = "2001-02-03";
    pending.genre = "Pop";
    QElapsedTimer retry;
    {
        Encyclopedia book(server, nullptr);
        CHECK(book.initialize());
        server.replies.append("busy");
        int warnings = 0;
        QObject::connect(&book, &Encyclopedia::problem, &book, [&](QString) { ++warnings; });
        retry.start();
        const auto facts = book.lookup(pending);
        CHECK(facts.genre == "Pop" && facts.displayYear() == "2001" && facts.year.isEmpty());
        CHECK(waitFor([&] {
            QSqlQuery check("SELECT attempts FROM catalog_pending");
            return check.next() && check.value(0).toInt() == 1;
        }));
        CHECK(!warnings && book.biographyStatus(pending).isEmpty());
    }
    {
        const auto before = server.requests.size();
        Encyclopedia book(server, nullptr);
        server.replies.append(R"({"recordings":[]})");
        CHECK(book.initialize());
        CHECK(waitFor([&] { return server.requests.size() > before; }, 12000));
        CHECK(retry.elapsed() >= 5900);
        CHECK(waitFor([&] {
            QSqlQuery check("SELECT COUNT(*) FROM catalog_pending");
            return check.next() && check.value(0).toInt() == 0;
        }));
        book.lookup(pending);
        waitFor([] { return false; }, 120);
        CHECK(server.requests.size() == before + 1);
    }
    std::puts("Encyclopedia checks passed. All replies came from local fixtures.");
    return 0;
}
