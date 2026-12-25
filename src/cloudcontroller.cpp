#include "cloudcontroller.h"
#include "musicreplica.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSemaphore>
#include "storage.h"
#include <QSpinBox>
#include <QSqlDatabase>
#include <QStandardItemModel>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <QVBoxLayout>

#include <atomic>
#include <utility>

namespace {
using Cloud::Account;
using Cloud::Choice;
using Cloud::Request;
using Cloud::Result;

QLabel *description(const QString &text = {})
{
    auto *label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setWordWrap(true);
    return label;
}

QString accountName(const Account &account)
{
    return account.email.isEmpty() ? account.provider : account.provider + " (" + account.email + ")";
}

bool supported(const QString &provider)
{
#ifdef Q_OS_OPENBSD
    return provider == "Google Drive";
#else
    return provider == "Google Drive" || provider == "Proton Drive";
#endif
}

struct TransferState {
    std::atomic_bool canceled{false};
    bool prepared = false;
    bool allowed = false;  // Shared with the worker only after the semaphore is released.
};
}

class CloudController::Private final : public QObject {
public:
    Private(CloudController *controller, QString path, Transfer run, CountPending count)
        : owner(controller), databasePath(std::move(path)), transfer(std::move(run)),
          countPending(std::move(count))
    {
        counter.setMaxThreadCount(1);
        settings.beginGroup("cloud");
        account.provider = settings.value("provider").toString();
        account.folder = settings.value("folder", "Pretty Presenter").toString();
        account.identity = settings.value("identity").toString();
        account.email = settings.value("email").toString();
        account.space = settings.value("space").toString();
        account.folderIdentity = settings.value("folderIdentity").toString();
        lastSuccess = settings.value("lastSuccess").toDateTime();
        linked = settings.value("connected", false).toBool() && supported(account.provider)
            && !account.folder.isEmpty() && !account.identity.isEmpty() && !account.folderIdentity.isEmpty();
        minutes = qBound(1, settings.value("minutes", 5).toInt(), 1440);
        atStartup = settings.value("atStartup", true).toBool();
        atQuit = settings.value("atQuit", true).toBool();
        paused = settings.value("paused", false).toBool();
        schedule.setSingleShot(true);
        schedule.setObjectName("cloudSchedule");
        connect(&schedule, &QTimer::timeout, this, [this] { synchronize(); });
        connect(&refresh, &QTimer::timeout, this, [this] {
            if (!panel || !panel->isVisible()) return;
            updateStatus();
            if (!current && linked && !counting && (!countTime.isValid() || countTime.elapsed() >= 5000))
                checkPending();
        });
    }

    ~Private() override
    {
        stopWorkers();
    }

    void start()
    {
        if (started || closing) return;
        started = true;
        refresh.start(1000);
        loadConflicts();
        if (linked && atStartup && !paused) synchronize();
        else {
            if (linked) checkPending();
            planNext();
            updateControls();
        }
    }

    void shutdown()
    {
        if (closing) return;
        closing = true;
        refresh.stop();
        schedule.stop();
        // Drain only our own callbacks. Processing arbitrary events during shutdown
        // could start another listen or let someone change the selected account.
        QElapsedTimer clock;
        clock.start();
        const auto drain = [this, &clock] {
            while (current && clock.elapsed() < 5000) {
                worker->wait(25);
                QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
            }
        };
        if (started && linked && !paused && atQuit) {
            drain();
            // The final listen may have been saved after a running transfer started.
            if (!current && linked && clock.elapsed() < 5000) synchronize();
            drain();
        }
        stopWorkers();
        QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
    }

