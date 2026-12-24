#include "desktop_entry.h"

#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
const QString kEntryName = QStringLiteral("Winamp - Linux (Steventechno Edition)");

struct Entry {
    QString path, name, program, icon;
    bool hidden = false;
};

QString applicationsDir() { return QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation); }
QString ownPath() { return applicationsDir() + "/winamp.desktop"; }

// The program that starts this player: an AppImage is not on the PATH.
QString currentProgram() {
    const QString image = qEnvironmentVariable("APPIMAGE");
    if (!image.isEmpty()) return image;
    const QString self = QCoreApplication::applicationFilePath();
    const QString onPath = QStandardPaths::findExecutable("winamp");
    const bool same = !onPath.isEmpty() && QFileInfo(onPath).canonicalFilePath() == QFileInfo(self).canonicalFilePath();
    return same ? QStringLiteral("winamp") : self;
}

QString quoted(QString program) {
    program.replace("\\", "\\\\\\\\");
    for (const char *special : {"\"", "`", "$"})
        program.replace(special, QString("\\\\") + special);
    return '"' + program.replace("%", "%%") + '"';
}

// The program of an Exec line, without "env NAME=value" in front
QString programOf(QString exec) {
    exec.replace("\\\\", "\\");
    QStringList words;
    QString word;
    bool inQuotes = false, started = false;
    for (int i = 0; i < exec.size(); ++i) {
        const QChar c = exec[i];
        if (c == '\\' && i + 1 < exec.size()) word += exec[++i];
        else if (c == '"') { inQuotes = !inQuotes; started = true; }
        else if (c == ' ' && !inQuotes) {
            if (started || !word.isEmpty()) words << word;
            word.clear();
            started = false;
        } else {
            if (c == '%' && i + 1 < exec.size() && exec[i + 1] == '%') ++i;
            word += c;
        }
    }
    if (started || !word.isEmpty()) words << word;
    if (!words.isEmpty() && QFileInfo(words.first()).fileName() == "env") {
        words.removeFirst();
        while (!words.isEmpty() && words.first().contains('=')) words.removeFirst();
    }
    return words.value(0);
}

Entry readEntry(const QString &path) {
    Entry entry;
    entry.path = path;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return entry;
    bool inEntry = false;
    const auto lines = file.readAll().split('\n');
    for (const QByteArray &raw : lines) {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.startsWith('[')) inEntry = line == "[Desktop Entry]";
        const int equals = line.indexOf('=');
        if (!inEntry || equals < 0) continue;
        const QString key = line.left(equals).trimmed(), value = line.mid(equals + 1).trimmed();
        if (key == "Name") entry.name = value;
        else if (key == "Exec") entry.program = programOf(value);
        else if (key == "Icon") entry.icon = value;
        else if (key == "NoDisplay" || key == "Hidden") entry.hidden |= value == "true";
    }
    return entry;
}

QString resolved(const QString &program) {
    const QString file = QDir::isAbsolutePath(program) ? program : QStandardPaths::findExecutable(program);
    return QFileInfo(file).canonicalFilePath(); // empty when it is gone
}

bool sameProgram(const QString &a, const QString &b) {
    return a == b || (!resolved(a).isEmpty() && resolved(a) == resolved(b));
}

// Every other visible entry of this edition, the user's own first
QList<Entry> otherEntries() {
    QList<Entry> found;
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
        QDirIterator it(dir, {"*.desktop"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const Entry entry = readEntry(it.next());
            if (entry.path != ownPath() && !entry.hidden && entry.name.startsWith(kEntryName)) found << entry;
        }
    }
    return found;
}

QString entryFor(const QString &program) {
    for (const Entry &entry : otherEntries())
        if (sameProgram(entry.program, program)) return entry.path;
    return {};
}

void installIcon() {
    const QIcon icon = QApplication::windowIcon();
    const QString theme = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/icons/hicolor/";
    for (const int size : {48, 128, 256}) {
        const QString dir = theme + QString("%1x%1/apps").arg(size);
        const QString file = dir + "/winamp.png";
        if (QFile::exists(file) || !QDir().mkpath(dir)) continue;
        icon.pixmap(QSize(size, size), 1.0).toImage()
            .scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(file);
    }
}

bool writeEntry(const QString &program) {
    installIcon();
    QDir().mkpath(applicationsDir());
    QSaveFile file(ownPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    file.write(QString("[Desktop Entry]\n"
                       "Type=Application\n"
                       "Name=%1\n"
                       "GenericName=Media Player\n"
                       "Comment=Winamp Media Player for Linux\n"
                       "Icon=winamp\n").arg(kEntryName).toUtf8());
    file.write("Exec=" + quoted(program).toUtf8() + " %F\n"
               "MimeType=audio/mpeg;audio/mp3;audio/x-mpegurl;audio/x-scpls;audio/flac;audio/ogg;audio/wav;"
               "audio/x-wav;audio/aac;audio/mp4;\n"
               "Categories=AudioVideo;Audio;Player;\n"
               "Terminal=false\n"
               "StartupNotify=true\n"
               "StartupWMClass=winamp\n");
    return file.commit();
}

bool isOurs(const Entry &entry) { return entry.name == kEntryName; }
} // namespace

DesktopEntry::Result DesktopEntry::registerFileTypes() {
    const QString program = currentProgram();
    Result result;
    result.path = entryFor(program);
    if (result.path.isEmpty()) {
        result.path = ownPath();
        result.ok = writeEntry(program);
    } else {
        result.ok = true;
        if (isOurs(readEntry(ownPath()))) QFile::remove(ownPath());
    }
    for (const Entry &entry : otherEntries())
        if (entry.path.startsWith(applicationsDir() + '/') && !sameProgram(entry.program, program))
            result.otherBuilds << entry.path;
    return result;
}

void DesktopEntry::repair() {
    const Entry own = readEntry(ownPath());
    if (!isOurs(own)) return;
    const bool gone = resolved(own.program).isEmpty();
    const QString program = gone ? currentProgram() : own.program;
    if (!entryFor(program).isEmpty()) QFile::remove(ownPath());
    else if (gone || own.icon.isEmpty()) writeEntry(program);
}
