// skin_list.h — the skins that can be chosen, and installing new ones
#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QPixmap>
#include <QSet>
#include <QTemporaryDir>
#include <QVector>
#include "constants.h"

inline constexpr const char *kSkinFileFilter = "Winamp skins (*.wsz *.wal *.zip);;All Files (*)";
inline constexpr const char *kSkinDirKey = "dialogs/skinDir";
inline constexpr const char *kMoreSkinsUrl = "https://skins.webamp.org/";

struct SkinEntry {
    QString name;
    QString path;   // what is saved as the chosen skin
    bool modern = false;
};

static inline QString userSkinsDir() {
    const QString dir = QDir::homePath() + "/.winamp/skins";
    QDir().mkpath(dir);
    return dir;
}

static inline QString defaultClassicSkinDir() {
    QStringList paths = winampSkinAndResourcePaths(QCoreApplication::applicationDirPath());
    for (const QString &path : paths) {
        const QDir dir(path);
        if (!dir.entryList({"*.bmp", "*.BMP"}, QDir::Files).isEmpty()) return dir.absolutePath();
    }
    return QString();
}

// Modern skins first, each kind sorted by name. The four Steventechno skins lead
// the modern ones in an order of their own, and Winamp Classic the classic ones.
static inline QVector<SkinEntry> availableSkins() {
    QVector<SkinEntry> modern, classic;
    QSet<QString> seen;
    for (const QString &root : builtinSkinRoots()) {
        const QDir dir(root);
        for (const QString &folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (seen.contains(folder) || !isModernSkinDir(dir.absoluteFilePath(folder))) continue;
            seen.insert(folder);
            modern.append({QString(folder).replace('-', ' '), "builtin:" + folder, true});
        }
    }
    const QDir user(userSkinsDir());
    for (const QString &folder : user.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString path = user.absoluteFilePath(folder);
        if (isModernSkinDir(path)) {
            if (!seen.contains(folder)) modern.append({folder, path, true});
        } else if (folder.compare("default", Qt::CaseInsensitive) != 0) {
            classic.append({folder, path, false});
        }
    }
    for (const QFileInfo &file : user.entryInfoList({"*.wsz", "*.zip", "*.wal"}, QDir::Files)) {
        const bool wal = file.suffix().compare("wal", Qt::CaseInsensitive) == 0;
        (wal ? modern : classic).append({file.completeBaseName(), file.absoluteFilePath(), wal});
    }
    const auto byName = [](const SkinEntry &a, const SkinEntry &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    };
    const auto rank = [](const SkinEntry &skin) {
        static const QStringList ours = {"builtin:Steventechno-Party", "builtin:Steventechno-Sober",
                                         "builtin:Steventechno-Retro-Party", "builtin:Steventechno-Retro-Sober"};
        const int place = ours.indexOf(skin.path);
        return place < 0 ? int(ours.size()) : place;
    };
    std::sort(modern.begin(), modern.end(), [&](const SkinEntry &a, const SkinEntry &b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : byName(a, b);
    });
    std::sort(classic.begin(), classic.end(), byName);
    const QString standard = defaultClassicSkinDir();
    if (!standard.isEmpty()) classic.prepend({"Winamp Classic", standard, false});
    return modern + classic;
}

// Index of the skin in use. An unknown or missing one means the default skin is showing.
static inline int activeSkinIndex(const QVector<SkinEntry> &skins, QString saved) {
    saved = currentSkinPath(saved);
    int standard = -1;
    for (int i = 0; i < skins.size(); ++i) {
        if (skins[i].path == saved) return i;
        if (standard < 0 && !skins[i].modern) standard = i;
    }
    return standard;
}

// A picture from the first of these folders that has it, in upper or lower case
static inline QPixmap skinImage(const QStringList &dirs, const QString &name) {
    for (const QString &path : dirs) {
        const QDir dir(path);
        for (const QString &file : dir.entryList(QDir::Files))
            if (file.compare(name, Qt::CaseInsensitive) == 0) return QPixmap(dir.absoluteFilePath(file));
    }
    return QPixmap();
}

