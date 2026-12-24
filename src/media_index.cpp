// media_index.cpp — the saved media library and the scanner that fills it
#include "media_index.h"
#include "tag_metadata.h"

#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QThread>
#include <algorithm>
#include <thread>
#include <vector>

namespace {

constexpr quint32 kCacheMagic = 0x574C4942; // "WLIB"
constexpr quint32 kCacheVersion = 1;

QDataStream &operator<<(QDataStream &out, const LibraryTrack &t) {
    return out << t.path << t.modifiedMs << t.size << t.title << t.artist
               << t.albumArtist << t.album << t.genre << t.year
               << qint32(t.track) << qint32(t.disc) << t.lengthMs;
}

QDataStream &operator>>(QDataStream &in, LibraryTrack &t) {
    qint32 track = 0, disc = 0;
    in >> t.path >> t.modifiedMs >> t.size >> t.title >> t.artist
       >> t.albumArtist >> t.album >> t.genre >> t.year
       >> track >> disc >> t.lengthMs;
    t.track = track;
    t.disc = disc;
    return in;
}

bool saveCache(const QString &file, const QStringList &folders,
               const QVector<LibraryTrack> &tracks) {
    if (!QDir().mkpath(QFileInfo(file).absolutePath()))
        return false;
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    QDataStream stream(&out);
    stream.setVersion(QDataStream::Qt_5_12);
    stream << kCacheMagic << kCacheVersion << folders << qint32(tracks.size());
    for (const LibraryTrack &track : tracks)
        stream << track;
    return stream.status() == QDataStream::Ok && out.commit();
}

void readFile(LibraryTrack *track) {
    const MediaFacts facts = TagMetadata::readFacts(track->path);
    track->title = facts.tags.title;
    track->artist = facts.tags.artist;
    track->albumArtist = facts.albumArtist;
    track->album = facts.tags.album;
    track->genre = facts.tags.genre;
    track->year = facts.tags.year;
    track->track = facts.tags.track;
    track->disc = facts.disc;
    track->lengthMs = facts.lengthMs;
}

void stampFile(LibraryTrack *track) {
    const QFileInfo info(track->path);
    track->modifiedMs = info.lastModified().toMSecsSinceEpoch();
    track->size = info.size();
}

bool isBelow(const QString &path, const QString &folder) {
    return path.startsWith(folder.endsWith(QLatin1Char('/')) ? folder : folder + QLatin1Char('/'));
}

void sortForLibrary(QVector<LibraryTrack> *tracks) {
    struct Key {
        QString artist, album;
        int index;
    };
    std::vector<Key> keys;
    keys.reserve(tracks->size());
    for (int i = 0; i < tracks->size(); ++i) {
        const LibraryTrack &t = tracks->at(i);
        keys.push_back({(t.albumArtist.isEmpty() ? t.artist : t.albumArtist).toLower(),
                        t.album.toLower(), i});
    }
    const QVector<LibraryTrack> &in = *tracks;
    std::sort(keys.begin(), keys.end(), [&in](const Key &a, const Key &b) {
        if (a.artist != b.artist) return a.artist < b.artist;
        if (a.album != b.album) return a.album < b.album;
        const LibraryTrack &x = in[a.index], &y = in[b.index];
        if (x.disc != y.disc) return x.disc < y.disc;
        if (x.track != y.track) return x.track < y.track;
        return x.path < y.path;
    });
    QVector<LibraryTrack> sorted;
    sorted.reserve(in.size());
    for (const Key &key : keys)
        sorted.append(in[key.index]);
    *tracks = sorted;
}

} // namespace

QString LibraryTrack::displayTitle() const {
    return title.isEmpty() ? QFileInfo(path).completeBaseName() : title;
}

QString LibraryTrack::playlistTitle() const {
    MediaTags tags;
    tags.artist = artist;
    tags.title = title;
    tags.valid = true;
    return TagMetadata::displayTitle(tags, path);
}

QString LibraryTrack::albumKey() const {
    if (album.isEmpty())
        return QString();
    if (!albumArtist.isEmpty())
        return album.toLower() + QLatin1Char('\x1f') + albumArtist.toLower();
    // Without an album artist, two "Greatest Hits" are told apart by folder.
    // "CD 1" and "CD 2" below one folder are still one album.
    static const QRegularExpression discFolder(
        QStringLiteral("/(cd|disc|disk)[ _-]*\\d+$"), QRegularExpression::CaseInsensitiveOption);
    QString folder = path.left(path.lastIndexOf(QLatin1Char('/')));
    folder.remove(discFolder);
    return album.toLower() + QStringLiteral("\x1f/") + folder;
}

