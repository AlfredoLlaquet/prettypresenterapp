#include "panel.h"
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
#include "plasma.h"
#endif

#include <QApplication>
#include <QCloseEvent>
#include <QFontMetricsF>
#include <QHelpEvent>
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
#include <QToolTip>
#include <QWindow>
#include <algorithm>
#include <array>
#include <cmath>

namespace {
const QStringList fields = {"Cover", "Status", "Song", "Artist", "Album", "Genre", "Year",
    "Country", "Progress", "Time", "Controls", "Plays", "Previous play", "Biography",
    "First play", "Artist plays", "Player", "Album year", "Formed", "Related artists"};

QString clockText(qint64 milliseconds)
{
    auto seconds = qMax<qint64>(0, milliseconds / 1000);
    return QString::number(seconds / 60) + ":" + QString::number(seconds % 60).rightJustified(2, '0');
}

QString dateText(const QDateTime &date)
{
    return QLocale().toString(date.toLocalTime(), QLocale::ShortFormat);
}

bool wraps(const Element &e)
{
    return e.name == "Biography" || e.name == "Related artists";
}

int alignment(const Element &e)
{
    const int horizontal = e.center ? Qt::AlignHCenter : Qt::AlignLeft;
    return horizontal | (wraps(e) ? int(Qt::AlignTop) | Qt::TextWordWrap : int(Qt::AlignVCenter));
}

constexpr int fieldGap = 6;

bool inTimeRow(const QString &name)
{
    return name == "Time" || name == "Year" || name == "Genre";
}

bool besideCover(const QString &name)
{
    return name == "Status" || name == "Song" || name == "Artist" || name == "Album" ||
           name == "Plays" || name == "Progress";
}

QFont labelFont(const Element &e, bool automatic)
{
    QFont font = e.font;
    // Measure and draw the changing digits with the same independent advances.
    if (automatic && (e.name == "Time" || e.name == "Year")) font.setKerning(false);
    return font;
}

using DigitWidths = std::array<qreal, 10>;
DigitWidths digitWidths(const QFontMetricsF &metrics)
{
    DigitWidths widths;
    for (int i = 0; i < 10; ++i) widths[i] = metrics.horizontalAdvance(QString::number(i));
    return widths;
}

// For each possible first digit below the limit, the remaining digits can
// all be the widest digit. This also covers recordings lasting many hours.
qreal widestMinutes(qint64 limit, const DigitWidths &widths)
{
    const auto digits = QString::number(limit);
    const auto widest = *std::max_element(widths.begin(), widths.end());
    qreal best = widths[0], prefix = 0;
    if (digits.size() > 1)
        best = *std::max_element(widths.begin()+1, widths.end()) + (digits.size()-2)*widest;
    for (int i = 0; i < digits.size(); ++i) {
        int next = digits[i].digitValue();
        for (int k = i == 0 ? 1 : 0; k < next; ++k)
            best = qMax(best, prefix + widths[k] + (digits.size()-i-1)*widest);
        prefix += widths[next];
    }
    return qMax(best, prefix);
}

qreal widestElapsed(qint64 seconds, const DigitWidths &widths)
{
    const auto minutes = seconds / 60;
    qreal lastMinute = 0;
    for (const auto digit : QString::number(minutes)) lastMinute += widths[digit.digitValue()];
    qreal lastSeconds = 0, anySeconds = 0;
    for (int i = 0; i < 60; ++i) {
        anySeconds = qMax(anySeconds, widths[i/10] + widths[i%10]);
        if (i == seconds % 60) lastSeconds = anySeconds;
    }
    const auto last = lastMinute + lastSeconds;
    return minutes ? qMax(last, widestMinutes(minutes - 1, widths) + anySeconds) : last;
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
    return {"Short banner", "Wide banner", "Square", "Detailed", "Detailed banner"};
}

namespace {
// Keep this description of the 0.2.0 layouts intact. Those settings did not
// record whether the active layout still matched a built-in one.
Design originalLayout(int index)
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
    } else if (index == 4) {
        d.size = QSize(920, 190);
        d.margin = 10;
        d.automaticDetails = d.detailedBanner = true;
        set("Cover", 0, 0, 144, 144);
        set("Status", 156, 0, 312, 16, 11, true);
        set("Song", 156, 16, 312, 28, 21, true);
        set("Artist", 156, 44, 312, 22, 16);
        set("Album", 156, 66, 312, 20, 13);
        set("Progress", 156, 92, 312, 8);
        set("Controls", 156, 106, 88, 34);
        set("Time", 250, 110, 93, 26, 12);
        set("Year", 349, 110, 36, 26, 12);
        set("Genre", 391, 110, 77, 26, 12);
        set("Country", 480, 0, 205, 22, 14, true);
        set("Formed", 692, 0, 172, 22, 13);
        set("Biography", 480, 26, 420, 118, 13);
        set("Player", 0, 148, 144, 22, 12);
        set("Plays", 156, 148, 90, 22, 13);
        set("Artist plays", 252, 148, 216, 22, 13);
        set("First play", 480, 148, 208, 22, 12);
        set("Previous play", 692, 148, 208, 22, 12);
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
            set("Biography", 3, 201, 536, 95, 14);
            set("Previous play", 3, 301, 269, 22, 13);
            set("First play", 273, 301, 266, 22, 13);
            set("Artist plays", 3, 325, 293, 22, 13);
            set("Player", 304, 325, 235, 22, 12);
        }
    }
    return d;
}

