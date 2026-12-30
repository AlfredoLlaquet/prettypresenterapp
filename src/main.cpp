#include "cloudcontroller.h"
#include "musicreplica.h"
#include "panel.h"
#include "guide.h"
#ifdef Q_OS_LINUX
#include <sys/file.h>
#endif
#include "players.h"
#include "encyclopedia.h"
#include "history.h"
#include "appearance.h"

#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QImageReader>
#include <QLabel>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QMenu>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QScrollBar>
#include <QScrollArea>
#include "storage.h"
#include "about.h"
#include <QSpinBox>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

namespace {
const auto product = QStringLiteral("Pretty Presenter™");

bool same(const Track &a, const Track &b)
{
    return a.title==b.title && a.artist==b.artist && a.album==b.album;
}

void bringForward(QWidget &w)
{
    w.showNormal();
    w.raise();
    w.activateWindow();
}

class Artwork : public QObject {
    Panel &panel;
    QNetworkAccessManager network;
    QPointer<QNetworkReply> inFlight;
    QString current;
    static constexpr int limit = 12 * 1024 * 1024;

    void decode(QIODevice &device)
    {
        QImageReader reader(&device);
        reader.setAutoTransform(true);
        const auto size = reader.size();
        if (size.isEmpty() || qint64(size.width())*size.height()>40000000) return;
        if (size.width()>1024 || size.height()>1024)
            reader.setScaledSize(size.scaled(1024,1024,Qt::KeepAspectRatio));
        panel.setCover(reader.read());
    }
public:
    explicit Artwork(Panel &view) : panel(view)
    {
        auto *cache = new QNetworkDiskCache(&network);
        cache->setCacheDirectory(Storage::directory()+"/cache/covers");
        cache->setMaximumCacheSize(128 * 1024 * 1024);
        network.setCache(cache);
    }

    void load(const QString &address, bool allowRemote)
    {
        const QUrl url(address);
        const bool remote = allowRemote && url.scheme()=="https" && url.userInfo().isEmpty();
        const auto next = remote || url.isLocalFile() ? address : QString();
        if (current==next) return;
        current = next;
        if (inFlight) inFlight->abort();
        panel.setCover({});
        if (next.isEmpty()) return;
        if (url.isLocalFile()) {
            if (!url.host().isEmpty() || url.toLocalFile().startsWith("//")) return;
            QFile file(url.toLocalFile());
            if (QFileInfo(file).isFile() && file.size()<=limit && file.open(QIODevice::ReadOnly)) decode(file);
            return;
        }
        QNetworkRequest req(url);
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute,QNetworkRequest::PreferCache);
        req.setAttribute(QNetworkRequest::CookieLoadControlAttribute,QNetworkRequest::Manual);
        req.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
        req.setRawHeader("User-Agent","PrettyPresenter/0.4.0 (https://github.com/AlfredoLlaquet/prettypresenterapp)");
        req.setTransferTimeout(15000);
        auto *reply = network.get(req);
        inFlight = reply;
        reply->setReadBufferSize(limit+1);
        connect(reply,&QNetworkReply::readyRead,reply,[reply] {
            if (reply->bytesAvailable()>limit) reply->abort();
        });
        connect(reply,&QNetworkReply::finished,this,[this,reply,next]{
            reply->deleteLater();
            if (reply!=inFlight || current!=next || reply->error()!=QNetworkReply::NoError || reply->bytesAvailable()>limit) return;
            auto bytes = reply->readAll();
            QBuffer buf(&bytes);
            buf.open(QIODevice::ReadOnly);
            decode(buf);
        });
    }
};

class Presenter : public QObject {
    PresenterSettings settings;
    Panel panel;
    Artwork artwork{panel};
    CloudController *cloud = nullptr;
    bool cloudAvailable = false, quitting = false;
    QPointer<QPushButton> quitButton;
    QPointer<QAction> quitAction;
    History history;
    Encyclopedia book;
    Players players;
    QSystemTrayIcon tray{QApplication::windowIcon()};
    QMenu menu;
    QDialog preferences;
    QPointer<PresenterGuide> guide;
    Licenses licenses;
    AboutPresenter about{licenses};