    QWidget *widget()
    {
        if (panel) return panel;
        panel = new QScrollArea;
        panel->setWidgetResizable(true);
        panel->setFrameShape(QFrame::NoFrame);
        auto *content = new QWidget;
        auto *layout = new QVBoxLayout(content);
        panel->setWidget(content);
        layout->addWidget(description("Share your listening history and music encyclopedia across computers. "
                                      "Your panel layout and other settings stay on this computer."));
        auto *form = new QFormLayout;
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        provider = new QComboBox;
        provider->setObjectName("cloudProvider");
        provider->addItems({"This computer only", "Google Drive", "Proton Drive"});
#ifdef Q_OS_OPENBSD
        auto *model = qobject_cast<QStandardItemModel *>(provider->model());
        if (model) model->item(2)->setEnabled(false);
        layout->addWidget(description("Proton Drive is unavailable on OpenBSD."));
#endif
        if (supported(account.provider)) provider->setCurrentText(account.provider);
        folder = new QLineEdit(account.folder);
        folder->setObjectName("cloudFolder");
        form->addRow("&Storage provider", provider);
        form->addRow("Cloud &folder", folder);
        layout->addLayout(form);

        hint = description();
        layout->addWidget(hint);
        auto *commands = new QHBoxLayout;
        link = new QPushButton("Connect…");
        unlink = new QPushButton("Disconnect");
        now = new QPushButton("Synchronize Now");
        cancel = new QPushButton("Cancel");
        commands->addWidget(link);
        commands->addWidget(unlink);
        commands->addWidget(now);
        commands->addWidget(cancel);
        commands->addStretch();
        layout->addLayout(commands);
        status = description();
        status->setObjectName("cloudStatus");
        layout->addWidget(status);
        buildConfirmation(layout);

        review = new QPushButton;
        review->setObjectName("cloudReview");
        layout->addWidget(review, 0, Qt::AlignLeft);
        connect(review, &QPushButton::clicked, this, [this] { reviewConflicts(); });

        auto *timing = new QFormLayout;
        timing->setRowWrapPolicy(QFormLayout::WrapLongRows);
        auto *interval = new QSpinBox;
        interval->setObjectName("cloudMinutes");
        interval->setRange(1, 1440);
        interval->setValue(minutes);
        interval->setSuffix(minutes == 1 ? " minute" : " minutes");
        timing->addRow("Synchronize &every", interval);
        connect(interval, &QSpinBox::valueChanged, this, [this, interval](int value) {
            minutes = value;
            interval->setSuffix(value == 1 ? " minute" : " minutes");
            settings.setValue("minutes", minutes);
            saveSettings();
            planNext();
        });
        auto option = [this](const QString &title, const QString &key, bool &value) {
            auto *box = new QCheckBox(title);
            box->setChecked(value);
            connect(box, &QCheckBox::toggled, this, [this, key, &value](bool checked) {
                value = checked;
                settings.setValue(key, value);
                saveSettings();
                if (key == "paused") {
                    if (linked && !paused && !current) synchronize();
                    else planNext();
                }
            });
            return box;
        };
        timing->addRow(option("Synchronize at startup", "atStartup", atStartup));
        timing->addRow(option("Synchronize when quitting", "atQuit", atQuit));
        timing->addRow(option("Pause automatic synchronization", "paused", paused));
        layout->addLayout(timing);

        log = new QPlainTextEdit;
        log->setAccessibleName("Cloud activity log");
        log->setReadOnly(true);
        log->setMaximumBlockCount(500);
        log->setMinimumHeight(98);
        log->setPlainText(messages.join('\n'));
        layout->addWidget(log, 1);
        auto *bottom = new QHBoxLayout;
        auto *copy = new QPushButton("Copy activity log");
        follow = new QCheckBox("Auto-scroll");
        follow->setChecked(true);
        bottom->addWidget(copy);
        bottom->addWidget(follow);
        bottom->addStretch();
        layout->addLayout(bottom);
        connect(copy, &QPushButton::clicked, this, [this, copy] {
            QApplication::clipboard()->setText(log->toPlainText());
            copy->setText("Copied");
            QTimer::singleShot(1500, copy, [copy] { copy->setText("Copy activity log"); });
        });
        connect(follow, &QCheckBox::toggled, this, [this](bool on) {
            if (on) log->verticalScrollBar()->setValue(log->verticalScrollBar()->maximum());
        });
        connect(provider, &QComboBox::currentIndexChanged, this, [this] { updateControls(); });
        connect(folder, &QLineEdit::textChanged, this, [this] { updateControls(); });
        connect(link, &QPushButton::clicked, this, [this] {
            Request request;
            request.connect = true;
            request.account.provider = provider->currentText();
            request.account.folder = folder->text().trimmed();
            execute(request);
        });
        connect(unlink, &QPushButton::clicked, this, [this] {
            disconnectAccount();
            record("Disconnected. Your music data stays on this computer and on the drive.");
            updateControls();
        });
        connect(now, &QPushButton::clicked, this, [this] { synchronize(); });
        connect(cancel, &QPushButton::clicked, this, [this] {
            if (current) {
                cancelTransfer();
                record("Canceling the transfer…");
            } else {
                waiting = false;
                record("Connection canceled. Choose Connect to start again.");
            }
            updateControls();
        });
        updateControls();
        return panel;
    }

private:
    void buildConfirmation(QVBoxLayout *layout)
    {
        prompt = new QGroupBox;
        auto *choices = new QVBoxLayout(prompt);
        question = description();
        choices->addWidget(question);
        merge = new QRadioButton("Merge both databases (recommended)");
        useComputer = new QRadioButton("Use the database on this computer");
        useDrive = new QRadioButton("Use the database on the cloud drive");
        choices->addWidget(merge);
        choices->addWidget(useComputer);
        choices->addWidget(useDrive);
        warning = description();
        choices->addWidget(warning);
        confirm = new QPushButton;
        choices->addWidget(confirm, 0, Qt::AlignLeft);
        layout->addWidget(prompt);
        for (auto *button : {merge, useComputer, useDrive})
            connect(button, &QRadioButton::toggled, this, [this](bool checked) {
                if (checked) updateDecision();
            });
        connect(confirm, &QPushButton::clicked, this, [this] {
            if (!waiting) return;
            Request request;
            request.account = proposal.account;
            request.connect = true;
            request.confirmation = proposal.confirmation;
            request.createFolder = proposal.status == Result::MissingFolder;
            if (!request.createFolder)
                request.choice = useComputer->isChecked() ? Choice::UseComputer :
                                 useDrive->isChecked() ? Choice::UseDrive : Choice::Merge;
            execute(request);
        });
    }

