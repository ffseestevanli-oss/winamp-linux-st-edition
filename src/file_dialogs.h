// file_dialogs.h — file pickers that reopen where the user left off
#pragma once

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>
#include "constants.h"

// Settings keys. Media and playlists are often kept in different folders.
inline constexpr const char *kMediaDirKey = "dialogs/mediaDir";
inline constexpr const char *kPlaylistDirKey = "dialogs/playlistDir";

// The last folder used for this key, else Music, else home.
static inline QString waLastDir(const char *key) {
    QSettings settings(configPath(), QSettings::IniFormat);
    const QString saved = settings.value(QLatin1String(key)).toString();
    if (!saved.isEmpty() && QDir(saved).exists())
        return saved;
    const QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    return !music.isEmpty() && QDir(music).exists() ? music : QDir::homePath();
}

static inline void waRememberDir(const char *key, const QString &dir) {
    if (dir.isEmpty())
        return;
    QSettings settings(configPath(), QSettings::IniFormat);
    settings.setValue(QLatin1String(key), dir);
}

static inline QString waOpenFileName(QWidget *parent, const QString &title, const QString &filter,
                                     const char *key = kMediaDirKey) {
    const QString file = QFileDialog::getOpenFileName(parent, title, waLastDir(key), filter);
    if (!file.isEmpty())
        waRememberDir(key, QFileInfo(file).absolutePath());
    return file;
}

static inline QStringList waOpenFileNames(QWidget *parent, const QString &title, const QString &filter,
                                          const char *key = kMediaDirKey) {
    const QStringList files = QFileDialog::getOpenFileNames(parent, title, waLastDir(key), filter);
    if (!files.isEmpty())
        waRememberDir(key, QFileInfo(files.first()).absolutePath());
    return files;
}

static inline QString waOpenDirectory(QWidget *parent, const QString &title,
                                      const char *key = kMediaDirKey) {
    const QString dir = QFileDialog::getExistingDirectory(parent, title, waLastDir(key));
    waRememberDir(key, dir);
    return dir;
}

static inline QString waSaveFileName(QWidget *parent, const QString &title, const QString &filter,
                                     const char *key = kPlaylistDirKey) {
    const QString file = QFileDialog::getSaveFileName(parent, title, waLastDir(key), filter);
    if (!file.isEmpty())
        waRememberDir(key, QFileInfo(file).absolutePath());
    return file;
}