    void showGuide()
    {
        if (!guide) {
            guide = new PresenterGuide;
            guide->setAttribute(Qt::WA_DeleteOnClose);
        }
        bringForward(*guide);
    }

    QTabWidget *tabs = new QTabWidget;
    QTextBrowser *activity = new QTextBrowser;
    QComboBox *source = new QComboBox;
    QCheckBox *above = new QCheckBox("Always on top");
    QCheckBox *lock = new QCheckBox("Lock the position and size");
    QCheckBox *passthrough = new QCheckBox("Send clicks through the panel to the window underneath");
    QCheckBox *hideIdle = new QCheckBox("Hide the panel when the player has no song");
    QCheckBox *loadRemote = new QCheckBox("Allow the panel to download cover images over HTTPS");
    QCheckBox *showPhoto = new QCheckBox("Prefer an artist photo when one is available");
    QTimer tick, persist;
    Track live, shown;
    Info facts;
    QString databasePath, preferred;
    bool hidden = false, session = false, available = false;
    QString lastProblem;
    QDateTime lastNotice;

    void issue(QString message)
    {
        auto now = QDateTime::currentDateTime();
        if (lastProblem==message && lastNotice.secsTo(now)<30) return;
        lastProblem = message;
        lastNotice = now;
        panel.stalled = true;
        panel.update();
        activity->append((now.toString("yyyy-MM-dd hh:mm:ss  ")+message).toHtmlEscaped());
        tray.setToolTip(message.left(125));
    }
    void save()
    {
        settings.setValue("design",panel.design.serialize());
        settings.setValue("position",panel.saveGeometry());
        settings.sync();
    }
    void keepOnScreen()
    {
        for (auto *screen : QGuiApplication::screens()) {
            auto visible = screen->availableGeometry().intersected(panel.geometry());
            if (visible.width()>=100 && visible.height()>=45) return;
        }
        if (auto *screen=QGuiApplication::primaryScreen())
            panel.move(screen->availableGeometry().topLeft()+QPoint(40,40));
    }
    void options()
    {
        panel.setOptions(above->isChecked(),lock->isChecked(),passthrough->isChecked()&&!panel.editing);
    }
    void repaintPanel()
    {
        if (quitting) return;
        facts.biographyStatus = facts.biography.isEmpty() && !facts.biographyProtected
            ? book.biographyStatus(shown) : QString();
        panel.present(shown,facts,history.stats(shown));
        QString image = showPhoto->isChecked() && !facts.photoUrl.isEmpty() ? facts.photoUrl :
                        !facts.coverUrl.isEmpty() ? facts.coverUrl : shown.artUrl;
        artwork.load(image,loadRemote->isChecked());
        bool visible = !hidden && (shown.valid() || !hideIdle->isChecked() || panel.editing);
        if (visible != panel.isVisible()) panel.setVisible(visible);
    }
    void display(Track track)
    {
        shown = track;
        facts = available ? book.lookup(shown) : Info{};
        if (available && shown.valid()) history.rememberInfo(shown,facts);
        repaintPanel();
    }
    void update(Track next)
    {
        bool newSong = !same(live,next);
        const bool moreDetails = (!next.year.isEmpty() && next.year != live.year) ||
                                 (!next.genre.isEmpty() && next.genre != live.genre);
        bool began = !live.playing && next.playing;
        const bool newDuration = !newSong && next.durationMs>0 && next.durationMs!=live.durationMs;
        live = next;
        history.observe(live);
        if (newDuration && available) book.updateDuration(live);
        if (newSong && !panel.stalled)
            tray.setToolTip(live.valid() ? (live.title+" — "+live.artist).left(125) : product);
        if (panel.pinned) return;
        if (newSong || began) display(live);
        else {
            shown = live;
            if (available && moreDetails) {
                facts = book.lookup(shown, false);
                history.rememberInfo(shown, facts);
            }
            repaintPanel();
        }
    }
    void pin(Track track)
    {
        if (!track.valid()) return;
        panel.pinned = true;
        hidden = false;
        display(track);
        panel.show();
        panel.raise();
    }
    void unpin()
    {
        panel.pinned = false;
        display(live);
    }
    void details()
    {
        if (!shown.valid()) return;
        const Track track = shown;
        auto *dialog = new QDialog;
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle("Song details");
        auto *layout = new QVBoxLayout(dialog);
        auto *text = new QTextBrowser;
        layout->addWidget(text);
        auto render = [=](const Info &i) {
            const Stats stats = history.stats(track);
            auto add = [](QString label,QString value) {
                if (value.isEmpty()) return QString();
                return "<p><b>"+label+"</b> &nbsp; "+value.toHtmlEscaped()+"</p>";
            };
            auto date = [](const QDateTime &t) {
                return t.isValid()?QLocale().toString(t.toLocalTime(),QLocale::ShortFormat):QString();
            };
            QString html = "<h2>"+track.title.toHtmlEscaped()+"</h2>"+add("Artist",track.artist)+
                add("Album",track.album)+add("Recording first released",i.displayYear())+add("Album released",i.displayAlbumYear())+
                add("Genre",i.genre)+add("Country",i.country)+add("Formed",i.formed)+
                "<p>"+i.biography.toHtmlEscaped().replace("\n","<br>")+"</p>"+add("Related artists",i.related)+
                "<hr>"+add("Plays",QString::number(stats.plays))+add("First play",date(stats.first))+
                add("Previous play",date(stats.previous))+
                add("Artist plays",track.artist.isEmpty()?QString():QString::number(stats.artistPlays));
            int where = text->verticalScrollBar()->value();
            text->setHtml(html);
            text->verticalScrollBar()->setValue(where);
        };
        render(facts);
        connect(cloud,&CloudController::musicChanged,dialog,[=](bool replaced){
            if (replaced) dialog->close();
            else render(book.lookup(track, false));
        });
        connect(&book,&Encyclopedia::updated,dialog,[this,track,render](Track changed,Info i){
            if (same(track,changed)) render(i);
            else if (track.artist==changed.artist) render(book.lookup(track,false));
        });
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        auto *edit = buttons->addButton("Edit music information",QDialogButtonBox::ActionRole);
        edit->setEnabled(available);
        connect(edit,&QPushButton::clicked,dialog,[this,track]{book.edit(track);});
        connect(buttons,&QDialogButtonBox::rejected,dialog,&QDialog::close);
        layout->addWidget(buttons);
        dialog->resize(480,490);
        dialog->show();
    }
    void refreshSources()
    {
        auto choices = players.sources();
        if (!preferred.isEmpty() && !choices.contains(preferred)) choices.prepend(preferred);
        QSignalBlocker block(source);
        source->clear();
        source->addItem("Follow the active player",QString());
        for (auto &s : choices) source->addItem(s,s);
        source->setCurrentIndex(qMax(0,source->findData(preferred)));
    }
    void showSettings(int index = 0)
    {
        refreshSources();
        tabs->setCurrentIndex(index);
        bringForward(preferences);
        if (index==4) {panel.stalled=false; panel.update(); tray.setToolTip(product);}
    }
    void buildSettings()
    {
        preferences.setWindowTitle("Pretty Presenter™ Settings");
        auto *container = new QVBoxLayout(&preferences);
        container->addWidget(tabs);
        auto *general = new QWidget;
        auto *generalPage = new QScrollArea;
        generalPage->setFrameShape(QFrame::NoFrame);
        generalPage->setWidgetResizable(true);
        auto *column = new QVBoxLayout(general);
        column->setSizeConstraint(QLayout::SetMinAndMaxSize);
        auto *form = new QFormLayout;
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        auto *brand = new QHBoxLayout;
        auto *avatar = new QLabel;
        avatar->setPixmap(QApplication::windowIcon().pixmap(60,60));
        brand->addWidget(avatar);
        auto *identity = new QLabel("<b>Pretty Presenter™</b> &nbsp; 0.4.0<br>Created and directed by Alfredo Llaquet-Alsina.<br>Implemented by ChatGPT.");
        brand->addWidget(identity);
        brand->addStretch();
        column->addLayout(brand);
        column->addLayout(form);
        preferred = settings.value("player").toString();
        players.setPreferred(preferred);
        auto *sources = new QHBoxLayout;
        sources->addWidget(source,1);
        auto *find = new QPushButton("Find players");
        sources->addWidget(find);
        form->addRow("Player",sources);
        connect(find,&QPushButton::clicked,this,[this]{refreshSources();});
        connect(source,&QComboBox::activated,this,[this]{
            preferred = source->currentData().toString();
            settings.setValue("player",preferred);
            players.setPreferred(preferred);
        });
        auto *seconds = new QSpinBox;
        seconds->setRange(0,86400);
        seconds->setSuffix(" seconds");
        seconds->setValue(settings.value("threshold",0).toInt());
        history.setThreshold(seconds->value());
        connect(seconds,&QSpinBox::valueChanged,this,[this](int n){
            settings.setValue("threshold",n);
            history.setThreshold(n);
            repaintPanel();
        });
        form->addRow("Count a play after",seconds);
        auto *tip = new QLabel("The history keeps shorter listens too. Zero counts every listen. Launch the app again to recover a hidden or unclickable panel.");
        tip->setWordWrap(true);
        form->addRow(tip);
        auto option = [&](QCheckBox *box,QString key,bool fallback=false) {
            box->setChecked(settings.value(key,fallback).toBool());
            form->addRow(box);
            connect(box,&QCheckBox::toggled,this,[this,box,key]{
                settings.setValue(key,box->isChecked());
                options();
                repaintPanel();
            });
        };
        option(above,"above");
        option(lock,"lock");
        option(passthrough,"passThrough");
        option(hideIdle,"hideIdle");
        option(loadRemote,"remoteArt",true);
        option(showPhoto,"photo");
        auto *db = new QLabel(QDir::toNativeSeparators(databasePath));
        db->setTextFormat(Qt::PlainText);
        db->setTextInteractionFlags(Qt::TextSelectableByMouse);
        db->setWordWrap(true);
        form->addRow("Local database",db);
        auto *help = new QPushButton("Read the illustrated guide");
        connect(help,&QPushButton::clicked,this,[this]{showGuide();});
        form->addRow(help);
        column->addStretch();
        generalPage->setWidget(general);
        tabs->addTab(generalPage,"General");
        tabs->addTab(appearanceEditor(panel),"Layout");
        tabs->addTab(book.settingsWidget(),"Encyclopedia");
        tabs->setTabEnabled(2,available);
        tabs->addTab(cloud->settingsWidget(),"Cloud Storage");
        tabs->setTabEnabled(3,cloudAvailable);
        auto *events = new QWidget;
        auto *log = new QVBoxLayout(events);
        activity->document()->setMaximumBlockCount(400);
        log->addWidget(activity);
        auto *copy = new QPushButton("Copy messages");
        connect(copy,&QPushButton::clicked,this,[this]{ QApplication::clipboard()->setText(activity->toPlainText()); });
        log->addWidget(copy);
        tabs->addTab(events,"Messages");
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(buttons,&QDialogButtonBox::rejected,&preferences,&QDialog::close);
        auto *reset = buttons->addButton("Show panel",QDialogButtonBox::ActionRole);
        connect(reset,&QPushButton::clicked,this,[this]{recover();});
        quitButton = buttons->addButton("Quit app",QDialogButtonBox::ActionRole);
        connect(quitButton,&QPushButton::clicked,this,[this]{requestQuit();});
        container->addWidget(buttons);
        const auto room = preferences.screen()->availableGeometry().size() * 0.9;
        const int line = preferences.fontMetrics().lineSpacing();
        const int width = qMax(tabs->tabBar()->sizeHint().width() + 40,
            qMax(buttons->sizeHint().width() + 40, general->minimumSizeHint().width() + 56));
        const int height = general->minimumSizeHint().height() + buttons->sizeHint().height()
            + tabs->tabBar()->sizeHint().height() + 4*line;
        preferences.setMinimumSize(QSize(width,height).boundedTo(room));
        preferences.resize(QSize(qMax(640, width), qMax(610, height)).boundedTo(room));
        connect(&preferences,&QDialog::finished,this,[this]{
            panel.setEditing(false);
            emit panel.changed();
            save();
        });
        connect(tabs,&QTabWidget::currentChanged,this,[this](int i){
            if (i==4) {panel.stalled=false; panel.update(); tray.setToolTip(product);}
        });
    }
    void configureMenu()
    {
        menu.clear();
        auto action = [this](const QString &text,auto fn) { return menu.addAction(text,this,fn); };
        action(panel.isVisible() ? "Hide panel" : "Show panel",[this]{
            if (panel.isVisible()) {hidden = true; panel.hide();}
            else recover();
        });
        if (panel.pinned) action("Return to the current song",[this]{unpin();});
        if (shown.valid()) {
            action("Song details…",[this]{details();});
            if (!panel.pinned) action("Keep this song on display",[this]{pin(shown);});
            if (available) {
                action("Edit music information…",[this]{book.edit(shown);});
                action("Refresh music information",[this]{book.refresh(shown);});
            }
        }
        action("Listening history…",[this]{history.showWindow();})->setEnabled(session);
        menu.addSeparator();
        auto *layouts = menu.addMenu("Layout");
        int i=0;
        for (auto name : Design::presets()) {
            layouts->addAction(name,this,[this,i]{panel.setDesign(Design::preset(i));recover();});
            ++i;
        }
        auto saved = settings.value("savedLayouts").toMap();
        if (!saved.isEmpty()) layouts->addSeparator();
        for (auto it=saved.cbegin();it!=saved.cend();++it)
            layouts->addAction(it.key(),this,[this,value=it.value()]{panel.setDesign(Design::readSaved(value.toByteArray()));recover();});
        layouts->addSeparator();
        layouts->addAction("Edit layout…",this,[this]{recover();showSettings(1);panel.setEditing(true);emit panel.changed();});
        for (auto *box : {above,lock,passthrough}) {
            auto *item = action(box==passthrough ? "Click through" : box->text(),[box]{box->toggle();});
            item->setCheckable(true);
            item->setChecked(box->isChecked());
        }
        menu.addSeparator();
        action("Settings…",[this]{showSettings();});
        action("Pretty Presenter™ Help…",[this]{showGuide();});
        action("About Pretty Presenter™…",[this]{bringForward(about);});
        action("Licenses…",[this]{bringForward(licenses);});
        if (panel.stalled) action("Read recent messages…",[this]{showSettings(4);});
        quitAction = action("Quit Pretty Presenter™",[this]{requestQuit();});
        quitAction->setEnabled(!cloud->quitBlocked());
    }
    bool eventFilter(QObject *target, QEvent *event) override
    {
        if (target == qApp && event->type() == QEvent::Quit) {
            event->ignore();
            requestQuit();
            return true;
        }
        return QObject::eventFilter(target, event);
    }