QJsonObject description(const Design &layout)
{
    QJsonArray items;
    for (const auto &e : layout.elements) {
        items.append(QJsonObject{{"name", e.name}, {"x", e.box.x()}, {"y", e.box.y()},
            {"w", e.box.width()}, {"h", e.box.height()}, {"visible", e.visible},
            {"font", e.font.toString()}, {"ink", e.ink.isValid() ? e.ink.name() : QString()},
            {"center", e.center}});
    }
    return QJsonObject{{"width", layout.size.width()}, {"height", layout.size.height()},
        {"margin", layout.margin}, {"opacity", layout.opacity}, {"adapt", layout.adapt},
        {"accent", layout.accent.name()}, {"background", layout.background.name()}, {"fields", items}};
}

QJsonObject legacyDescription(int index, bool reopened)
{
    Design old = originalLayout(index);
    old.elements[fields.indexOf("Artist plays")].name = "Artist time";
    Element retired;
    retired.name = "Rank";
    retired.font.setPixelSize(13);
    retired.box = QRectF(.1, .4, .8, .2);
    if (index == 3) {
        retired.visible = true;
        retired.font.setBold(false);
        retired.box = QRectF(372./542, 172./352, 167./542, 22./352);
    }
    old.elements.insert(16, retired);
    if (reopened) {
        // 0.2.0 clipped each rectangle to the panel on loading. Subtracting
        // the edges can change the last decimal place of a stored width.
        for (auto &item : old.elements) {
            item.box = item.box.intersected(QRectF(0,0,1,1));
            item.font.fromString(item.font.toString());
        }
    }
    return description(old);
}
}

Design Design::preset(int index)
{
    Design d = originalLayout(index);
    d.originalPreset = index;
    if (index == 3) {
        d.automaticDetails = true;
        d.elements[fields.indexOf("Country")].box = QRectF(3./542, 172./352, 319./542, 22./352);
        d.elements[fields.indexOf("Formed")].box = QRectF(329./542, 172./352, 210./542, 22./352);
    }
    return d;
}

