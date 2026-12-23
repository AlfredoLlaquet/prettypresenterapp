#pragma once

#include <QCryptographicHash>
#include <QDir>
#include <QString>

inline QString musicChannel()
{
    const QByteArray home = QDir::homePath().toUtf8();
    return QStringLiteral("prettymusicpresenter-browser-") +
           QString::fromLatin1(QCryptographicHash::hash(home, QCryptographicHash::Sha256)
                                   .toHex().left(24));
}

constexpr int maximumMusicMessage = 65536;
