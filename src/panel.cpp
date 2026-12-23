#include "panel.h"
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
#include "plasma.h"
#endif

#include <QApplication>
#include <QCloseEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QWindow>
#include <algorithm>

namespace {
const QStringList fields = {"Cover", "Status", "Song", "Artist", "Album", "Genre", "Year",
    "Country", "Progress", "Time", "Controls", "Plays", "Previous play", "Biography",
    "First play", "Artist time", "Rank", "Player", "Album year", "Formed", "Related artists"};

QString clockText(qint64 milliseconds)
{
    auto seconds = qMax<qint64>(0, milliseconds / 1000);
    return QString::number(seconds / 60) + ":" + QString::number(seconds % 60).rightJustified(2, '0');
}

QString dateText(const QDateTime &date)
{
    return QLocale().toString(date.toLocalTime(), QLocale::ShortFormat);
}

void drawControls(QPainter &p, const QRect &box, bool playing, QColor color)
{
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    for (int i = 0; i < 3; ++i) {
        p.save();
        p.translate(box.left() + box.width() * (i + 0.5) / 3., box.center().y());
        auto scale = qMin(box.height() * 0.045, box.width() / 67.);
        p.scale(i == 0 ? -scale : scale, scale);
        if (i == 1 && playing) {
            for (int x : {-6, 2}) p.drawRoundedRect(QRectF(x, -7, 4, 14), 1, 1);
        } else {
            p.drawPolygon(QPolygonF{QPointF(-6, -7), QPointF(5.5, 0), QPointF(-6, 7)});
            if (i != 1) p.drawRoundedRect(QRectF(5, -7, 2.5, 14), 1, 1);
        }
        p.restore();
    }
    p.restore();
}
}

QStringList Design::presets()
{
    return {"Short banner", "Wide banner", "Square", "Detailed"};
}

Design Design::preset(int index)
{
    Design d;
    const auto set = [&](QString name, int x, int y, int w, int h, int font = 13, bool bold = false, bool center = false) {
        Element &e = d.elements[fields.indexOf(name)];
        e.box = QRectF(double(x) / (d.size.width()-2*d.margin), double(y)/(d.size.height()-2*d.margin),
                       double(w)/(d.size.width()-2*d.margin), double(h)/(d.size.height()-2*d.margin));
        e.visible = true;
        e.center = center;
        e.font.setPixelSize(font);
        e.font.setBold(bold);
    };
    for (auto &name : fields) {
        Element e;
        e.name = name;
        e.box = QRectF(.1, .4, .8, .2);
        e.font.setPixelSize(13);
        d.elements.append(e);
    }
    if (index == 0) {
        d.size = QSize(430, 78);
        d.margin = 10;
        set("Song", 5, 0, 382, 24, 18, true);
        set("Artist", 5, 24, 390, 21, 14);
        set("Progress", 5, 48, 400, 8);
    } else if (index == 2) {
        d.size = QSize(364, 364);
        set("Cover", 66, 0, 204, 204);
        set("Song", 0, 211, 336, 31, 22, true, true);
        set("Artist", 0, 243, 336, 21, 15, false, true);
        set("Album", 0, 265, 336, 19, 13, false, true);
        set("Progress", 4, 288, 328, 9);
        set("Controls", 107, 301, 122, 34);
        set("Time", 238, 305, 96, 24, 12, false, true);
        set("Plays", 0, 305, 98, 24, 12, false, true);
    } else {
        d.size = index == 3 ? QSize(570, 380) : QSize(570, 182);
        set("Cover", 0, 0, 154, 154);
        set("Status", 171, 0, 210, 18, 11, true);
        set("Song", 171, 18, 369, 34, 24, true);
        set("Artist", 171, 52, 367, 24, 17);
        set("Album", 171, 77, 369, 21, 13);
        set("Plays", 405, 0, 105, 18, 12);
        set("Progress", 171, 103, 368, 10);
        set("Controls", 164, 119, 106, 33);
        set("Time", 283, 122, 125, 26, 13);
        set("Year", 408, 122, 47, 26, 13);
        set("Genre", 457, 122, 83, 26, 13);
        if (index == 3) {
            set("Country", 3, 172, 216, 22, 14, true);
            set("Formed", 226, 172, 142, 22, 13);
            set("Rank", 372, 172, 167, 22, 13);
            set("Biography", 3, 201, 536, 95, 14);
            set("Previous play", 3, 301, 269, 22, 13);
            set("First play", 273, 301, 266, 22, 13);
            set("Artist time", 3, 325, 293, 22, 13);
            set("Player", 304, 325, 235, 22, 12);
        }
    }
    return d;
}