QByteArray Design::serializeSaved() const
{
    auto obj = description(*this);
    obj["automaticDetails"] = automaticDetails;
    if (detailedBanner) obj["detailedBanner"] = true;
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

QByteArray Design::serialize() const
{
    // Only the active, unchanged layout follows a preset across updates.
    // Named copies always store all the fields, even when saved unedited.
    const auto snapshot = serializeSaved();
    if (originalPreset >= 0 && snapshot == preset(originalPreset).serializeSaved())
        return QJsonDocument(QJsonObject{{"defaultLayout", presets().at(originalPreset)}})
            .toJson(QJsonDocument::Compact);
    return snapshot;
}

Design Design::readCurrent(const QByteArray &data, const QVariantMap &saved)
{
    if (data.isEmpty()) return preset(1);
    const auto obj = QJsonDocument::fromJson(data).object();
    int index = presets().indexOf(obj.value("defaultLayout").toString());
    if (index >= 0 && obj.size() == 1) return preset(index);
    if (!obj.contains("automaticDetails") && obj.contains("fields")) {
        for (const QVariant &copy : saved)
            if (QJsonDocument::fromJson(copy.toByteArray()).object() == obj) return readSaved(data);
        for (int i = 0; i < 4; ++i)
            if (obj == legacyDescription(i, false) || obj == legacyDescription(i, true)) return preset(i);
    }
    return readSaved(data);
}

Design Design::readSaved(const QByteArray &data)
{
    const auto obj = QJsonDocument::fromJson(data).object();
    Design d = originalLayout(1);
    if (!obj.contains("fields")) return d;
    d.detailedBanner = obj.value("detailedBanner").toBool();
    d.automaticDetails = obj.value("automaticDetails").toBool();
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
        const auto name = o["name"].toString();
        int i = fields.indexOf(name == "Artist time" ? "Artist plays" : name);
        if (i < 0) continue;
        auto &e = d.elements[i];
        e.box = QRectF(o["x"].toDouble(),o["y"].toDouble(),o["w"].toDouble(),o["h"].toDouble());
        if (!QRectF(0,0,1,1).contains(e.box)) e.box = e.box.intersected(QRectF(0,0,1,1));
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
    setWindowTitle("Pretty Presenter™");
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_AlwaysShowToolTips);
    connect(this, &Panel::changed, this, &Panel::dismissChangedHint);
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
    dismissChangedHint();
    setAccessibleName(song.valid() ? QString("%1 by %2").arg(song.title,song.artist) : "Pretty Presenter™");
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
    if (name == "Song") return track.valid() ? track.title : "Pretty Presenter™";
    if (name == "Artist") return track.valid() ? track.artist : "Waiting for music";
    if (name == "Album") return track.valid() ? track.album : "Right-click anywhere for settings and history.";
    if (!track.valid()) return {};
    if (name == "Time" && track.positionMs >= 0)
        return clockText(track.positionMs) + (track.durationMs>0 ? " / " + clockText(track.durationMs) : QString());
    if (name == "Player") return track.source;
    if (name == "Genre") return info.genre;
    if (name == "Country") return info.country;
    if (name == "Year") return info.displayYear();
    if (name == "Album year" && !info.displayAlbumYear().isEmpty()) return "Album released in " + info.displayAlbumYear();
    if (name == "Formed" && !info.formed.isEmpty()) return "Formed in " + info.formed;
    if (name == "Related artists") return info.related;
    if (name == "Biography") return info.biography.isEmpty() ? info.biographyStatus : info.biography;
    if (name == "Plays") return stats.plays == 1 ? "1 play" : QString::number(stats.plays) + " plays";
    if (name == "Previous play") return stats.previous.isValid() ? "Last played " + dateText(stats.previous) : "No earlier play";
    if (name == "First play" && stats.first.isValid()) return "First played " + dateText(stats.first);
    if (name == "Artist plays" && !track.artist.isEmpty())
        return QString("Artist total   %1").arg(stats.artistPlays == 1 ? "1 play" : QString::number(stats.artistPlays) + " plays");
    return {};
}

QRect Panel::workspace() const
{
    const int m = design.margin;
    return rect().adjusted(m,m,-m,-m);
}

QRect Panel::proportionalBox(const Element &e) const
{
    auto bounds = workspace();
    return QRectF(bounds.x()+e.box.x()*bounds.width(),bounds.y()+e.box.y()*bounds.height(),
                  e.box.width()*bounds.width(),e.box.height()*bounds.height()).toRect();
}