    void updateDecision()
    {
        const bool create = proposal.status == Result::MissingFolder;
        for (auto *button : {merge, useComputer, useDrive}) button->setVisible(!create);
        question->setText(QString("Folder “%1” on %2. %3").arg(proposal.account.folder,
            accountName(proposal.account), create ? "This folder does not exist." :
            "Both databases contain music data. Which records should the app keep?"));
        if (create) {
            warning->setText("Pretty Presenter will create the folder and upload a copy of your music data.");
            confirm->setText("Create folder");
        } else if (useComputer->isChecked()) {
            warning->setText("The app will save a backup and replace the cloud database. "
                             "Any music data found only on the drive will be absent from the new database.");
            confirm->setText("Replace the cloud database");
        } else if (useDrive->isChecked()) {
            warning->setText("The app will save a backup and replace this computer’s database. "
                             "Any music data found only on this computer will be absent from the new database.");
            confirm->setText("Replace this computer’s database");
        } else {
            warning->setText("The app will combine the listening histories and music encyclopedias. "
                             "You can review conflicting edits later.");
            confirm->setText("Merge both databases");
        }
    }

    void saveSettings()
    {
        settings.sync();
        if (settings.status() != QSettings::NoError) {
            const QString error = "Pretty Presenter could not save the cloud settings for the next launch. "
                                  "Check your permission to save settings on this computer.";
            record(error);
            emit owner->message(error);
        }
    }

    void disconnectAccount()
    {
        linked = false;
        waiting = false;
        schedule.stop();
        settings.setValue("connected", false);
        for (auto key : {"identity", "email", "space", "folderIdentity", "lastSuccess"}) settings.remove(key);
        account.identity.clear();
        account.email.clear();
        account.space.clear();
        account.folderIdentity.clear();
        pending = -1;
        lastSuccess = {};
        saveSettings();
    }

