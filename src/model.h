#pragma once

#include <QString>
#include <QDateTime>
#include <QMetaType>

struct Track {
    QString source, title, artist, album, artUrl, id;
    qint64 durationMs = 0, positionMs = -1;
    bool playing = false;
    bool valid() const { return !title.trimmed().isEmpty(); }
};
Q_DECLARE_METATYPE(Track)

struct Info {
    QString genre, year, country, biography, formed, related, photoUrl;
    QString albumYear, coverUrl;

    // Keep the two original years separate for edits, lookups and synchronization.
    QString displayYear() const { return year.isEmpty() ? albumYear : year; }
    QString displayAlbumYear() const { return albumYear.isEmpty() ? year : albumYear; }
};
Q_DECLARE_METATYPE(Info)

struct Stats {
    qint64 plays = 0, artistMs = 0;
    QDateTime first, previous;
};