QVector<LibraryTrack> scanMedia(const QStringList &paths, const QVector<LibraryTrack> &known,
                                const MediaScanOptions &options) {
    const auto cancelled = [&options] { return options.cancelled && options.cancelled->load(); };

    QStringList filters;
    QStringList suffixes = TagMetadata::audioSuffixes();
    if (options.includeVideo)
        suffixes << "avi" << "mkv" << "mp4" << "m4v" << "webm" << "mov"
                 << "mpg" << "mpeg" << "wmv" << "ogv";
    for (const QString &suffix : suffixes)
        filters << QStringLiteral("*.") + suffix;

    QStringList files;
    for (const QString &path : paths) {
        if (QFileInfo(path).isFile()) {
            files.append(path);
            continue;
        }
        QDirIterator it(path, filters, QDir::Files,
                        options.subfolders ? QDirIterator::Subdirectories | QDirIterator::FollowSymlinks
                                           : QDirIterator::NoIteratorFlags);
        while (it.hasNext()) {
            if (cancelled())
                return {};
            files.append(it.next());
        }
    }
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());

    QHash<QString, int> knownByPath;
    knownByPath.reserve(known.size());
    for (int i = 0; i < known.size(); ++i)
        knownByPath.insert(known[i].path, i);

    const int total = files.size();
    QVector<LibraryTrack> tracks(total);
    LibraryTrack *out = tracks.data(); // detach once, before the threads start
    std::atomic<int> next{0}, done{0};
    const int step = qMax(1, total / 100);
    if (options.progress)
        options.progress(0, total);

    const auto work = [&] {
        for (int i = next++; i < total && !cancelled(); i = next++) {
            LibraryTrack track;
            track.path = files.at(i);
            stampFile(&track);
            const int old = knownByPath.value(track.path, -1);
            if (old >= 0 && known.at(old).modifiedMs == track.modifiedMs
                && known.at(old).size == track.size)
                track = known.at(old);
            else
                readFile(&track);
            out[i] = track;
            const int count = ++done;
            if (options.progress && (count % step == 0 || count == total))
                options.progress(count, total);
        }
    };
    // Reading tags is mostly waiting for the disk, so use more threads than cores.
    const int threadCount = qMin(qBound(4, QThread::idealThreadCount() * 2, 16), total);
    std::vector<std::thread> threads;
    for (int i = 1; i < threadCount; ++i)
        threads.emplace_back(work);
    work();
    for (std::thread &thread : threads)
        thread.join();
    return tracks;
}

MediaIndex::MediaIndex(const QString &cacheFile, QObject *parent)
    : QObject(parent), m_cacheFile(cacheFile), m_folders(defaultFolders()) {}

MediaIndex::~MediaIndex() {
    m_closing->store(true);
    stopScan();
    for (QThread *thread : std::as_const(m_collectThreads)) {
        thread->wait();
        delete thread;
    }
}

QString MediaIndex::defaultCacheFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
        + QStringLiteral("/winamp/library.cache");
}

QStringList MediaIndex::defaultFolders() {
    // Some desktops point the Music folder at the home folder. Scanning all of
    // home is never what someone wants from a first start.
    const QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    if (music.isEmpty() || QDir(music) == QDir::home())
        return {};
    return {QDir::cleanPath(music)};
}

bool MediaIndex::load() {
    QFile file(m_cacheFile);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray data = file.readAll();
    QDataStream in(data);
    in.setVersion(QDataStream::Qt_5_12);
    quint32 magic = 0, version = 0;
    in >> magic >> version;
    if (magic != kCacheMagic || version != kCacheVersion)
        return false;
    QStringList folders;
    qint32 count = 0;
    in >> folders >> count;
    if (in.status() != QDataStream::Ok || count < 0 || count > data.size())
        return false;
    QVector<LibraryTrack> tracks;
    tracks.reserve(count);
    for (int i = 0; i < count; ++i) {
        LibraryTrack track;
        in >> track;
        if (in.status() != QDataStream::Ok)
            return false;
        tracks.append(track);
    }
    m_folders = folders;
    setTracks(tracks);
    return true;
}