QByteArray Design::serialize() const
{
    QJsonArray fields;
    for (const auto &e : elements) {
        fields.append(QJsonObject{{"name", e.name}, {"x", e.box.x()}, {"y", e.box.y()},
            {"w", e.box.width()}, {"h", e.box.height()}, {"visible", e.visible},
            {"font", e.font.toString()}, {"ink", e.ink.isValid() ? e.ink.name() : QString()},
            {"center", e.center}});
    }
    return QJsonDocument(QJsonObject{{"width", size.width()}, {"height", size.height()},
        {"margin", margin}, {"opacity", opacity}, {"adapt", adapt}, {"accent", accent.name()},
        {"background", background.name()}, {"fields", fields}}).toJson(QJsonDocument::Compact);
}

Design Design::read(const QByteArray &data)
{
    const auto obj = QJsonDocument::fromJson(data).object();
    Design d = preset(1);
    if (!obj.contains("fields")) return d;
    d.size = QSize(qBound(180, obj["width"].toInt(570), 8192), qBound(55, obj["height"].toInt(182), 8192));
    d.margin = qBound(0, obj["margin"].toInt(14), 24);
    d.opacity = qBound(10, obj["opacity"].toInt(98), 100);
    d.adapt = obj["adapt"].toBool(true);
    for (auto key : {"background", "accent"}) {
        QColor color(obj[key].toString());
        if (color.isValid()) (QString(key) == "accent" ? d.accent : d.background) = color;
    }
    for (const auto value : obj["fields"].toArray()) {
        auto o = value.toObject();
        int i = fields.indexOf(o["name"].toString());
        if (i < 0) continue;
        auto &e = d.elements[i];
        e.box = QRectF(o["x"].toDouble(),o["y"].toDouble(),o["w"].toDouble(),o["h"].toDouble())
                  .intersected(QRectF(0,0,1,1));
        if (e.box.isEmpty()) continue;
        e.visible = o["visible"].toBool();
        e.font.fromString(o["font"].toString());
        e.ink = QColor(o["ink"].toString());
        e.center = o["center"].toBool();
    }
    return d;
}

Panel::Panel() : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint),
                 mascot(":/presenter.png")
{
    setWindowTitle("Pretty Music Presenter");
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setMinimumSize(180,55);
    setMouseTracking(true);
    setDesign(Design::preset(1));
}

void Panel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    firstFrame = true;
}

void Panel::setDesign(const Design &layout)
{
    design = layout;
    resize(design.size);
    update();
    emit changed();
}

void Panel::setEditing(bool enabled)
{
    editing = enabled;
    moving = -1;
    update();
}

void Panel::select(int index)
{
    if (index >= 0 && index < design.elements.size()) selection = index;
    update();
}

void Panel::setOptions(bool above, bool lock, bool passThrough)
{
    locked = lock;
    bool shown = isVisible();
    auto flags = windowFlags();
    flags.setFlag(Qt::WindowStaysOnTopHint, above);
    flags.setFlag(Qt::WindowTransparentForInput, passThrough);
    if (flags != windowFlags()) {
        auto where = pos();
        setWindowFlags(flags);
        move(where);
        if (shown) show();
    }
}

void Panel::present(const Track &song, const Info &details, const Stats &listening)
{
    track = song;
    info = details;
    stats = listening;
    setAccessibleName(song.valid() ? QString("%1 by %2").arg(song.title,song.artist) : "Pretty Music Presenter");
    update();
}

