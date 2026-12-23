#pragma once

#include "model.h"

#include <QColor>
#include <QFont>
#include <QImage>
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
    QVector<Element> elements;

    static QStringList presets();
    static Design preset(int index);
    QByteArray serialize() const;
    static Design read(const QByteArray &data);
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
    QRect box(const Element &) const;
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
};
