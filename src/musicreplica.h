#pragma once

#include <QList>
#include <QSqlDatabase>
#include <QStringList>
#include <optional>

// Each call uses a SQLite connection owned by the calling thread.
namespace MusicReplica {
struct Conflict {
    QString id;
    QString entry;
    QString field;
    QStringList choices;
};

bool initialize(QSqlDatabase database, QString &error);
bool hasMusic(QSqlDatabase database, QString &error);
qint64 watermark(QSqlDatabase database, QString &error);
qint64 changesSince(QSqlDatabase database, qint64 since, QString &error);

// Pass -1 to include all music, including information received from other computers.
// Save through only after the drive confirms the upload.
bool writePackage(QSqlDatabase database, const QString &path, qint64 since, qint64 &through, QString &error);

// Both operations can run together inside a single transaction on the caller's connection.
bool applyPackage(QSqlDatabase database, const QString &path, QString &error,
                  std::optional<bool> requireFull = std::nullopt);
bool clearMusic(QSqlDatabase database, QString &error);

QList<Conflict> conflicts(QSqlDatabase database, QString &error);
bool resolve(QSqlDatabase database, const QString &id, int index, QString &error);
}
