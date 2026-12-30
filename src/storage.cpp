#include "storage.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QSaveFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>
#include <memory>

namespace Storage {
namespace {
QString testDirectory;

QString base()
{
    return testDirectory.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                                   : QFileInfo(testDirectory).absolutePath();
}

bool identical(const QString &a, const QString &b)
{
    QFile left(a), right(b);
    if (!left.open(QIODevice::ReadOnly) || !right.open(QIODevice::ReadOnly) || left.size() != right.size())
        return false;
    while (!left.atEnd()) {
        auto block = left.read(256 * 1024);
        if (block.isEmpty() || block != right.read(block.size())) return false;
    }
    return right.atEnd() && left.error() == QFile::NoError && right.error() == QFile::NoError;
}

bool copyVerified(const QString &from, const QString &to, QString &error)
{
    error = QObject::tr("Could not move %1 to %2. The original is still in place. Check available space and folder permissions.")
        .arg(QDir::toNativeSeparators(from), QDir::toNativeSeparators(to));
    const QFileInfo target(to);
    if (QFileInfo(from).isSymLink() || !QFileInfo(from).isFile() || target.isSymLink()) return false;
    if (target.exists()) {
        if (target.isFile() && identical(from, to)) return true;
        error = QObject::tr("The files %1 and %2 differ. Pretty Presenter™ kept both. Quit the app and move the copy you want to set aside to a separate folder before trying again.").arg(from, to);
        return false;
    }
    QFile source(from);
    QSaveFile destination(to);
    if (!source.open(QIODevice::ReadOnly) || !destination.open(QIODevice::WriteOnly)) return false;
#ifdef Q_OS_UNIX
    if (!destination.setPermissions(QFile::ReadOwner | QFile::WriteOwner)) return false;
#endif
    while (!source.atEnd()) {
        auto block = source.read(256 * 1024);
        if (block.isEmpty() || destination.write(block) != block.size()) return false;
    }
    return source.error() == QFile::NoError && destination.commit() && identical(from, to);
}

bool validDatabase(const QString &name)
{
    const QString connection = "Check old listening history";
    bool ok = false;
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
        db.setDatabaseName(name);
        db.setConnectOptions("QSQLITE_OPEN_READONLY");
        if (db.open()) {
            QSqlQuery check(db);
            ok = check.exec("PRAGMA quick_check") && check.next() && check.value(0).toString() == "ok";
        }
    }
    QSqlDatabase::removeDatabase(connection);
    return ok;
}

// Only visit the dedicated cache and backup subfolders. Never follow links out of them.
bool copyFolder(const QString &from, const QString &to, QStringList &copied, QString &error)
{
    if (!QFileInfo::exists(from)) return true;
    if (QFileInfo(from).isSymLink() || QFileInfo(to).isSymLink() || !QDir().mkpath(to)) {
        error = QObject::tr("Could not safely move %1 into %2. Check both folders.").arg(from, to);
        return false;
    }
    const QDir folder(from);
    for (const auto &entry : folder.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot)) {
        if (entry.isSymLink()) continue;
        const QString target = to + "/" + entry.fileName();
        if (entry.isDir()) {
            if (!copyFolder(entry.filePath(), target, copied, error)) return false;
        } else if (entry.isFile()) {
            if (!copyVerified(entry.filePath(), target, error)) return false;
            copied << entry.filePath();
        }
    }
    copied << from;
    return true;
}

void removeEmptyFolder(const QString &path)
{
    if (!QFileInfo(path).isSymLink()) QDir().rmdir(path);
}
}

QString directory()
{
    if (!testDirectory.isEmpty()) return testDirectory;
    const auto location = base();
    return QDir::isAbsolutePath(location) ? location + "/prettypresenter" : QString();
}

void useTestDirectory(const QString &path)
{
    testDirectory = path;
}

