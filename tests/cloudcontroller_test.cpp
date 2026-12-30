#include "cloudcontroller.h"
#include "musicreplica.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QLabel>
#include <QKeyEvent>
#include <QProgressBar>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include "storage.h"
#include <QSpinBox>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTimer>
#include <QThread>

#include <atomic>
#include <cstdio>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "Cloud Storage test failed at line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (false)

namespace {
bool waitFor(const std::function<bool()> &ready, int timeout = 5000)
{
    QElapsedTimer clock;
    clock.start();
    while (!ready() && clock.elapsed() < timeout) {
        QApplication::processEvents();
        QThread::msleep(5);
    }
    return ready();
}

QWidget *progressWindow()
{
    for (auto *window : QApplication::topLevelWidgets())
        if (window->objectName() == "cloudProgress" && window->isVisible()) return window;
    return nullptr;
}

bool shutDown(CloudController &controller)
{
    bool finished = false;
    auto connection = QObject::connect(&controller, &CloudController::readyToQuit, [&] { finished = true; });
    controller.shutdown();
    bool success = waitFor([&] { return finished; }, 18000);
    QObject::disconnect(connection);
    return success && !progressWindow();
}

template<typename Button = QPushButton>
Button *button(QWidget *page, const QString &title)
{
    for (auto *item : page->findChildren<Button *>())
        if (item->text() == title) return item;
    return nullptr;
}

using Cloud::Choice;
using Cloud::Request;
using Cloud::Result;

// Neither the worker nor the settings window uses a real provider account.
struct SimulatedDrive {
    std::atomic<int> calls{0}, automatic{0}, prepared{0};
    std::atomic_bool invalid{false};
    std::atomic<Result::Status> response{Result::MissingFolder};
    std::atomic<Choice> expected{Choice::Ask};