int Panel::timeWidth(const QFont &font) const
{
    const bool durationKnown = track.durationMs > 0;
    qint64 seconds = track.durationMs / 1000;
    if (!durationKnown) {
        // A live stream has no duration. Reserve the current number of minute
        // digits until the clock actually needs another one.
        qint64 nextMinute = 10;
        while (nextMinute <= track.positionMs / 60000) nextMinute *= 10;
        seconds = nextMinute * 60 - 1;
    }
    const auto key = durationKnown ? seconds + 1 : -seconds;
    if (key != measuredSeconds || font != measuredFont || logicalDpiY() != measuredDpi) {
        measuredSeconds = key;
        measuredDpi = logicalDpiY();
        measuredFont = font;
        const QFontMetricsF metrics(font, this);
        const auto suffix = durationKnown ? " / " + clockText(track.durationMs) : QString();
        measuredWidth = int(std::ceil(widestElapsed(seconds, digitWidths(metrics)) +
                            metrics.horizontalAdvance(":" + suffix)));
    }
    return measuredWidth;
}

int Panel::yearWidth(const QFont &font) const
{
    if (font != measuredYearFont || logicalDpiY() != measuredYearDpi) {
        measuredYearFont = font;
        measuredYearDpi = logicalDpiY();
        const auto digits = digitWidths(QFontMetricsF(font, this));
        measuredYearWidth = int(std::ceil(4 * *std::max_element(digits.begin(), digits.end())));
    }
    return measuredYearWidth;
}

int Panel::detailsReferenceWidth() const
{
    const int width = workspace().width();
    int reference = qRound(542 * qMin(1., width/420.));
    const auto &clock = design.elements.at(fields.indexOf("Time"));
    const auto &year = design.elements.at(fields.indexOf("Year"));
    const auto &buttons = design.elements.at(fields.indexOf("Controls"));
    const bool controls = buttons.visible && (editing || (track.valid() && !pinned));
    int available = width - 2;
    if (clock.visible && track.positionMs >= 0)
        available -= timeWidth(labelFont(clock,true)) + fieldGap;
    if (year.visible && (!info.year.isEmpty() || !info.albumYear.isEmpty()))
        available -= yearWidth(labelFont(year,true)) + fieldGap;
    // Allow room for the actual font even on desktops whose fallback glyphs
    // are unusually wide. Keep the controls usable on very small panels.
    const double edge = controls ? buttons.box.right() : buttons.box.left();
    if (edge > 0 && available < qRound(edge * reference))
        reference = qMin(reference, qMax(240, int((available-1) / edge)));
    return reference;
}

QRect Panel::detailsBox(const Element &e, bool showEmpty) const
{
    const auto field = [&](const QString &name) -> const Element & {
        return design.elements.at(fields.indexOf(name));
    };
    const auto &controls = field("Controls");
    const auto buttons = fieldBox(controls);
    int x = controls.visible && (showEmpty || (track.valid() && !pinned))
            ? buttons.right() + 1 + fieldGap : buttons.left();
    const int end = design.detailedBanner ? workspace().x() + qRound(workspace().width()*468./900)
                                          : workspace().right() - 1;
    for (const auto *name : {"Time", "Year", "Genre"}) {
        const auto &part = field(name);
        const auto text = caption(name);
        if (!part.visible || (text.isEmpty() && !showEmpty)) continue;
        const auto font = labelFont(part, true);
        int width = qMax(0, end - x);
        if (part.name == "Time") {
            width = qMin(width, text.isEmpty() ? QFontMetrics(font, this).horizontalAdvance(part.name)
                                               : timeWidth(font));
        } else if (part.name == "Year") {
            width = qMin(width, yearWidth(font));
        }
        if (part.name == e.name) {
            auto r = proportionalBox(part);
            r.setX(x);
            r.setWidth(width);
            return r;
        }
        x += width + fieldGap;
    }
    return {};
}

QRect Panel::fieldBox(const Element &e, bool showEmpty) const
{
    auto r = proportionalBox(e);
    if (!design.automaticDetails || !e.visible) return r;
    if (inTimeRow(e.name)) return detailsBox(e, editing || showEmpty);
    if (design.detailedBanner) return r;
    // Keep the artwork and playback buttons at their usual width so the
    // genre receives the extra space, even when widening a smaller panel.
    // Only shrink the left column once the time and year need that space.
    const auto bounds = workspace();
    if (e.name == "Cover" || e.name == "Controls" || besideCover(e.name)) {
        const int reference = detailsReferenceWidth();
        const int extra = bounds.width() - reference;
        const int x = bounds.x() + qRound(e.box.x()*reference);
        const int width = qRound(e.box.width()*reference);
        r.moveLeft(e.name == "Plays" ? x + extra : x);
        r.setWidth(besideCover(e.name) && e.name != "Plays" ? width + extra : width);
    }
    return r;
}