// The main window of a classic skin, put together from its bitmaps. Those it
// lacks come from the default skin, as in the player.
static inline QPixmap classicSkinPicture(const QString &skin) {
    const QStringList dirs = QStringList(skin) + winampSkinAndResourcePaths(QCoreApplication::applicationDirPath());
    QPixmap window = skinImage(dirs, "main.bmp");
    if (window.isNull()) return window;
    QPainter p(&window);
    p.drawPixmap(QPoint(0, 0), skinImage(dirs, "titlebar.bmp"), QRect(27, 0, 275, 14));
    const QPixmap seek = skinImage(dirs, "posbar.bmp");
    p.drawPixmap(QPoint(16, 72), seek, QRect(0, 0, 248, 10));
    p.drawPixmap(QPoint(16, 72), seek, QRect(248, 0, 29, 10));
    p.drawPixmap(QPoint(107, 57), skinImage(dirs, "volume.bmp"), QRect(0, 270, 68, 13));
    p.drawPixmap(QPoint(177, 57), skinImage(dirs, "balance.bmp"), QRect(9, 0, 38, 13));
    const QPixmap buttons = skinImage(dirs, "cbuttons.bmp");
    p.drawPixmap(QPoint(16, 88), buttons, QRect(0, 0, 114, 18));
    p.drawPixmap(QPoint(136, 89), buttons, QRect(114, 0, 22, 16));
    const QPixmap toggles = skinImage(dirs, "shufrep.bmp");
    p.drawPixmap(QPoint(164, 89), toggles, QRect(28, 0, 47, 15));
    p.drawPixmap(QPoint(210, 89), toggles, QRect(0, 0, 28, 15));
    p.drawPixmap(QPoint(219, 58), toggles, QRect(0, 61, 23, 12));
    p.drawPixmap(QPoint(242, 58), toggles, QRect(23, 61, 23, 12));
    return window;
}

// Adds a .wsz, .wal or .zip to the user's skins. A .zip may hold several skin
// folders. Skins that are already there are never replaced. Returns the saved
// path of the first new skin, or an empty string with *error set.
static inline QString installSkin(const QString &source, QString *error) {
    const QFileInfo info(source);
    const QDir skins(userSkinsDir());
    if (info.suffix().compare("zip", Qt::CaseInsensitive) != 0) {
        const QString target = skins.absoluteFilePath(info.fileName());
        if (QFile::exists(target)) *error = info.fileName() + " is already installed.";
        else if (QFile::copy(source, target)) return target;
        else *error = "Could not copy " + info.fileName() + " to " + skins.absolutePath() + ".";
        return QString();
    }
    QFile file(source);
    if (file.size() > kSkinMaxArchiveBytes || !file.open(QIODevice::ReadOnly)) {
        *error = "Could not read " + info.fileName() + ".";
        return QString();
    }
    // Beside the skins folder, so that the unpacked folders can simply be moved
    QTemporaryDir unpacked(QDir::homePath() + "/.winamp/install-XXXXXX");
    QString zipError;
    if (!unpacked.isValid() || !extractZipBlob(file.readAll(), unpacked.path(), &zipError)) {
        *error = "Could not unpack " + info.fileName() + ". " + zipError;
        return QString();
    }
    QStringList found;
    if (directoryHasSkinMarker(unpacked.path())) {
        const QString target = skins.absoluteFilePath(info.fileName());
        if (QFile::exists(target)) *error = info.fileName() + " is already installed.";
        else if (QFile::copy(source, target)) return target;
        else *error = "Could not copy " + info.fileName() + " to " + skins.absolutePath() + ".";
        return QString();
    }
    const QDir top(unpacked.path());
    for (const QFileInfo &sub : top.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (directoryHasSkinMarker(sub.absoluteFilePath())) found << sub.absoluteFilePath();
    }
    if (found.isEmpty()) {
        const QString deeper = findSkinRoot(unpacked.path());
        if (!deeper.isEmpty()) found << deeper;
    }
    if (found.isEmpty()) {
        *error = "There is no skin in " + info.fileName() + ".";
        return QString();
    }
    QString first;
    QStringList present;
    for (const QString &dir : found) {
        const QString name = QFileInfo(dir).fileName();
        const QString target = skins.absoluteFilePath(name);
        if (QFile::exists(target)) present << name;
        else if (QDir().rename(dir, target) && first.isEmpty()) first = target;
    }
    if (first.isEmpty())
        *error = present.isEmpty() ? "Could not write to " + skins.absolutePath() + "."
                                   : present.join(", ") + (present.size() > 1 ? " are" : " is") + " already installed.";
    return first;
}
