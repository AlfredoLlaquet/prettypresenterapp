#include "panel.h"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QMouseEvent>
#include <QTemporaryDir>

int main(int argc, char **argv)
{
    QApplication app(argc,argv);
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
    stats.artistMs = 34760000;
    stats.first = QDateTime(QDate(2025,5,12), QTime(13,0));
    stats.previous = stats.first.addDays(7);
    stats.rank = 3;
    panel.present(song,info,stats);
    panel.show();
    const auto out = qEnvironmentVariable("PRESENTER_SCREENSHOTS");
    for (int i=0;i<Design::presets().size();++i) {
        auto design = Design::preset(i);
        panel.setDesign(Design::read(design.serialize()));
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
    if (panel.design.elements.at(2).box!=Design::read(panel.design.serialize()).elements.at(2).box) return 7;
    qInfo() << "Rendered four layouts, restored the field settings, checked playback controls and moved the song title.";
    return 0;
}
