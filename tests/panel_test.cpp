#include "panel.h"

#include <QApplication>
#include <QDebug>
#include <QDialog>
#include <QDir>
#include <QFontMetricsF>
#include <QHelpEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolTip>
#include <cmath>
#include <cstdio>

namespace {
#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "Panel check failed on line %d: %s\n", __LINE__, #condition); return false; \
} } while (false)

Element &element(Design &layout, const QString &name)
{
    for (auto &item : layout.elements)
        if (item.name == name) return item;
    qFatal("Missing panel field: %s", qPrintable(name));
}

QByteArray oldDetailedLayout()
{
    Design old = Design::preset(3);
    element(old, "Artist plays").name = "Artist time";
    element(old, "Country").box = QRectF(3./542, 172./352, 216./542, 22./352);
    element(old, "Formed").box = QRectF(226./542, 172./352, 142./542, 22./352);
    auto retired = element(old, "Formed");
    retired.name = "Rank";
    retired.box = QRectF(372./542, 172./352, 167./542, 22./352);
    old.elements.insert(16, retired);
    auto object = QJsonDocument::fromJson(old.serializeSaved()).object();
    object.remove("automaticDetails");
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

bool checkUpgrades()
{
    const auto old = oldDetailedLayout();
    auto updated = Design::readCurrent(old);
    CHECK(updated.automaticDetails);
    CHECK(updated.serialize() == Design::preset(3).serialize());
    for (const auto &item : updated.elements) CHECK(item.name != "Rank");
    auto copy = Design::readSaved(old);
    CHECK(!copy.automaticDetails);
    CHECK(element(copy, "Artist plays").visible);
    CHECK(element(copy, "Country").box.width() == 216./542);
    CHECK(element(updated, "Country").box.width() > element(copy, "Country").box.width());
    CHECK(element(updated, "Formed").box.width() > element(copy, "Formed").box.width());
    CHECK(!Design::readCurrent(old, {{"Named copy", old}}).automaticDetails);
    auto custom = QJsonDocument::fromJson(old).object();
    custom["opacity"] = 71;
    auto restored = Design::readCurrent(QJsonDocument(custom).toJson());
    CHECK(restored.opacity == 71 && !restored.automaticDetails);
    CHECK(element(restored, "Formed").box == element(copy, "Formed").box);
    CHECK(!restored.serialize().contains("Rank"));
    for (int i = 0; i < Design::presets().size(); ++i) {
        auto design = Design::preset(i);
        const auto active = design.serialize();
        CHECK(Design::readCurrent(active).serializeSaved() == design.serializeSaved());
        CHECK(Design::readSaved(design.serializeSaved()).serialize() != active);
        element(design, "Song").ink = QColor("#fedcba");
        auto changed = Design::readCurrent(design.serialize());
        CHECK(element(changed, "Song").ink == QColor("#fedcba"));
    }
    return true;
}

bool checkSpacing(Panel &panel, Track song, Info info)
{
    panel.setDesign(Design::preset(3));
    const auto box = [&](const QString &field) { return panel.fieldBox(element(panel.design, field)); };
    song.durationMs = 610000;
    panel.present(song, info, {});
    const auto time = box("Time"), year = box("Year"), genre = box("Genre");
    const int gap = year.left() - time.right() - 1;
    CHECK(gap > 0 && gap == genre.left() - year.right() - 1);
    QFont clock = element(panel.design, "Time").font;
    clock.setKerning(false);
    const QFontMetricsF metrics(clock, &panel);
    qreal widest = 0;
    for (int second = 0; second <= 610; ++second) {
        const auto label = QString("%1:%2 / 10:10").arg(second/60).arg(second%60,2,10,QChar('0'));
        widest = qMax(widest, metrics.horizontalAdvance(label));
    }
    std::fprintf(stderr, "Clock width %d, widest measured combination %.3f, year %d, genre %d, gap %d\n",
                 time.width(), double(widest), year.width(), genre.width(), gap);
    CHECK(time.width() == int(std::ceil(widest)));
    for (auto position : {0, 599000, 600000, 610000}) {
        song.positionMs = position;
        panel.present(song,info,{});
        CHECK(box("Year") == year && box("Genre") == genre && box("Time") == time);
    }
    const int standard = panel.width();
    panel.resize(standard-42, panel.height());
    CHECK(box("Time").width() == time.width() && box("Year").width() == year.width());
    // On systems without fonts, Qt can leave fewer than 42 pixels for Genre.
    // Once that space runs out, the cover and controls shrink to fit the year.
    if (genre.width() >= 42) CHECK(box("Genre").width() == genre.width()-42);
    else CHECK(box("Genre").isEmpty());
    panel.resize(standard+190, panel.height());
    CHECK(box("Time") == time && box("Year") == year);
    CHECK(box("Genre").width() == genre.width()+190);
    info.albumYear = info.year;
    info.year.clear();
    panel.present(song,info,{});
    CHECK(box("Year") == year);
    info.albumYear.clear();
    panel.present(song,info,{});
    CHECK(box("Year").isEmpty() && box("Genre").left() == year.left());
    element(panel.design, "Time").font.setPixelSize(22);
    CHECK(box("Time").width() > time.width());
    song.positionMs = -1;
    panel.present(song,info,{});
    CHECK(box("Time").isEmpty() && box("Genre").left() == time.left());
    info.genre.clear();
    panel.present(song,info,{});
    CHECK(box("Genre").isEmpty());
    return true;
}

bool checkTooltips(Panel &panel, Track song, Info info)
{
    auto design = Design::preset(3);
    element(design, "Biography").box.setHeight(.06);
    panel.setDesign(design);
    auto hover = [&](const QString &field) {
        const auto point = panel.fieldBox(element(panel.design,field)).center();
        QHelpEvent help(QEvent::ToolTip, point, panel.mapToGlobal(point));
        QApplication::sendEvent(&panel, &help);
        return help.isAccepted();
    };
    song.title = QString(150, 'a') + " <&>";
    info.biography = QString("Several lines of biography. ").repeated(15);
    panel.present(song,info,{});
    CHECK(hover("Song"));
    CHECK(QToolTip::text().contains(song.title.toHtmlEscaped()));
    CHECK(hover("Biography"));
    CHECK(QToolTip::text().contains(info.biography));
    // Give the short samples ample vertical room even with a tall system font.
    element(panel.design, "Song").font.setPixelSize(13);
    element(panel.design, "Biography").font.setPixelSize(10);
    song.title = "Fit";
    info.biography = "Fit";
    panel.present(song,info,{});
    CHECK(!hover("Song"));
    CHECK(!hover("Biography"));
    CHECK(!hover("Year"));
    return true;
}
}