void MediaIndex::setFolders(const QStringList &folders) {
    QStringList clean;
    for (const QString &folder : folders)
        clean << QDir::cleanPath(folder);
    clean.removeDuplicates();
    if (clean == m_folders)
        return;
    m_folders = clean;
    stopScan();
    QVector<LibraryTrack> kept;
    for (const LibraryTrack &track : std::as_const(m_tracks))
        if (std::any_of(clean.cbegin(), clean.cend(),
                        [&](const QString &folder) { return isBelow(track.path, folder); }))
            kept.append(track);
    setTracks(kept);
    saveCache(m_cacheFile, m_folders, m_tracks);
    emit foldersChanged();
    rescan();
}

const LibraryTrack *MediaIndex::find(const QString &path) const {
    const auto it = m_byPath.constFind(path);
    return it == m_byPath.constEnd() ? nullptr : &m_tracks.at(it.value());
}

void MediaIndex::setTracks(const QVector<LibraryTrack> &tracks) {
    m_tracks = tracks;
    m_byPath.clear();
    m_byPath.reserve(tracks.size());
    for (int i = 0; i < tracks.size(); ++i)
        m_byPath.insert(tracks[i].path, i);
    emit tracksChanged();
}

void MediaIndex::stopScan() {
    if (!m_scanThread)
        return;
    m_scanCancelled->store(true);
    m_scanThread->wait();
    delete m_scanThread;
    m_scanThread = nullptr;
}

void MediaIndex::rescan(bool rebuild) {
    stopScan();
    const auto cancelled = std::make_shared<std::atomic<bool>>(false);
    m_scanCancelled = cancelled;
    const QStringList folders = m_folders;
    const QVector<LibraryTrack> before = m_tracks;
    const QString cacheFile = m_cacheFile;

    m_scanThread = QThread::create([=] {
        MediaScanOptions options;
        options.cancelled = cancelled.get();
        options.progress = [this, cancelled](int done, int total) {
            QMetaObject::invokeMethod(this, [this, cancelled, done, total] {
                if (!cancelled->load())
                    emit scanProgress(done, total);
            }, Qt::QueuedConnection);
        };
        QStringList present;
        QVector<LibraryTrack> away;
        for (const QString &folder : folders) {
            if (QFileInfo(folder).isDir()) {
                present << folder;
                continue;
            }
            // An unplugged drive must not empty the library.
            for (const LibraryTrack &track : before)
                if (isBelow(track.path, folder))
                    away.append(track);
        }
        QVector<LibraryTrack> after =
            scanMedia(present, rebuild ? QVector<LibraryTrack>() : before, options);
        after += away;
        sortForLibrary(&after);
        if (cancelled->load())
            return;
        const bool changed = after.size() != before.size()
            || !std::equal(after.cbegin(), after.cend(), before.cbegin(),
                           [](const LibraryTrack &a, const LibraryTrack &b) {
                               return a.path == b.path && a.modifiedMs == b.modifiedMs
                                   && a.size == b.size;
                           });
        if (changed || rebuild || !QFile::exists(cacheFile))
            saveCache(cacheFile, folders, after);
        QMetaObject::invokeMethod(this, [this, cancelled, after, changed, rebuild] {
            if (cancelled->load())
                return;
            stopScan();
            if (changed || rebuild)
                setTracks(after);
            emit scanFinished();
        }, Qt::QueuedConnection);
    });
    m_scanThread->start();
}

void MediaIndex::refreshFile(const QString &path) {
    const int index = m_byPath.value(path, -1);
    if (index < 0)
        return;
    QVector<LibraryTrack> tracks = m_tracks;
    stampFile(&tracks[index]);
    readFile(&tracks[index]);
    sortForLibrary(&tracks);
    const bool scanning = isScanning();
    stopScan();
    setTracks(tracks);
    saveCache(m_cacheFile, m_folders, m_tracks);
    if (scanning)
        rescan();
}

void MediaIndex::collect(const QStringList &paths,
                         std::function<void(const QVector<LibraryTrack> &)> done) {
    const QVector<LibraryTrack> known = m_tracks;
    const auto closing = m_closing;
    QThread *thread = QThread::create([=] {
        MediaScanOptions options;
        options.includeVideo = true;
        options.cancelled = closing.get();
        const QVector<LibraryTrack> found = scanMedia(paths, known, options);
        QMetaObject::invokeMethod(this, [closing, found, done] {
            if (!closing->load())
                done(found);
        }, Qt::QueuedConnection);
    });
    m_collectThreads.append(thread);
    connect(thread, &QThread::finished, this, [this, thread] {
        m_collectThreads.removeAll(thread);
        thread->deleteLater();
    });
    thread->start();
}