    void rememberAccount(const Account &saved, bool complete)
    {
        account = saved;
        linked = true;
        lastSuccess = complete ? QDateTime::currentDateTimeUtc() : QDateTime();
        settings.setValue("connected", true);
        settings.setValue("provider", account.provider);
        settings.setValue("folder", account.folder);
        settings.setValue("identity", account.identity);
        settings.setValue("email", account.email);
        settings.setValue("space", account.space);
        settings.setValue("folderIdentity", account.folderIdentity);
        settings.setValue("lastSuccess", lastSuccess);
        saveSettings();
    }

    void record(const QString &text)
    {
        if (text.isEmpty()) return;
        activity = text;
        messages.append(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss  ") + text);
        if (messages.size() > 500) messages.removeFirst();
        if (!panel) return;
        auto *bar = log->verticalScrollBar();
        const int position = bar->value();
        log->appendPlainText(messages.last());
        bar->setValue(follow->isChecked() ? bar->maximum() : position);
        updateStatus();
    }

    void updateStatus()
    {
        if (!panel) return;
        QStringList lines;
        if (linked) {
            QString summary = accountName(account);
            if (!account.space.isEmpty()) summary += " · " + account.space + " available";
            lines.append(summary);
            const auto time = lastSuccess.isValid() ?
                QLocale().toString(lastSuccess.toLocalTime(), QLocale::ShortFormat) : QString("Never");
            lines.append("Last successful synchronization: " + time + " · Pending changes: " +
                         (pending < 0 ? QString(counting || current ? "Checking…" : "Unavailable") : QString::number(pending)));
        }
        if (!activity.isEmpty()) lines.append(activity);
        if (current) lines.append(QString("Elapsed time: %1 seconds").arg(elapsed.elapsed() / 1000));
        else if (linked && paused) lines.append("Automatic synchronization is paused. Synchronize Now still works.");
        else if (linked && schedule.isActive()) {
            int seconds = (schedule.remainingTime() + 999) / 1000;
            lines.append(QString(retrying ? "Retry in %1 seconds." : "Next synchronization in %1 seconds.").arg(seconds));
        }
        status->setText(lines.join('\n'));
        status->setVisible(!lines.isEmpty());
    }

    void updateControls()
    {
        if (!panel) return;
        const bool service = supported(provider->currentText());
        const bool editable = !linked && !current && !waiting && !closing;
        provider->setEnabled(editable);
        folder->setEnabled(editable && service);
        link->setVisible(!linked);
        link->setEnabled(editable && service && !folder->text().trimmed().isEmpty());
        unlink->setVisible(linked);
        unlink->setEnabled(!current && !closing);
        now->setEnabled(linked && !current && !closing);
        cancel->setVisible(current || waiting);
        cancel->setEnabled(!closing && (!current || !current->canceled));
        prompt->setVisible(waiting);
        review->setVisible(!conflicts.isEmpty());
        review->setEnabled(!current && !waiting && !closing);
        review->setText(QString("Review conflicting edits (%1)…").arg(conflicts.size()));
        hint->setVisible(!waiting && !current && !linked && service);
        hint->setText(provider->currentText() == "Google Drive" ?
            "Use the same Google desktop client on each computer. See Cloud Storage in Help for setup." :
            "Install Proton Drive CLI and unlock your password store. See Cloud Storage in Help for setup.");
        updateStatus();
    }

    void planNext(bool retry = false)
    {
        schedule.stop();
        retrying = retry;
        if (started && linked && !paused && !current && !closing)
            schedule.start((retry ? 1 : minutes) * 60000);
        updateStatus();
    }

    void checkPending()
    {
        if (counting || current || !linked || closing) return;
        counting = true;
        countTime.start();
        counter.start([this, target = account] {
            const auto count = countPending(databasePath, target);
            QMetaObject::invokeMethod(this, [this, target, count] {
                counting = false;
                if (!current && linked && account.identity == target.identity &&
                    account.provider == target.provider && account.folderIdentity == target.folderIdentity) {
                    pending = count;
                    updateStatus();
                }
            }, Qt::QueuedConnection);
        });
    }

    void cancelTransfer()
    {
        current->canceled = true;
        worker->requestInterruption();
    }

    void stopWorkers()
    {
        if (current) {
            cancelTransfer();
            worker->wait();
        }
        counter.waitForDone();
    }

    void synchronize()
    {
        if (!linked || current || waiting) return;
        Request request;
        request.account = account;
        execute(request);
    }

    void execute(Request request)
    {
        if (current) return;
        schedule.stop();
        waiting = false;
        current = std::make_shared<TransferState>();
        elapsed.start();
        request.databasePath = databasePath;
        request.canceled = [job = current] { return job->canceled.load(); };
        request.activity = [this, job = current](const QString &text) {
            QMetaObject::invokeMethod(this, [this, job, text] {
                if (job == current && !job->canceled) record(text);
            }, Qt::QueuedConnection);
        };
        // Finish a listen on the application thread before the worker replaces
        // its row. Cancellation must also release a worker waiting for this step.
        request.beforeReplace = [this, job = current] {
            auto ready = std::make_shared<QSemaphore>();
            QMetaObject::invokeMethod(this, [this, job, ready] {
                if (job == current && !closing && !job->canceled) {
                    job->allowed = true;
                    emit owner->prepareReplacement(&job->allowed);
                    job->prepared = true;
                }
                ready->release();
            }, Qt::QueuedConnection);
            while (!ready->tryAcquire(1, 50))
                if (job->canceled) return false;
            return job->allowed && !job->canceled;
        };
        record(QString(request.connect ? "Connecting to %1…" : "Synchronizing with %1…")
                   .arg(request.account.provider));
        updateControls();
        // Give each transfer a fresh thread. Interrupting a long SQLite import
        // must never leave the next transfer with a pending interruption.
        worker.reset(QThread::create([this, request] {
            auto result = transfer(request);
            QMetaObject::invokeMethod(this, [this, result, interactive = request.connect] {
                complete(result, interactive);
            }, Qt::QueuedConnection);
        }));
        worker->start();
    }

    void complete(const Result &result, bool interactive)
    {
        worker->wait();
        worker.reset();
        const auto job = std::exchange(current, {});
        if (result.changed || result.replaced || job->prepared) {
            emit owner->musicChanged(result.replaced);
            loadConflicts();
        }
        pending = result.pending;
        if (pending >= 0) countTime.start();
        else countTime.invalidate();
        QString text = result.detail;
        bool retry = false;
        if (result.status == Result::Success) {
            rememberAccount(result.account, true);
            if (panel) folder->setText(account.folder);
            if (text.isEmpty()) text = "Synchronization complete.";
        } else if (result.status == Result::Canceled || job->canceled) {
            text = "Transfer canceled. Saved changes stay on this computer.";
        } else if (interactive && (result.status == Result::MissingFolder || result.status == Result::ChooseDatabase)) {
            if (closing || !panel) return;
            waiting = true;
            proposal = result;
            merge->setChecked(true);
            updateDecision();
            if (text.isEmpty()) text = "Choose how to continue.";
        } else {
            if (text.isEmpty()) text = "The app could not synchronize your music data.";
            if (result.status != Result::Failure) {
                disconnectAccount();
                text += " Choose Connect in Cloud Storage to reconnect.";
            } else {
                // A first upload can fail after the database choice has been committed.
                // Resume that connection without repeating sign-in or a replacement.
                if (interactive && result.linked && !closing) {
                    rememberAccount(result.account, false);
                    if (panel) folder->setText(account.folder);
                }
                retry = linked;
                if (!linked) text += " Choose Connect to try again.";
            }
            if (!closing) emit owner->message(text);
        }
        record(text);
        planNext(retry);
        updateControls();
        if (pending < 0 && linked) checkPending();
        if (waiting) {
            panel->ensureWidgetVisible(prompt);
            if (proposal.status == Result::MissingFolder) confirm->setFocus();
            else merge->setFocus();
        }
    }

    void loadConflicts()
    {
        if (!QSqlDatabase::contains()) return;
        auto database = QSqlDatabase::database();
        if (!database.isOpen() || database.databaseName() != databasePath) return;
        QString error;
        auto list = MusicReplica::conflicts(database, error);
        if (!error.isEmpty()) {
            record(error);
            return;
        }
        conflicts = std::move(list);
        updateControls();
    }

    void reviewConflicts()
    {
        loadConflicts();
        if (conflicts.isEmpty()) return;
        QDialog dialog(panel);
        dialog.setWindowTitle("Review conflicting edits");
        dialog.resize(540, 420);
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(description("Different edits reached the same encyclopedia field. "
                                      "Select a value to share with all your computers, or close this window to decide later."));
        auto *fields = new QComboBox;
        fields->setAccessibleName("Encyclopedia field");
        fields->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        fields->setMinimumContentsLength(20);
        layout->addWidget(fields);
        auto *heading = description();
        layout->addWidget(heading);
        auto *values = new QListWidget;
        values->setAccessibleName("Available versions");
        values->setWordWrap(true);
        values->setTextElideMode(Qt::ElideNone);
        values->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        layout->addWidget(values);
        auto *feedback = description();
        layout->addWidget(feedback);
        auto *actions = new QDialogButtonBox(QDialogButtonBox::Close);
        auto *accept = actions->addButton("Keep selected version", QDialogButtonBox::ActionRole);
        accept->setEnabled(false);
        layout->addWidget(actions);
        connect(actions, &QDialogButtonBox::rejected, &dialog, &QDialog::close);
        connect(values, &QListWidget::currentRowChanged, &dialog, [accept](int index) {
            accept->setEnabled(index >= 0);
        });
        // Keep the exact versions shown. A synchronization may finish while
        // this window is open. The database refuses a decision on an old set.
        QList<MusicReplica::Conflict> shown;
        connect(fields, &QComboBox::currentIndexChanged, &dialog, [&](int index) {
            values->clear();
            if (index < 0 || index >= shown.size()) return;
            const auto &item = shown.at(index);
            heading->setText(item.entry + " — " + item.field);
            values->addItems(item.choices);
        });
        auto refill = [&] {
            fields->clear();
            shown = conflicts;
            for (const auto &item : shown) fields->addItem(item.entry + " — " + item.field);
        };
        refill();
        connect(accept, &QPushButton::clicked, &dialog, [&] {
            if (fields->currentIndex() < 0 || values->currentRow() < 0) return;
            const auto &item = shown.at(fields->currentIndex());
            QString error;
            if (MusicReplica::resolve(QSqlDatabase::database(), item.id, values->currentRow(), error)) {
                emit owner->musicChanged(false);
                record("Saved the selected version. The next synchronization will share it.");
                checkPending();
            } else record(error);
            loadConflicts();
            if (conflicts.isEmpty()) dialog.accept();
            else {
                refill();
                feedback->setText(error.isEmpty() ? "Saved. Select the next field to review." : error);
            }
        });
        dialog.exec();
    }

    CloudController *owner;
    const QString databasePath;
    const Transfer transfer;
    const CountPending countPending;
    QThreadPool counter;
    std::unique_ptr<QThread> worker;
    QTimer schedule, refresh;
    QElapsedTimer elapsed, countTime;
    std::shared_ptr<TransferState> current;
    Account account;
    Result proposal;
    PresenterSettings settings;
    QDateTime lastSuccess;
    qint64 pending = -1;
    int minutes;
    bool linked, paused, atStartup, atQuit;
    bool counting = false, started = false, closing = false, waiting = false, retrying = false;
    QString activity;
    QStringList messages;
    QList<MusicReplica::Conflict> conflicts;

    QPointer<QScrollArea> panel;
    QComboBox *provider;
    QLineEdit *folder;
    QLabel *status, *hint, *question, *warning;
    QPushButton *link, *unlink, *now, *cancel, *confirm, *review;
    QGroupBox *prompt;
    QRadioButton *merge, *useComputer, *useDrive;
    QPlainTextEdit *log;
    QCheckBox *follow;
};

CloudController::CloudController(const QString &databasePath, QObject *parent,
                                 Transfer transfer, CountPending countPending)
    : QObject(parent), d(std::make_unique<Private>(this, databasePath,
                                                   std::move(transfer), std::move(countPending))) {}

CloudController::~CloudController() = default;
QWidget *CloudController::settingsWidget() { return d->widget(); }
void CloudController::start() { d->start(); }
void CloudController::shutdown() { d->shutdown(); }
