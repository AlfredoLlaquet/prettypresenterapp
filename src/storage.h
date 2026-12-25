#pragma once

#include <QSettings>

namespace Storage {
QString directory();
void useTestDirectory(const QString &path);

// Run once with the application lock held, before opening the database or starting a transfer.
bool migrate(QString &error, QString &warning);
}

// All components use one explicit file. Organization and system defaults never participate.
class PresenterSettings final : public QSettings {
public:
    PresenterSettings() : QSettings(Storage::directory() + "/settings.ini", QSettings::IniFormat)
    {
        setFallbacksEnabled(false);
    }
};