bool migrate(QString &error, QString &warning)
{
    error.clear();
    warning.clear();
    const auto folder = directory();
    const auto previous = base() + "/Pretty Apps/Pretty Presenter";
    const auto settingsPath = folder + "/settings.ini";
    if (folder.isEmpty() || QFileInfo(folder).isSymLink() || QFileInfo(settingsPath).isSymLink()) {
        error = QObject::tr("Check the Pretty Presenter™ data folder and its settings file.");
        return false;
    }
    PresenterSettings settings;
    if (settings.status() != QSettings::NoError) {
        error = QObject::tr("Cannot read %1. Check the settings file and try again.").arg(settingsPath);
        return false;
    }
    if (settings.value("storage/consolidated", false).toBool()) return true;

    std::unique_ptr<QLockFile> oldLock;
    if (QFileInfo::exists(previous)) {
        oldLock = std::make_unique<QLockFile>(previous + "/presenter.lock");
        oldLock->setStaleLockTime(0);
        if (QFileInfo(previous).isSymLink() || QFileInfo(base() + "/Pretty Apps").isSymLink() ||
            !oldLock->tryLock(0)) {
            error = QObject::tr("Quit the earlier version of Pretty Presenter™ and check your access to %1 before trying again.").arg(previous);
            return false;
        }
    }

    std::unique_ptr<QSettings> old;
    if (testDirectory.isEmpty())
        old = std::make_unique<QSettings>(QSettings::NativeFormat, QSettings::UserScope, "Pretty Apps", "Pretty Presenter");
    else
        old = std::make_unique<QSettings>(base() + "/config/Pretty Apps/Pretty Presenter.conf", QSettings::IniFormat);
    old->setFallbacksEnabled(false);
    bool plainFile = !testDirectory.isEmpty();
#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    plainFile = true;
#endif
    if (plainFile && QFileInfo(QFileInfo(old->fileName()).absolutePath()).isSymLink()) {
        error = QObject::tr("The previous settings folder is a symbolic link. Check %1 before upgrading.").arg(old->fileName());
        return false;
    }
    const auto keys = old->allKeys();
    if (old->status() != QSettings::NoError || QFileInfo(old->fileName()).isSymLink()) {
        error = QObject::tr("Cannot read the previous settings in %1. The original files have been kept.").arg(old->fileName());
        return false;
    }
    for (const auto &key : keys) {
        if (settings.contains(key) && settings.value(key) != old->value(key)) {
            error = QObject::tr("The old and new settings differ. Keep a copy of %1 and %2 before choosing which one to use.").arg(old->fileName(), settingsPath);
            return false;
        }
    }
    QStringList copied;
    const auto source = previous + "/music.sqlite";
    const auto target = folder + "/music.sqlite";
    for (const auto &ending : QStringList{"", "-wal", "-shm", "-journal"}) {
        const auto origin = source + ending;
        if (QFileInfo(origin).isSymLink() || QFileInfo(target + ending).isSymLink()) {
            error = QObject::tr("The music database or one of its journal files is a symbolic link. Check %1 and %2.").arg(source,target);
            return false;
        }
        if (!QFileInfo::exists(origin)) {
            if (QFileInfo::exists(source) && QFileInfo::exists(target + ending)) {
                error = QObject::tr("An unrelated database file already exists at %1. Both copies have been kept.").arg(target + ending);
                return false;
            }
            continue;
        }
        if (!QFileInfo::exists(source)) {
            error = QObject::tr("The database for %1 is missing. Restore the original database before upgrading.").arg(origin);
            return false;
        }
        if (!copyVerified(origin, target + ending, error)) return false;
        copied << origin;
    }
    if (!copyFolder(previous + "/backups", folder + "/backups", copied, error)) return false;
    if (QFileInfo::exists(source) && (!QFileInfo(target).size() || !validDatabase(target))) {
        error = QObject::tr("The copy of %1 did not pass the database check. Pretty Presenter™ kept the original.").arg(source);
        return false;
    }
    for (const auto &key : keys) settings.setValue(key, old->value(key));
    settings.sync();
    for (const auto &key : keys) {
        if (settings.value(key) != old->value(key)) {
            error = QObject::tr("Could not verify the settings in %1. The previous settings have been kept.").arg(settingsPath);
            return false;
        }
    }
    settings.setValue("storage/consolidated", true);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        error = QObject::tr("Could not save %1. The old files have been kept. Check write access and disk space.").arg(settingsPath);
        return false;
    }

    // From here on only the new copy is authoritative, even if cleanup is interrupted.
#ifdef Q_OS_WIN
    auto oldCache = previous + "/cache";
#else
    const auto cacheRoot = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    auto oldCache = cacheRoot.isEmpty() ? QString() : cacheRoot + "/Pretty Apps/Pretty Presenter";
#endif
    if (!testDirectory.isEmpty()) oldCache = base() + "/cache/Pretty Apps/Pretty Presenter";
    auto cleanupNotice = [&](const QString &path) {
        if (warning.isEmpty()) warning = QObject::tr("Your data is in %1. Some old files remain at %2.").arg(folder, path);
    };
    const bool safeCache = !oldCache.isEmpty() && !QFileInfo(oldCache).isSymLink() &&
        !QFileInfo(QFileInfo(oldCache).absolutePath()).isSymLink();
    if (safeCache && QFileInfo::exists(oldCache + "/covers")) {
        QStringList cacheCopies;
        if (!QFileInfo(folder + "/cache").isSymLink()
            && copyFolder(oldCache + "/covers", folder + "/cache/covers", cacheCopies, error))
            copied += cacheCopies;
        else cleanupNotice(oldCache);
    }
    for (const auto &path : copied) {
        if (QFileInfo(path).isDir()) removeEmptyFolder(path);
        else if (!QFile::remove(path)) cleanupNotice(path);
    }
    const auto oldName = old->fileName();
    if (!keys.isEmpty()) {
        old->clear();
        old->sync();
        if (old->status() != QSettings::NoError) cleanupNotice(oldName);
    }
    old.reset();
    if (plainFile) {
        if (QFileInfo(oldName).isFile() && QFileInfo(oldName).size() == 0 && !QFile::remove(oldName))
            cleanupNotice(oldName);
        removeEmptyFolder(QFileInfo(oldName).absolutePath());
    }
    oldLock.reset();
    if (safeCache) {
        removeEmptyFolder(oldCache);
        removeEmptyFolder(QFileInfo(oldCache).absolutePath());
    }
    removeEmptyFolder(previous);
    removeEmptyFolder(base() + "/Pretty Apps");
    error.clear();
    return true;
}
}
