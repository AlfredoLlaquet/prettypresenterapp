#pragma once

#include "cloudsync.h"

#include <QObject>
#include <memory>

class QWidget;

class CloudController final : public QObject {
    Q_OBJECT
public:
    using Transfer = std::function<Cloud::Result(const Cloud::Request &)>;
    using CountPending = std::function<qint64(const QString &, const Cloud::Account &)>;

    explicit CloudController(const QString &databasePath, QObject *parent = nullptr,
                             Transfer transfer = Cloud::synchronize,
                             CountPending countPending = Cloud::pendingChanges);
    ~CloudController() override;
    QWidget *settingsWidget();
    void start();
    bool quitBlocked() const;
    void shutdown();

signals:
    void quitBlockedChanged(bool blocked);
    void readyToQuit();
    void musicChanged(bool replaced);
    void message(const QString &description);
    void prepareReplacement(bool *ready);

private:
    class Private;
    std::unique_ptr<Private> d;
};
