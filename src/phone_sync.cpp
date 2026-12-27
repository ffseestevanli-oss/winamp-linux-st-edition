// phone_sync.cpp — compares music folders on the PC with the songs on a phone
#include "phone_sync.h"
#include "phone.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSaveFile>
#include <QSet>
#include <algorithm>

namespace {

QString parentOf(const QString &path) { return path.left(qMax(0, path.lastIndexOf(QLatin1Char('/')))); }
QString nameOf(const QString &path) { return path.mid(path.lastIndexOf(QLatin1Char('/')) + 1); }
QString topOf(const QString &path) { return path.left(qMax(0, path.indexOf(QLatin1Char('/')))); }

// Everything below one folder: key below it, and size
using Contents = QMap<QString, qint64>;

// The contents of each folder above these songs, by the folder's key
QHash<QString, Contents> foldersAbove(const QHash<QString, qint64> &songs) {
    QHash<QString, Contents> folders;
    for (auto it = songs.cbegin(); it != songs.cend(); ++it) {
        for (QString folder = parentOf(it.key()); !folder.isEmpty(); folder = parentOf(folder))
            folders[folder].insert(it.key().mid(folder.size() + 1), it.value());
    }
    return folders;
}

bool scanInto(const QDir &dir, const QString &below, SyncFolder *folder, int depth, const std::atomic<bool> *cancelled) {
    if (!dir.isReadable() || (cancelled && cancelled->load())) return false;
    for (const QFileInfo &entry : dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString path = below + entry.fileName();
        if (entry.isDir()) {
            // A link to a folder could lead in a circle.
            if (entry.isSymLink() || depth >= 32) continue;
            if (!scanInto(QDir(entry.filePath()), path + QLatin1Char('/'), folder, depth + 1, cancelled)) return false;
        } else if (Phone::isSong(entry.fileName())) {
            folder->songs.insert(path, {entry.size(), entry.lastModified().toMSecsSinceEpoch()});
            folder->bytes += entry.size();
        }
    }
    return true;
}

} // namespace

QString SyncFolder::name() const {
    return QDir(path).dirName();
}

QString SyncPlan::key(const QString &path) {
    QString key = path.normalized(QString::NormalizationForm_C).toCaseFolded();
    for (QChar &c : key) {
        if (c.unicode() < 0x20 || QStringLiteral("\\:*?\"<>|").contains(c)) c = QLatin1Char('_');
    }
    return key;
}

SyncFolder PhoneSync::scan(const QString &path, bool on, bool knownToHaveSongs, const std::atomic<bool> *cancelled) {
    SyncFolder folder;
    folder.path = path;
    folder.on = on;
    if (!QFileInfo(path).isDir()) {
        folder.state = SyncFolder::Missing;
        return folder;
    }
    if (!scanInto(QDir(path), QString(), &folder, 0, cancelled)) folder.state = SyncFolder::Unreadable;
    // The folder where a drive is mounted stays behind, empty, when the drive goes.
    else if (folder.songs.isEmpty() && knownToHaveSongs) folder.state = SyncFolder::Missing;
    return folder;
}

