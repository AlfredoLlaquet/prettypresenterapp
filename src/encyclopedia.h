#pragma once

#include "model.h"
#include <QObject>

class QNetworkAccessManager;
class QWidget;

class Encyclopedia : public QObject {
    Q_OBJECT
public:
    explicit Encyclopedia(QObject *parent = nullptr);
    Encyclopedia(QNetworkAccessManager &network, QObject *parent);
    bool initialize();
    Info lookup(const Track &track, bool requestMissing = true);
    QString biographyStatus(const Track &track) const;
    void stop();
    void updateDuration(const Track &track);
    bool prepareRestore();
    void resumeAfterRestore(bool replaced = false);
    QWidget *settingsWidget();
    void edit(const Track &track);
    void refresh(const Track &track);

signals:
    void updated(Track track, Info info);
    void biographyStatusChanged();
    void problem(QString message);

private:
    class Private;
    Private *d;
};