void Panel::startMovingField(int index)
{
    if (!design.automaticDetails) return;
    const auto &name = design.elements.at(index).name;
    if (!besideCover(name) && !inTimeRow(name) && name != "Cover" && name != "Controls") return;
    // Start manual positioning from the rectangles that are actually on
    // screen. Merely changing a font, color or visibility keeps the row live.
    const auto bounds = workspace();
    auto manual = design.elements;
    for (auto &item : manual) {
        if (!item.visible) continue;
        const auto r = fieldBox(item, true);
        if (r.isEmpty() || r == proportionalBox(item)) continue;
        item.box = QRectF(double(r.x()-bounds.x())/bounds.width(), double(r.y()-bounds.y())/bounds.height(),
                          double(r.width())/bounds.width(), double(r.height())/bounds.height());
    }
    design.elements = manual;
    design.automaticDetails = false;
}

QRect Panel::menuButton() const { return QRect(width()-36, 7, 30, 28); }

QString Panel::clippedLabel(QPoint position, QRect *bounds) const
{
    if (menuButton().contains(position)) return {};
    for (auto it = design.elements.crbegin(); it != design.elements.crend(); ++it) {
        const auto &e = *it;
        if (!e.visible) continue;
        const auto r = fieldBox(e);
        if (!r.contains(position)) continue;
        const auto text = caption(e.name);
        if (text.isEmpty()) continue;
        const QFontMetrics metrics(labelFont(e, design.automaticDetails), this);
        const auto needed = metrics.boundingRect(r, alignment(e), text);
        if (needed.height() <= r.height() && needed.width() <= r.width() &&
            (wraps(e) || metrics.elidedText(text, Qt::ElideRight, r.width()) == text)) return {};
        if (bounds) *bounds = r;
        // Rich text lets Qt wrap the hint. Song metadata must remain literal.
        return "<div>" + text.toHtmlEscaped().replace('\n', "<br>") + "</div>";
    }
    return {};
}

void Panel::dismissChangedHint()
{
    if (activeHint.isEmpty()) return;
    if (QToolTip::isVisible() && QToolTip::text() == activeHint) {
        if (clippedLabel(hintPoint) == activeHint) return;
        QToolTip::hideText();
    }
    activeHint.clear();
}

bool Panel::event(QEvent *event)
{
    if (event->type() != QEvent::ToolTip) return QWidget::event(event);
    auto *help = static_cast<QHelpEvent *>(event);
    hintPoint = help->pos();
    QRect bounds;
    activeHint = clippedLabel(hintPoint, &bounds);
    if (activeHint.isEmpty()) {
        QToolTip::hideText();
        event->ignore();
    } else {
        event->accept();
        QToolTip::showText(help->globalPos(), activeHint, this, bounds);
    }
    return true;
}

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
        auto r = fieldBox(e);
        if (r.isEmpty()) continue;
        p.save();
        p.setClipRect(r);
        auto ink = e.ink.isValid() ? e.ink : (e.name=="Status" || e.name=="Artist") ? accent
                    : (e.name=="Song" || e.name=="Biography" || e.name=="Controls") ? foreground : muted;
        p.setFont(labelFont(e, design.automaticDetails));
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
            if (!wraps(e)) text = p.fontMetrics().elidedText(text,Qt::ElideRight,r.width());
            p.drawText(r,alignment(e),text);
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
        if (!e.visible || !fieldBox(e).contains(pos)) continue;
        if (editing) {
            selection = moving = i;
            startBox = fieldBox(e);
            resizing = (startBox.bottomRight()-pos).manhattanLength() < 22;
            origin = pos;
            emit changed();
            update();
            return;
        }
        if (e.name=="Controls" && !pinned && track.valid()) {
            const auto buttons = fieldBox(e);
            int k = (pos.x()-buttons.x())*3/qMax(1,buttons.width());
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
        if (r == startBox && design.automaticDetails &&
            fieldBox(design.elements.at(moving)) == startBox) return;
        startMovingField(moving);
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