void Panel::setCover(const QImage &image)
{
    cover = image;
    tint = {};
    if (!image.isNull()) {
        const auto sample = image.scaled(16, 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        int score = 0;
        for (int y=0;y<16;++y) for (int x=0;x<16;++x) {
            QColor c = sample.pixelColor(x,y);
            int next = c.hsvSaturation() * c.value();
            if (next > score && c.alpha()>160) {
                tint = QColor::fromHsv(c.hsvHue(),qMin(165,c.hsvSaturation()),246);
                score = next;
            }
        }
    }
    update();
}

QString Panel::caption(const QString &name) const
{
    if (name == "Status") return pinned ? "SAVED VIEW" : (track.playing ? "NOW PLAYING" : track.valid() ? "PAUSED" : "READY");
    if (name == "Song") return track.valid() ? track.title : "Pretty Music Presenter";
    if (name == "Artist") return track.valid() ? track.artist : "Waiting for music";
    if (name == "Album") return track.valid() ? track.album : "Right-click anywhere for settings and history.";
    if (!track.valid()) return {};
    if (name == "Time" && track.positionMs >= 0)
        return clockText(track.positionMs) + (track.durationMs>0 ? " / " + clockText(track.durationMs) : QString());
    if (name == "Player") return track.source;
    if (name == "Genre") return info.genre;
    if (name == "Country") return info.country;
    if (name == "Year") return info.year;
    if (name == "Album year" && !info.albumYear.isEmpty()) return "Album released in " + info.albumYear;
    if (name == "Formed" && !info.formed.isEmpty()) return "Formed in " + info.formed;
    if (name == "Related artists") return info.related;
    if (name == "Biography") return info.biography.isEmpty() ? "Open Settings to look up music or enter your own notes." : info.biography;
    if (name == "Plays") return stats.plays == 1 ? "1 play" : QString::number(stats.plays) + " plays";
    if (name == "Previous play") return stats.previous.isValid() ? "Last played " + dateText(stats.previous) : "No earlier play";
    if (name == "First play" && stats.first.isValid()) return "First played " + dateText(stats.first);
    if (name == "Artist time" && !track.artist.isEmpty())
        return QString("Artist total   %1 h %2 min").arg(stats.artistMs/3600000).arg(stats.artistMs/60000%60);
    if (name == "Rank" && stats.rank) return QString("Artist rank   #%1").arg(stats.rank);
    return {};
}

QRect Panel::workspace() const
{
    const int m = design.margin;
    return rect().adjusted(m,m,-m,-m);
}

QRect Panel::box(const Element &e) const
{
    auto bounds = workspace();
    return QRectF(bounds.x()+e.box.x()*bounds.width(),bounds.y()+e.box.y()*bounds.height(),
                  e.box.width()*bounds.width(),e.box.height()*bounds.height()).toRect();
}

QRect Panel::menuButton() const { return QRect(width()-36, 7, 30, 28); }

void Panel::paintEvent(QPaintEvent *)
{
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    if (firstFrame) {
        firstFrame = false;
        applyPlasmaPanelOptions(this);
    }
#endif
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QColor accent = design.adapt && tint.isValid() ? tint : design.accent;
    QColor base = design.background;
    base.setAlphaF(design.opacity/100.);
    bool dark = base.lightness() < 150;
    QColor foreground = dark ? QColor("#f8f9fa") : QColor("#101921");
    QColor muted = dark ? QColor("#b5c3cb") : QColor("#384657");
    if (!dark && design.adapt) accent = accent.darker(215);
    QColor blend = QColor::fromRgbF(base.redF()*.85+accent.redF()*.15,base.greenF()*.85+accent.greenF()*.15,
                                    base.blueF()*.85+accent.blueF()*.15,base.alphaF());
    QLinearGradient backdrop(0,0,width(),height());
    backdrop.setColorAt(0,blend);
    backdrop.setColorAt(.74,base);
    p.setPen(QPen(QColor(160,170,180,48),1));
    p.setBrush(backdrop);
    p.drawRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-.5), 14, 14);
    for (int i=0; i<design.elements.size();++i) {
        const auto &e = design.elements[i];
        if (!e.visible) continue;
        p.save();
        auto r = box(e);
        p.setClipRect(r);
        auto ink = e.ink.isValid() ? e.ink : (e.name=="Status" || e.name=="Artist") ? accent
                    : (e.name=="Song" || e.name=="Biography" || e.name=="Controls") ? foreground : muted;
        p.setFont(e.font);
        if (e.name == "Cover") {
            const auto &source = cover.isNull() ? mascot : cover;
            auto size = source.size().scaled(r.size(),Qt::KeepAspectRatio);
            QRect target(QPoint(),size);
            target.moveCenter(r.center());
            QPainterPath clip;
            clip.addRoundedRect(target,9,9);
            p.setClipPath(clip);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(target,source);
        } else if (e.name == "Progress") {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(130,145,160,79));
            QRectF line(r.left(),r.center().y()-2,r.width(),4);
            p.drawRoundedRect(line,2,2);
            if (track.durationMs > 0 && track.positionMs>0) {
                line.setWidth(line.width()*qMin(1.,double(track.positionMs)/track.durationMs));
                p.setBrush(e.ink.isValid()?e.ink:accent);
                p.drawRoundedRect(line,2,2);
            }
        } else if (e.name == "Controls") {
            if (editing || (track.valid() && !pinned)) drawControls(p,r,track.playing,ink);
        } else {
            auto text = caption(e.name);
            if (editing && text.isEmpty()) text = e.name;
            p.setPen(ink);
            int align = e.center ? Qt::AlignHCenter : Qt::AlignLeft;
            if (e.name == "Biography" || e.name == "Related artists")
                p.drawText(r, align|Qt::AlignTop|Qt::TextWordWrap,text);
            else
                p.drawText(r,align|Qt::AlignVCenter,p.fontMetrics().elidedText(text,Qt::ElideRight,r.width()));
        }
        p.restore();
        if (editing) {
            p.save();
            p.setPen(QPen(i == selection ? accent : muted,1,i==selection?Qt::SolidLine:Qt::DotLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(r);
            if (i==selection) p.fillRect(QRect(r.bottomRight()-QPoint(8,8), QSize(9,9)),accent);
            p.restore();
        }
    }
    auto menu = menuButton();
    p.setBrush(stalled ? QColor("#ef8856") : pinned ? accent : muted);
    p.setPen(Qt::NoPen);
    for (int x : {-6,0,6}) p.drawEllipse(menu.center()+QPoint(x,0),2,2);
}