int main(int argc, char **argv)
{
    QApplication app(argc,argv);
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &text) {
        std::fprintf(stderr, "%s\n", qPrintable(text));
    });
    Panel panel;
    Track song;
    song.title = "An Evening on Europa";
    song.artist = "Formidable Fortitude";
    song.album = "The Last Transmission";
    song.playing = true;
    song.positionMs = 53000;
    song.durationMs = 195000;
    Info info;
    info.genre = "Electronic";
    info.country = "Spain";
    info.formed = "2017";
    info.year = "2024";
    info.biography = "Formidable Fortitude is the only DJ in Universe 12 who holds a speaker in each hand for the entire set.";
    Stats stats;
    stats.plays = 7;
    stats.artistPlays = 247;
    song.source = "YouTube Music";
    stats.first = QDateTime(QDate(2025,5,12), QTime(13,0));
    stats.previous = stats.first.addDays(7);
    panel.present(song,info,stats);
    panel.show();
    const auto out = qEnvironmentVariable("PRESENTER_SCREENSHOTS");
    for (int i=0;i<Design::presets().size();++i) {
        auto design = Design::preset(i);
        panel.setDesign(Design::readCurrent(design.serialize()));
        app.processEvents();
        if (panel.size()!=design.size || panel.design.elements.size()!=design.elements.size()) return 1;
        auto image = panel.grab().toImage();
        if (image.isNull() || image.pixelColor(image.width()/2,image.height()/2).alpha()<150) return 2;
        if (!out.isEmpty() && !image.save(out+"/layout-"+QString::number(i)+".png")) return 3;
        for (int k=0;k<design.elements.size();++k) {
            auto a = panel.design.elements[k], b = design.elements[k];
            if (a.visible!=b.visible || a.name!=b.name || a.font.pixelSize()!=b.font.pixelSize()) return 4;
        }
    }
    if (panel.size() != QSize(920,190)) return 11;
    auto detailed = Design::preset(3);
    for (const auto &field : panel.design.elements)
        if (field.visible != element(detailed, field.name).visible) return 12;
    panel.setDesign(detailed);
    const auto send = [&](QEvent::Type type, QPointF pos) {
        QMouseEvent event(type,pos,panel.mapToGlobal(pos),type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                          type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(&panel,&event);
    };
    QStringList commands;
    QObject::connect(&panel,&Panel::command,[&](const QString &s){commands << s;});
    for (int x : {190,232,268}) send(QEvent::MouseButtonPress,QPointF(x,150));
    if (commands!=QStringList{"Previous","PlayPause","Next"}) return 5;
    panel.setEditing(true);
    auto before = panel.design.elements.at(2).box;
    send(QEvent::MouseButtonPress,{220,52});
    send(QEvent::MouseMove,{190,72});
    send(QEvent::MouseButtonRelease,{190,72});
    if (panel.selection!=2 || panel.design.elements.at(2).box==before) return 6;
    if (panel.design.elements.at(2).box!=Design::readCurrent(panel.design.serialize()).elements.at(2).box) return 7;
    panel.setEditing(false);
    std::fprintf(stderr, "Checked rendering, playback controls and dragging. Checking upgrades, spacing and tooltips.\n");
    if (!checkUpgrades() || !checkSpacing(panel, song, info) || !checkTooltips(panel, song, info)) return 10;
    qInfo() << "Rendered five layouts, restored the field settings, checked playback controls and moved the song title.";
    // Closing just the panel must leave it available for a second launch.
    // A close event must also let an explicit Quit finish, even with history open.
    app.setQuitOnLastWindowClosed(false);
    QObject::connect(&panel, &Panel::hideRequested, &panel, &Panel::hide);
    if (!panel.close() || panel.isVisible()) {
        qCritical() << "The panel rejected the close event.";
        return 8;
    }
    panel.show();
    QDialog history;
    history.show();
    QTimer::singleShot(0, &app, &QApplication::quit);
    QTimer::singleShot(3000, &app, [] {
        qCritical() << "The music panel prevented the application from quitting.";
        QCoreApplication::exit(9);
    });
    return app.exec();
}