    void requestQuit()
    {
        if (quitting || cloud->quitBlocked()) return;
        quitting = true;
        tick.stop();
        persist.stop();
        save();
        tray.hide();
        disconnect(&players, nullptr, this, nullptr);
        book.stop();
        history.observe(live);
        history.finishListening();
        for (auto *window : QApplication::topLevelWidgets()) window->hide();
        cloud->shutdown();
    }

public:
    void recover()
    {
        if (quitting) return;
        hidden=false;
        passthrough->setChecked(false);
        keepOnScreen();
        panel.show();
        panel.raise();
        if (hideIdle->isChecked() && !shown.valid() && !preferences.isVisible()) showSettings();
    }
    bool open(const QString &path,bool smoke,const QString &warning = {})
    {
        if (!warning.isEmpty()) issue(warning);
        databasePath=path;
        auto report = [this](const QString &msg){issue(msg);};
        connect(&players,&Players::problem,this,report);
        connect(&book,&Encyclopedia::problem,this,report);
        connect(&history,&History::problem,this,report);
        session=history.open(databasePath);
        if (!session) issue("Listening history is unavailable. "+history.lastError());
        available=session && book.initialize();
        QString reason;
        cloudAvailable = available && MusicReplica::initialize(QSqlDatabase::database(), reason);
        if (available && !cloudAvailable) issue("Cloud storage is unavailable. " + reason);
        cloud = new CloudController(databasePath, this);
        connect(cloud, &CloudController::message, this, report);
        connect(cloud, &CloudController::prepareReplacement, this, [this](bool *ready){
            if (!book.prepareRestore()) {
                *ready = false;
                issue("Close Edit music information before replacing this computer’s music database.");
                return;
            }
            history.observe(live);
            *ready = history.finishListening(true);
        });
        connect(cloud, &CloudController::musicChanged, this, [this](bool replaced){
            if (quitting) return;
            book.resumeAfterRestore(replaced);
            history.refreshMusic(replaced);
            if (replaced) {
                panel.pinned = false;
                shown = live;
            }
            facts = book.lookup(shown, false);
            repaintPanel();
        });
        if (smoke) {
            buildSettings();
            refreshSources();
            panel.show();
            preferences.show();
            configureMenu();
            tray.setContextMenu(&menu);
            qApp->processEvents();
            PresenterGuide manual;
            const auto directory = qEnvironmentVariable("PRESENTER_SCREENSHOTS");
            auto checkWindow = [&](QWidget &window, const QString &name) {
                qApp->processEvents();
                const auto picture = window.grab();
                return !picture.isNull() && (directory.isEmpty() || picture.save(directory + "/" + name + ".png"));
            };
            preferences.resize(preferences.minimumSize());
            for (int i=0; i<tabs->count(); ++i) {
                tabs->setCurrentIndex(i);
                if (!checkWindow(preferences, "settings-" + QString::number(i))) return false;
            }
            about.show();
            if (!checkWindow(about, "about")) return false;
            licenses.showLicense();
            if (!checkWindow(licenses, "licenses") || !licenses.ready()) return false;
            return manual.ready() && cloudAvailable && tabs->count() == 5 && !menu.isEmpty() &&
                   !panel.grab().isNull() && !preferences.grab().isNull() &&
                   !QImage(":/presenter.png").isNull();
        }
#ifdef Q_OS_MACOS
        panel.setAttribute(Qt::WA_MacAlwaysShowToolWindow);
#endif
        if (settings.contains("position")) panel.restoreGeometry(settings.value("position").toByteArray());
        panel.setDesign(Design::readCurrent(settings.value("design").toByteArray(),settings.value("savedLayouts").toMap()));
        keepOnScreen();
        buildSettings();
        options();
        persist.setInterval(350);
        persist.setSingleShot(true);
        connect(&persist,&QTimer::timeout,this,[this]{save();});
        connect(&panel,&Panel::changed,this,[this]{options();persist.start();});
        connect(&panel,&Panel::command,&players,&Players::control);
        connect(&panel,&Panel::hideRequested,this,[this]{hidden=true;panel.hide();});
        connect(&panel,&Panel::details,this,[this]{details();});
        connect(&panel,&Panel::menuRequested,this,[this](QPoint where){menu.popup(where);});
        configureMenu();
        connect(&menu,&QMenu::aboutToShow,this,[this]{configureMenu();});
        tray.setContextMenu(&menu);
        tray.setToolTip(product);
        connect(&tray,&QSystemTrayIcon::activated,this,[this](QSystemTrayIcon::ActivationReason why){
            if (why==QSystemTrayIcon::Trigger) {
                if (panel.isVisible() && !passthrough->isChecked()) {hidden=true;panel.hide();}
                else recover();
            }
        });
        tray.show();
        connect(&players,&Players::changed,this,[this](Track t){update(t);});
        connect(&history,&History::selected,this,[this](Track t){pin(t);details();});
        connect(&book,&Encyclopedia::biographyStatusChanged,this,[this]{repaintPanel();});
        connect(&book,&Encyclopedia::updated,this,[this](Track t,Info i){
            history.rememberInfo(t,i);
            if (same(t,shown)) {facts=i;repaintPanel();}
            else if (available && shown.valid() && shown.artist==t.artist) {
                facts=book.lookup(shown,false);
                repaintPanel();
            }
        });
        connect(&tick,&QTimer::timeout,this,[this]{
            history.observe(live);
            if (!panel.pinned && shown.valid()) panel.present(shown,facts,history.stats(shown));
        });
        tick.start(1000);
        connect(cloud, &CloudController::quitBlockedChanged, this, [this](bool blocked) {
            if (quitButton) quitButton->setEnabled(!blocked);
            if (quitAction) quitAction->setEnabled(!blocked);
        });
        connect(cloud, &CloudController::readyToQuit, this, [] { QCoreApplication::exit(0); });
        qApp->installEventFilter(this);
        if (cloudAvailable) cloud->start();
        repaintPanel();
        players.start();
        return session;
    }
};
}

