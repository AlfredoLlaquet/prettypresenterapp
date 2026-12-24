#pragma once

#include "model.h"

#include <QObject>
#include <memory>

class ListeningWindow;

class History : public QObject {
    Q_OBJECT
public:
    explicit History(QObject *parent = nullptr);
    ~History() override;

    bool open(const QString &databasePath);
    QString lastError() const;
    void observe(const Track &track);
    void setThreshold(int seconds);
    Stats stats(const Track &track);
    void rememberInfo(const Track &track, const Info &info);
    void showWindow();
    bool finishListening(bool pauseWrites = false);
    void refreshMusic(bool replaced);

signals:
    void problem(QString message);
    void selected(Track track);
    void changed();

private:
    friend class ListeningWindow;
    struct Data;
    std::unique_ptr<Data> data;
    void report(const QString &message);
    void save();
    void finish();
    void observeAt(Track track, qint64 now, qint64 wallTime);
    friend class HistoryTestClock;
};