SyncPlan PhoneSync::compare(const QVector<SyncFolder> &folders, const QHash<QString, qint64> &phone, const SyncRecord &record) {
    SyncPlan plan;
    QHash<QString, QString> onPhone; // key, and the path as the phone spells it
    for (auto it = phone.cbegin(); it != phone.cend(); ++it) onPhone.insert(SyncPlan::key(it.key()), it.key());

    QSet<QString> listed, blocked, chosen, seen;
    QHash<QString, QString> added; // key, and the PC's path
    QHash<QString, qint64> addedSizes;
    for (const SyncFolder &folder : folders) {
        const QString name = SyncPlan::key(folder.name());
        listed.insert(name);
        if (!folder.on) continue;
        if (chosen.contains(name)) plan.twice = folder.name();
        chosen.insert(name);
        if (folder.state != SyncFolder::Ready) {
            blocked.insert(name);
            plan.blocked << folder.name();
            continue;
        }
        for (auto it = folder.songs.cbegin(); it != folder.songs.cend(); ++it) {
            const QString path = folder.name() + QLatin1Char('/') + it.key();
            const QString key = SyncPlan::key(path);
            if (seen.contains(key)) {
                ++plan.unclear;
                continue;
            }
            seen.insert(key);
            const auto there = onPhone.constFind(key);
            if (there == onPhone.cend()) {
                added.insert(key, path);
                addedSizes.insert(key, it->size);
                continue;
            }
            // Editing tags often leaves the size alone, but not the time.
            const auto known = record.songs.constFind(key);
            const bool edited = known != record.songs.cend()
                && (known->size != it->size || known->modifiedMs != it->modifiedMs);
            const bool same = phone.value(*there) == it->size && !edited;
            plan.songs.append({same ? SyncSong::Same : SyncSong::Update, path, {}, it->size});
        }
    }

    QHash<QString, qint64> extra; // songs on the phone that the PC does not have there
    for (auto it = onPhone.cbegin(); it != onPhone.cend(); ++it) {
        if (seen.contains(it.key())) continue;
        const qint64 size = phone.value(it.value());
        if (blocked.contains(topOf(it.key()))) plan.songs.append({SyncSong::Blocked, it.value(), {}, size});
        else extra.insert(it.key(), size);
    }

    const auto rename = [&](const QString &from, const QString &to) {
        plan.songs.append({SyncSong::Rename, added.take(to), onPhone.value(from), addedSizes.take(to)});
        extra.remove(from);
    };
    // A folder was renamed if all its songs left and the same songs appeared in
    // one new folder beside it. The outermost folder comes first.
    {
        const QHash<QString, Contents> gone = foldersAbove(extra), fresh = foldersAbove(addedSizes);
        QHash<QString, int> phoneCount;
        for (auto it = onPhone.cbegin(); it != onPhone.cend(); ++it) {
            for (QString folder = parentOf(it.key()); !folder.isEmpty(); folder = parentOf(folder)) ++phoneCount[folder];
        }
        QMultiHash<QString, QString> beside; // parent, and the new folders in it
        for (auto it = fresh.cbegin(); it != fresh.cend(); ++it) {
            if (!phoneCount.contains(it.key())) beside.insert(parentOf(it.key()), it.key());
        }
        QStringList names = gone.keys();
        std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) {
            const auto depth = a.count(QLatin1Char('/')), other = b.count(QLatin1Char('/'));
            return depth != other ? depth < other : a < b;
        });
        QSet<QString> taken;
        for (const QString &from : std::as_const(names)) {
            const Contents songs = gone.value(from);
            if (phoneCount.value(from) != songs.size()) continue; // part of it stays
            if (!extra.contains(from + QLatin1Char('/') + songs.firstKey())) continue; // went with a folder above
            QStringList matches;
            for (const QString &to : beside.values(parentOf(from))) {
                if (!taken.contains(to) && fresh.value(to) == songs) matches << to;
            }
            if (matches.size() != 1) continue;
            taken.insert(matches.first());
            for (auto it = songs.cbegin(); it != songs.cend(); ++it)
                rename(from + QLatin1Char('/') + it.key(), matches.first() + QLatin1Char('/') + it.key());
        }
    }
    // A single song was renamed if one of the same size left and one appeared in
    // the same folder. Only for synced songs: another could be a different song.
    {
        const auto place = [](const QString &key, qint64 size) { return parentOf(key) + QLatin1Char('\n') + QString::number(size); };
        QHash<QString, QStringList> gone, fresh;
        for (auto it = extra.cbegin(); it != extra.cend(); ++it) {
            if (record.songs.contains(it.key())) gone[place(it.key(), it.value())] << it.key();
        }
        for (auto it = addedSizes.cbegin(); it != addedSizes.cend(); ++it) fresh[place(it.key(), it.value())] << it.key();
        for (auto it = gone.cbegin(); it != gone.cend(); ++it) {
            const QStringList to = fresh.value(it.key());
            if (it->size() == 1 && to.size() == 1) rename(it->first(), to.first());
        }
    }

    for (auto it = added.cbegin(); it != added.cend(); ++it)
        plan.songs.append({SyncSong::Add, it.value(), {}, addedSizes.value(it.key())});
    for (auto it = extra.cbegin(); it != extra.cend(); ++it) {
        // A folder that has left the list was not unticked, so its songs stay.
        const bool synced = record.songs.contains(it.key()) && listed.contains(topOf(it.key()));
        plan.songs.append({synced ? SyncSong::Remove : SyncSong::Keep, onPhone.value(it.key()), {}, it.value()});
    }
    std::sort(plan.songs.begin(), plan.songs.end(), [](const SyncSong &a, const SyncSong &b) {
        const int order = QString::compare(a.path, b.path, Qt::CaseInsensitive);
        return order ? order < 0 : a.path < b.path;
    });
    return plan;
}

bool PhoneSync::remember(const SyncPlan &plan, const QVector<SyncFolder> &folders, SyncRecord *record) {
    QHash<QString, const SyncFolder *> byName;
    for (const SyncFolder &folder : folders) {
        if (folder.on) byName.insert(folder.name(), &folder);
    }
    bool changed = false;
    for (const SyncSong &song : plan.songs) {
        const QString key = SyncPlan::key(song.path);
        if (song.fate != SyncSong::Same || record->songs.contains(key)) continue;
        const SyncFolder *folder = byName.value(topOf(song.path));
        if (!folder) continue;
        const SyncFolder::Song file = folder->songs.value(song.path.mid(folder->name().size() + 1));
        record->songs.insert(key, {file.size, file.modifiedMs});
        changed = true;
    }
    return changed;
}

bool SyncRecord::load(const QString &file) {
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly)) return false;
    const QJsonObject all = QJsonDocument::fromJson(in.readAll()).object();
    if (all.value(QLatin1String("version")).toInt() != 1) return false;
    folders.clear();
    songs.clear();
    foldersChosen = all.contains(QLatin1String("folders"));
    for (const QJsonValue &value : all.value(QLatin1String("folders")).toArray()) {
        const QJsonObject folder = value.toObject();
        folders.append({folder.value(QLatin1String("path")).toString(), folder.value(QLatin1String("on")).toBool()});
    }
    const QJsonObject saved = all.value(QLatin1String("songs")).toObject();
    for (auto it = saved.begin(); it != saved.end(); ++it) {
        const QJsonArray facts = it.value().toArray();
        songs.insert(it.key(), {qint64(facts.at(0).toDouble()), qint64(facts.at(1).toDouble())});
    }
    return true;
}

bool SyncRecord::save(const QString &file) const {
    QJsonArray list;
    for (const auto &folder : folders)
        list.append(QJsonObject{{QStringLiteral("path"), folder.first}, {QStringLiteral("on"), folder.second}});
    QJsonObject matched;
    for (auto it = songs.cbegin(); it != songs.cend(); ++it)
        matched.insert(it.key(), QJsonArray{double(it->size), double(it->modifiedMs)});
    QJsonObject all{{QStringLiteral("version"), 1}, {QStringLiteral("songs"), matched}};
    if (foldersChosen) all.insert(QStringLiteral("folders"), list);
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile out(file);
    return out.open(QIODevice::WriteOnly) && out.write(QJsonDocument(all).toJson(QJsonDocument::Compact)) > 0 && out.commit();
}