    Result run(const Request &request)
    {
        ++calls;
        Result result;
        result.account = request.account;
        result.status = response.load();
        if (QThread::currentThread() == qApp->thread() || request.account.provider != "Google Drive" ||
            request.account.folder != "Test music" || request.choice != expected.load()) invalid = true;
        if (!request.connect) {
            ++automatic;
            if (request.account.identity != "owner" || request.account.folderIdentity != "folder")
                invalid = true;
        } else if (request.createFolder || request.choice != Choice::Ask) {
            if (request.account.identity != "owner" || request.confirmation != "checked") invalid = true;
        } else if (!request.account.identity.isEmpty() || !request.account.folderIdentity.isEmpty()) {
            invalid = true;
        }
        request.activity("Inspecting the music database.");
        result.account.identity = "owner";
        result.account.email = "listener@example.test";
        result.account.space = "42 MB";
        result.account.folderIdentity = "folder";
        result.confirmation = "checked";
        result.linked = request.choice == Choice::Merge;
        if (result.status == Result::Canceled) {
            QElapsedTimer clock;
            clock.start();
            while (!request.canceled() && clock.elapsed() < 5000) QThread::msleep(5);
            if (!request.canceled()) invalid = true;
        }
        if (request.choice == Choice::UseDrive) {
            if (request.beforeReplace()) ++prepared;
            else result.status = Result::Failure;
            result.replaced = result.status == Result::Success;
        }
        result.pending = result.status == Result::Success ? 0 : 7;
        if (result.status == Result::Failure) result.detail = "The drive is unavailable.";
        return result;
    }
};
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir folder;
    CHECK(folder.isValid());
    Storage::useTestDirectory(folder.path());
    const auto path = folder.filePath("music.sqlite");
    SimulatedDrive drive;
    auto run = [&](const Request &request) { return drive.run(request); };
    auto count = [](const QString &, const Cloud::Account &) -> qint64 { return 7; };
    {
        CloudController controller(path, nullptr, run, count);
        std::unique_ptr<QWidget> page(controller.settingsWidget());
        CHECK(page.get() == controller.settingsWidget());
        page->resize(600, 520);
        page->show();
        controller.start();
        auto *provider = page->findChild<QComboBox *>("cloudProvider");
        auto *name = page->findChild<QLineEdit *>("cloudFolder");
        auto *minutes = page->findChild<QSpinBox *>("cloudMinutes");
        auto *status = page->findChild<QLabel *>("cloudStatus");
        auto *log = page->findChild<QPlainTextEdit *>();
        auto *connect = button(page.get(), "Connect…");
        auto *disconnect = button(page.get(), "Disconnect");
        auto *sync = button(page.get(), "Synchronize Now");
        auto *cancel = button(page.get(), "Cancel");
        auto *pause = button<QCheckBox>(page.get(), "Pause automatic synchronization");
        auto *startup = button<QCheckBox>(page.get(), "Synchronize at startup");
        auto *quit = button<QCheckBox>(page.get(), "Synchronize when quitting");
        CHECK(provider && name && minutes && status && log && connect && disconnect && sync && cancel);
        CHECK(pause && startup && quit && startup->isChecked() && quit->isChecked() && !pause->isChecked());
        CHECK(provider->currentText() == "This computer only" && name->text() == "Pretty Presenter");
        CHECK(!connect->isEnabled() && !sync->isEnabled() && minutes->value() == 5 && drive.calls == 0);
#ifdef Q_OS_OPENBSD
        CHECK(!provider->model()->flags(provider->model()->index(2, 0)).testFlag(Qt::ItemIsEnabled));
#endif
        provider->setCurrentText("Google Drive");
        name->setText("   ");
        CHECK(!connect->isEnabled());
        name->setText("Test music");
        minutes->setValue(12);
        connect->click();
        CHECK(!connect->isEnabled() && !name->isEnabled());
        CHECK(waitFor([&] { return button(page.get(), "Create folder") != nullptr; }));
        CHECK(!PresenterSettings().value("cloud/connected", false).toBool());
        drive.response = Result::Success;
        button(page.get(), "Create folder")->click();
        CHECK(waitFor([&] { return sync->isEnabled(); }));
        CHECK(PresenterSettings().value("cloud/folderIdentity").toString() == "folder");
        CHECK(status->text().contains("listener@example.test") && status->text().contains("42 MB"));
        CHECK(log->toPlainText().contains("Inspecting the music database.") && drive.calls == 2);

        drive.response = Result::Failure;
        sync->click();
        CHECK(waitFor([&] { return status->text().contains("Retry in"); }));
        CHECK(status->text().contains("Pending changes: 7") && drive.automatic == 1);
        pause->setChecked(true);
        CHECK(status->text().contains("paused"));
        drive.response = Result::Canceled;
        sync->click();
        CHECK(waitFor([&] { return status->text().contains("Inspecting the music database."); }));
        CHECK(!disconnect->isEnabled() && cancel->isEnabled());
        cancel->click();
        CHECK(waitFor([&] { return sync->isEnabled() && status->text().contains("canceled"); }));
        CHECK(drive.automatic == 2);
        drive.response = Result::Success;
        pause->setChecked(false);
        CHECK(waitFor([&] { return sync->isEnabled(); }));
        CHECK(drive.automatic == 3);
        startup->setChecked(false);
        CHECK(shutDown(controller));
        CHECK(drive.automatic == 4 && !drive.invalid);
    }
    {
        CloudController controller(path, nullptr, run, count);
        std::unique_ptr<QWidget> page(controller.settingsWidget());
        controller.start();
        CHECK(waitFor([&] { return page->findChild<QLabel *>("cloudStatus")->text().contains("Pending changes: 7"); }));
        CHECK(drive.automatic == 4 && page->findChild<QSpinBox *>()->value() == 12);
        button<QCheckBox>(page.get(), "Synchronize at startup")->setChecked(true);
        button<QCheckBox>(page.get(), "Synchronize when quitting")->setChecked(false);
        CHECK(shutDown(controller));
        CHECK(drive.automatic == 4);
    }
    {
        drive.response = Result::Reconnect;
        CloudController controller(path, nullptr, run, count);
        std::unique_ptr<QWidget> page(controller.settingsWidget());
        auto *connect = button(page.get(), "Connect…");
        auto *disconnect = button(page.get(), "Disconnect");
        auto *sync = button(page.get(), "Synchronize Now");
        page->show();
        controller.start();
        CHECK(waitFor([&] { return connect->isEnabled(); }));
        CHECK(drive.automatic == 5 && !PresenterSettings().contains("cloud/identity"));
        bool allow = false;
        int stops = 0, resumes = 0, replaced = 0;
        QObject::connect(&controller, &CloudController::prepareReplacement, [&](bool *ready) {
            if (QThread::currentThread() != app.thread() || !*ready) drive.invalid = true;
            *ready = allow;
            ++stops;
        });
        QObject::connect(&controller, &CloudController::musicChanged, [&](bool replacement) {
            ++resumes;
            if (replacement) ++replaced;
        });
        for (auto mode : {Choice::Ask, Choice::Merge, Choice::UseComputer, Choice::UseDrive, Choice::UseDrive}) {
            drive.expected = Choice::Ask;
            drive.response = Result::ChooseDatabase;
            connect->click();
            CHECK(waitFor([&] {
                auto *merge = button(page.get(), "Merge both databases");
                return merge && merge->isVisibleTo(page.get());
            }));
            CHECK(button<QRadioButton>(page.get(), "Merge both databases (recommended)")->isChecked());
            if (mode == Choice::Ask) {
                button(page.get(), "Cancel")->click();
                CHECK(connect->isEnabled() && !sync->isEnabled());
                continue;
            }
            QString title = "Merge both databases";
            if (mode == Choice::UseDrive) {
                button<QRadioButton>(page.get(), "Use the database on the cloud drive")->click();
                title = "Replace this computer’s database";
            } else if (mode == Choice::UseComputer) {
                button<QRadioButton>(page.get(), "Use the database on this computer")->click();
                title = "Replace the cloud database";
            }
            drive.response = Result::Success;
            drive.expected = mode;
            CHECK(button(page.get(), title));
            button(page.get(), title)->click();
            if (mode == Choice::UseDrive && !allow) {
                CHECK(waitFor([&] { return connect->isEnabled(); }));
                CHECK(stops == 1 && resumes == 1 && replaced == 0);
                allow = true;
            } else {
                CHECK(waitFor([&] { return sync->isEnabled(); }));
                disconnect->click();
                CHECK(!PresenterSettings().contains("cloud/folderIdentity"));
            }
        }
        CHECK(stops == 2 && resumes == 2 && replaced == 1 && drive.prepared == 1 && !drive.invalid);
        drive.expected = Choice::Ask;
        drive.response = Result::ChooseDatabase;
        connect->click();
        CHECK(waitFor([&] {
            auto *merge = button(page.get(), "Merge both databases");
            return merge && merge->isVisibleTo(page.get());
        }));
        drive.expected = Choice::Merge;
        drive.response = Result::Failure;
        button(page.get(), "Merge both databases")->click();
        CHECK(waitFor([&] { return sync->isEnabled(); }));
        CHECK(page->findChild<QLabel *>("cloudStatus")->text().contains("Retry in"));
        CHECK(!PresenterSettings().value("cloud/lastSuccess").toDateTime().isValid());
        CHECK(shutDown(controller));
    }
    {
        drive.expected = Choice::Ask;
        drive.response = Result::Success;
        CloudController controller(path, nullptr, run, count);
        std::unique_ptr<QWidget> page(controller.settingsWidget());
        controller.start();
        CHECK(waitFor([&] { return button(page.get(), "Synchronize Now")->isEnabled(); }));
        CHECK(PresenterSettings().value("cloud/lastSuccess").toDateTime().isValid());
        CHECK(drive.automatic == 6 && !drive.invalid);
        CHECK(shutDown(controller));
    }
    {
        // A slow transfer has to outlive the former five-second quit deadline.
        PresenterSettings().setValue("cloud/atQuit", true);
        std::atomic<int> calls{0};
        std::atomic_bool canceled{false};
        auto slowDrive = [&](const Request &request) {
            const int pass = ++calls;
            request.activity("Checking download 1 of 2…");
            request.progress(1, 2);
            QThread::msleep(pass == 2 ? 5300 : 350);
            if (request.canceled()) canceled = true;
            Result result;
            result.account = request.account;
            result.status = Result::Success;
            result.pending = pass == 2 ? 1 : 0;
            return result;
        };
        CloudController controller(path, nullptr, slowDrive, count);
        std::unique_ptr<QWidget> page(controller.settingsWidget());
        controller.start();
        auto *window = progressWindow();
        CHECK(window && controller.quitBlocked() && !window->isModal());
        page->show();
        CHECK(!button(page.get(), "Cancel")->isEnabled());
        CHECK(!window->close() && window->isVisible());
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(window, &escape);
        CHECK(window->isVisible() && page->isVisible());
        controller.shutdown();
        CHECK(controller.quitBlocked());
        CHECK(waitFor([&] {
            auto *view = progressWindow();
            return view && view->findChild<QProgressBar *>()->value() == 1;
        }));
        CHECK(waitFor([&] { return !controller.quitBlocked(); }));
        CHECK(!progressWindow() && calls == 1);
        bool protectedExit = false;
        QTimer::singleShot(500, &controller, [&] {
            auto *view = progressWindow();
            protectedExit = view && !view->close() && view->isVisible();
        });
        CHECK(shutDown(controller));
        CHECK(protectedExit && calls == 3 && !canceled);
    }
    {
        PresenterSettings().setValue("cloud/atStartup", false);
        auto none = [](const QString &, const Cloud::Account &) -> qint64 { return 0; };
        CloudController controller(path, nullptr, run, none);
        controller.start();
        CHECK(shutDown(controller));
        CHECK(drive.automatic == 6);
    }
    {
        // Finish a running manual transfer, count the new listen, recover
        // from one lost connection and wait for confirmation on the retry.
        std::atomic<int> passes{0};
        std::atomic_bool canceled{false};
        auto reconnect = [&](const Request &request) {
            const int pass = ++passes;
            QThread::msleep(100);
            if (request.canceled()) canceled = true;
            Result result;
            result.account = request.account;
            result.status = pass == 2 ? Result::Failure : Result::Success;
            result.pending = pass == 2 ? 1 : 0;
            return result;
        };
        CloudController controller(path, nullptr, reconnect, count);
        std::unique_ptr<QWidget> page(controller.settingsWidget());
        controller.start();
        button(page.get(), "Synchronize Now")->click();
        CHECK(shutDown(controller));
        CHECK(passes == 3 && !canceled);
    }
    // Review a saved conflict even after disconnecting. Exercise the dialog
    // against two independently edited, temporary SQLite databases.
    PresenterSettings().remove("cloud");
    {
        auto local = QSqlDatabase::addDatabase("QSQLITE");
        auto remote = QSqlDatabase::addDatabase("QSQLITE", "other-computer");
        local.setDatabaseName(path);
        remote.setDatabaseName(folder.filePath("second.sqlite"));
        QString error;
        CHECK(local.open() && remote.open());
        CHECK(MusicReplica::initialize(local, error) && MusicReplica::initialize(remote, error));
        CHECK(QSqlQuery(local).exec(R"(INSERT INTO catalog_entries VALUES('["Artist"]','{}','{"country":"Spain"}'))"));
        CHECK(QSqlQuery(remote).exec(R"(INSERT INTO catalog_entries VALUES('["Artist"]','{}','{"country":"Italy"}'))"));
        qint64 through = 0;
        const auto package = folder.filePath("other-music.sqlite");
        CHECK(MusicReplica::writePackage(remote, package, -1, through, error));
        CHECK(MusicReplica::applyPackage(local, package, error));
        CloudController controller(path, nullptr, run, count);
        std::unique_ptr<QWidget> page(controller.settingsWidget());
        page->show();
        controller.start();
        auto *review = page->findChild<QPushButton *>("cloudReview");
        CHECK(review && !review->isHidden());
        bool selected = false;
        QTimer::singleShot(0, page.get(), [&] {
            auto *dialog = page->findChild<QDialog *>();
            if (!dialog) return;
            auto *options = dialog->findChild<QListWidget *>();
            auto *keep = button(dialog, "Keep selected version");
            if (options && options->count() == 2 && keep) {
                for (int i = 0; i < options->count(); ++i)
                    if (options->item(i)->text().contains("Spain")) options->setCurrentRow(i);
                if (options->currentRow() >= 0) {
                    selected = true;
                    keep->click();
                }
            }
            if (dialog->isVisible()) dialog->reject();
        });
        review->click();
        CHECK(selected && review->isHidden());
        QSqlQuery check(local);
        CHECK(check.exec("SELECT edits FROM catalog_entries") && check.next());
        CHECK(check.value(0).toByteArray().contains("Spain"));
        CHECK(shutDown(controller));
    }
    std::puts("Cloud connections, database choices, conflict review, scheduling, retries and cancellation passed.");
    return 0;
}
