#pragma once

#include <QCryptographicHash>
#include <QDir>
#include <QString>

inline QString musicChannel()
{
#ifdef Q_OS_LINUX
    // Each Flatpak launch has a private temporary directory. The account's
    // application runtime directory is shared by the panel and native helper.
    if (qgetenv("FLATPAK_ID") == "org.thecrumbs.PrettyPresenter")
        return QDir(qEnvironmentVariable("XDG_RUNTIME_DIR")).filePath(
            QStringLiteral("app/org.thecrumbs.PrettyPresenter/browser.sock"));
#endif
    const QByteArray home = QDir::homePath().toUtf8();
    return QStringLiteral("prettypresenter-browser-") +
           QString::fromLatin1(QCryptographicHash::hash(home, QCryptographicHash::Sha256)
                                   .toHex().left(24));
}

constexpr int maximumMusicMessage = 65536;