int main(int argc, char **argv)
{
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    app.setApplicationName("Pretty Presenter");
    app.setApplicationDisplayName(product);
    app.setApplicationVersion("0.4.0");
    app.setWindowIcon(QIcon(":/presenter.png"));
    const bool flatpak = qgetenv("FLATPAK_ID") == "org.thecrumbs.PrettyPresenter";
    app.setDesktopFileName(flatpak ? "org.thecrumbs.PrettyPresenter" : "prettypresenter");
    if (app.arguments().contains("--smoke-test")) {
        QTemporaryDir folder;
        if (!folder.isValid()) return 1;
        Storage::useTestDirectory(folder.path());
        Presenter test;
        return test.open(folder.filePath("smoke.sqlite"),true) ? 0 : 1;
    }
    const QString folder = Storage::directory();
    if (folder.isEmpty() || !QDir().mkpath(folder)) {
        QMessageBox::critical(nullptr,product,"Cannot open the data folder. Check your account’s write access to "+folder);
        return 2;
    }
    QString endpoint = "prettypresenter-window-"+QString::fromLatin1(
        QCryptographicHash::hash(folder.toUtf8(),QCryptographicHash::Sha256).toHex().left(24));
    QLockFile lock(folder+"/presenter.lock");
    lock.setStaleLockTime(0);
    bool firstInstance;
#ifdef Q_OS_LINUX
    // Each Flatpak launch has private process numbers and a private temporary folder.
    // The kernel releases this lock even when the owner exits unexpectedly.
    QFile sharedLock;
    if (flatpak) {
        const auto runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        const QString shared = runtime + "/app/org.thecrumbs.PrettyPresenter";
        sharedLock.setFileName(shared + "/panel.lock");
        if (runtime.isEmpty() || !QDir().mkpath(shared) || !sharedLock.open(QIODevice::ReadWrite)) {
            QMessageBox::critical(nullptr,product,"Cannot open the panel lock in " + shared);
            return 2;
        }
        endpoint = shared + "/panel";
        firstInstance = flock(sharedLock.handle(), LOCK_EX | LOCK_NB) == 0;
    } else
#endif
    {
        firstInstance = lock.tryLock(0);
    }
    if (!firstInstance) {
        QLocalSocket other;
        other.connectToServer(endpoint);
        if (other.waitForConnected(1800)) return 0;
        QMessageBox::warning(nullptr,product,"Cannot reach another copy of Pretty Presenter™. Check the tray icon or write access to "+folder);
        return 3;
    }
    QString error, warning;
    if (!Storage::migrate(error,warning)) {
        QMessageBox::critical(nullptr,product,error);
        return 4;
    }
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(endpoint);
    bool listen=server.listen(endpoint);
    Presenter presenter;
    QObject::connect(&server,&QLocalServer::newConnection,&app,[&]{
        while (server.hasPendingConnections()) server.nextPendingConnection()->deleteLater();
        presenter.recover();
    });
    presenter.open(folder+"/music.sqlite",false,warning);
    if (!listen) presenter.recover();
    return app.exec();
}
