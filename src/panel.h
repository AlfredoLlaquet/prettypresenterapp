#pragma once

#include "model.h"

#include <QColor>
#include <QFont>
#include <QImage>
#include <QVariantMap>
#include <QWidget>
#include <QVector>

struct Element {
    QString name;
    QRectF box;
    QFont font;
    QColor ink;
    bool visible = false;
    bool center = false;
};

struct Design {
    QSize size;
    QColor background{"#12191f"}, accent{"#5de4cd"};
    int opacity = 98;
    int margin = 14;
    bool adapt = true;
    bool automaticDetails = false, detailedBanner = false;
    QVector<Element> elements;

    static QStringList presets();
    static Design preset(int index);
    QByteArray serialize() const;
    QByteArray serializeSaved() const;
    static Design readSaved(const QByteArray &data);
    static Design readCurrent(const QByteArray &data, const QVariantMap &saved = {});

private:
    int originalPreset = -1;
};

class Panel final : public QWidget {
    Q_OBJECT
public:
    Panel();
    void present(const Track &track, const Info &info, const Stats &stats);
    void setCover(const QImage &cover);
    void setDesign(const Design &layout);
    void setEditing(bool enabled);
    void setOptions(bool above, bool lock, bool passThrough);
    void select(int index);
    QRect fieldBox(const Element &element, bool showEmpty = false) const;
    void startMovingField(int index);
    Design design;
    int selection = 0;
    bool editing = false;
    bool locked = false;
    bool pinned = false;
    bool stalled = false;

signals:
    void menuRequested(QPoint globalPosition);
    void command(QString action);
    void changed();
    void details();
    void hideRequested();

protected:
    bool event(QEvent *) override;
    void showEvent(QShowEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void closeEvent(QCloseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

private:
    QRect workspace() const;
    QRect proportionalBox(const Element &) const;
    QRect detailsBox(const Element &, bool showEmpty) const;
    int timeWidth(const QFont &font) const;
    int yearWidth(const QFont &font) const;
    int detailsReferenceWidth() const;
    QString clippedLabel(QPoint position, QRect *bounds = nullptr) const;
    void dismissChangedHint();
    QRect menuButton() const;
    Qt::Edges edgesAt(QPoint position) const;
    QString caption(const QString &name) const;

    Track track;
    Info info;
    Stats stats;
    QImage cover, mascot;
    QColor tint;
    int moving = -1;
    QPoint origin;
    QRect startBox;
    bool resizing = false;
    bool firstFrame = true;
    QPoint hintPoint;
    QString activeHint;
    mutable QFont measuredFont, measuredYearFont;
    mutable int measuredYearDpi = 0, measuredYearWidth = 0;
    mutable qint64 measuredSeconds = 0;
    mutable int measuredDpi = 0, measuredWidth = 0;
};
