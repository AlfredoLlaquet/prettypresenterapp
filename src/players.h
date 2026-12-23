#pragma once

#include "model.h"

#include <QObject>
#include <QStringList>
#include <memory>

class PlayerState;

class Players final : public QObject {
    Q_OBJECT
public:
    explicit Players(QObject *parent = nullptr);
    ~Players() override;
    void start();
    QStringList sources() const;
    void setPreferred(const QString &source);
    void control(const QString &action);

signals:
    void changed(Track track);
    void problem(QString message);

private slots:
    void refresh();
    void serviceChanged(const QString &service, const QString &oldOwner, const QString &newOwner);

private:
    std::unique_ptr<PlayerState> state;
};
