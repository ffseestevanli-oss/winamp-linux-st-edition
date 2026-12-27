// phone_sync.h — compares music folders on the PC with the songs on a phone
//
// The PC decides: a synced folder on the phone ends up like the one on the PC.
// Songs that Winamp has never matched with a song on the PC are the exception.
// They stay on the phone unless the person ticks them.
#pragma once

#include <QHash>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>
#include <atomic>

// A folder on the PC that can be kept on the phone, as Music/<its name>.
struct SyncFolder {
    enum State {
        Ready,
        Missing,     // the folder is gone, or empty where it used to have songs
        Unreadable,  // part of it cannot be read, so some songs would look deleted
    };
    struct Song {
        qint64 size = 0;
        qint64 modifiedMs = 0;
    };

    QString path;
    bool on = false;
    State state = Ready;
    QHash<QString, Song> songs; // path below the folder
    qint64 bytes = 0;

    QString name() const;
};
Q_DECLARE_METATYPE(SyncFolder)

// What is known about one phone from earlier: the chosen folders, and every song
// that matched one on the PC. A song in here may be deleted when it leaves the PC.
class SyncRecord {
public:
    struct Song {
        qint64 size = 0;       // of the PC's file, when they matched
        qint64 modifiedMs = 0;
    };

    // Returns false if nothing is saved for this phone yet.
    bool load(const QString &file);
    bool save(const QString &file) const;

    bool foldersChosen = false;
    QVector<QPair<QString, bool>> folders; // path, ticked
    QHash<QString, Song> songs;            // by SyncPlan::key()
};

struct SyncSong {
    enum Fate {
        Same,
        Add,
        Update,
        Rename,
        Remove,  // synced before and no longer on the PC, or its folder is not ticked
        Keep,    // only on the phone, and never synced
        Blocked, // its folder on the PC is missing, so it is left alone
    };
    Fate fate = Same;
    QString path;  // below Music, starting with the folder's name
    QString from;  // Rename: its path on the phone now
    qint64 size = 0;
};

struct SyncPlan {
    QVector<SyncSong> songs;  // sorted by path
    QStringList blocked;      // names of ticked folders that are missing or unreadable
    QString twice;            // two ticked folders have this name
    int unclear = 0;          // songs whose names the phone cannot tell apart

    bool possible() const { return blocked.isEmpty() && twice.isEmpty(); }

    // Phones ignore case, accents have two spellings, and some characters
    // turn into "_" on the way. Two paths with one key are the same song.
    static QString key(const QString &path);
};

namespace PhoneSync {

// Reads names, sizes and times. `known` folders had songs on the phone or in the
// record: finding them empty means that a drive is not there.
SyncFolder scan(const QString &path, bool on, bool knownToHaveSongs, const std::atomic<bool> *cancelled = nullptr);

SyncPlan compare(const QVector<SyncFolder> &folders, const QHash<QString, qint64> &phone, const SyncRecord &record);

// Remembers every song that is the same on both. Returns whether there were new ones.
bool remember(const SyncPlan &plan, const QVector<SyncFolder> &folders, SyncRecord *record);

} // namespace PhoneSync
