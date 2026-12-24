// skin_list.h — the skins that can be chosen, and installing new ones
#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>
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

// Modern skins first, each kind sorted by name. "Winamp Default" leads the classic ones.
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
    std::sort(modern.begin(), modern.end(), byName);
    std::sort(classic.begin(), classic.end(), byName);
    const QString standard = defaultClassicSkinDir();
    if (!standard.isEmpty()) classic.prepend({"Winamp Default", standard, false});
    return modern + classic;
}

// Index of the skin in use. An unknown or missing one means the default skin is showing.
static inline int activeSkinIndex(const QVector<SkinEntry> &skins, QString saved) {
    if (saved == "builtin:Steventechno-Bento") saved = "builtin:Steventechno-Glossy-Retro";
    int standard = -1;
    for (int i = 0; i < skins.size(); ++i) {
        if (skins[i].path == saved) return i;
        if (standard < 0 && !skins[i].modern) standard = i;
    }
    return standard;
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