void Panel::resizeEvent(QResizeEvent *)
{
    design.size = size();
    emit changed();
}

Qt::Edges Panel::edgesAt(QPoint pos) const
{
    Qt::Edges edges;
    if (pos.x()<6) edges|=Qt::LeftEdge;
    if (pos.x()>=width()-6) edges|=Qt::RightEdge;
    if (pos.y()<6) edges|=Qt::TopEdge;
    if (pos.y()>=height()-6) edges|=Qt::BottomEdge;
    return edges;
}

void Panel::mousePressEvent(QMouseEvent *ev)
{
    auto pos = ev->position().toPoint();
    if (ev->button()==Qt::RightButton || menuButton().contains(pos)) {
        emit menuRequested(ev->globalPosition().toPoint());
        return;
    }
    if (ev->button()!=Qt::LeftButton) return;
    auto edges = edgesAt(pos);
    if (edges && !locked && windowHandle() && windowHandle()->startSystemResize(edges)) return;
    for (int i=design.elements.size()-1;i>=0;--i) {
        auto &e = design.elements[i];
        if (!e.visible || !box(e).contains(pos)) continue;
        if (editing) {
            selection = moving = i;
            startBox = box(e);
            resizing = (startBox.bottomRight()-pos).manhattanLength() < 22;
            origin = pos;
            emit changed();
            update();
            return;
        }
        if (e.name=="Controls" && !pinned && track.valid()) {
            int k = (pos.x()-box(e).x())*3/qMax(1,box(e).width());
            emit command(k==0?"Previous":k==1?"PlayPause":"Next");
            return;
        }
    }
    if (!locked && windowHandle()) windowHandle()->startSystemMove();
}

void Panel::mouseMoveEvent(QMouseEvent *ev)
{
    auto pos = ev->position().toPoint();
    if (moving>=0 && editing) {
        QRect r = startBox;
        auto bounds = workspace();
        auto delta = pos-origin;
        if (resizing) {
            r.setWidth(qBound(1,r.width()+delta.x(),qMax(1,bounds.right()-r.x()+1)));
            r.setHeight(qBound(1,r.height()+delta.y(),qMax(1,bounds.bottom()-r.y()+1)));
        } else {
            r.moveLeft(qBound(bounds.left(),r.left()+delta.x(),qMax(bounds.left(),bounds.right()-r.width()+1)));
            r.moveTop(qBound(bounds.top(),r.top()+delta.y(),qMax(bounds.top(),bounds.bottom()-r.height()+1)));
        }
        design.elements[moving].box = QRectF(double(r.x()-bounds.x())/bounds.width(),
            double(r.y()-bounds.y())/bounds.height(),double(r.width())/bounds.width(),double(r.height())/bounds.height());
        emit changed();
        update();
    } else {
        auto edges = edgesAt(pos);
        if (menuButton().contains(pos)) setCursor(Qt::PointingHandCursor);
        else if (!locked && edges) {
            if (edges==Qt::LeftEdge || edges==Qt::RightEdge) setCursor(Qt::SizeHorCursor);
            else if (edges==Qt::TopEdge || edges==Qt::BottomEdge) setCursor(Qt::SizeVerCursor);
            else setCursor((edges== (Qt::LeftEdge|Qt::TopEdge) || edges==(Qt::RightEdge|Qt::BottomEdge))
                         ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
        } else setCursor(editing ? Qt::SizeAllCursor : Qt::ArrowCursor);
    }
}

void Panel::mouseReleaseEvent(QMouseEvent *) { moving = -1; }
void Panel::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (!editing && e->button()==Qt::LeftButton && track.valid()) emit details();
}
void Panel::closeEvent(QCloseEvent *event)
{
    // The app stays in the tray after the last window closes. Rejecting this
    // event would also cancel an explicit Quit while another window is open.
    event->accept();
    emit hideRequested();
}
void Panel::keyPressEvent(QKeyEvent *e)
{
    if (e->key()==Qt::Key_Menu || e->key()==Qt::Key_F10) emit menuRequested(mapToGlobal(menuButton().center()));
    else if (e->key()==Qt::Key_Escape && editing) { setEditing(false); emit changed(); }
    else QWidget::keyPressEvent(e);
}
