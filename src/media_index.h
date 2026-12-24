// media_index.h — the saved media library and the scanner that fills it
#pragma once

#include <QHash>
#include <QMetaType>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVector>
#include <atomic>
#include <functional>
#include <memory>

class QThread;

struct LibraryTrack {
    QString path;
    qint64 modifiedMs = 0;
    qint64 size = 0;
    QString title;
    QString artist;
    QString albumArtist;
    QString album;
    QString genre;
    QString year;
    int track = 0;
    int disc = 0;
    qint64 lengthMs = 0;

    // The tag title, or the file name when the file has none.
    QString displayTitle() const;
    // "Artist - Title", the way the playlist editor shows a row.
    QString playlistTitle() const;
    // Tracks with the same key are on the same album.
    QString albumKey() const;
};
Q_DECLARE_METATYPE(LibraryTrack)

struct MediaScanOptions {
    bool includeVideo = false;
    bool subfolders = true;
    // Set from another thread to stop early. The result is then incomplete.
    const std::atomic<bool> *cancelled = nullptr;
    // Called from the scanning threads, about once for every 1% of the files.
    std::function<void(int done, int total)> progress;
};

// Lists the media below each path (a folder or a single file) and reads tags
// and lengths on several threads. A file whose size and time still match its
// entry in `known` is not opened again. The result is sorted by path.
QVector<LibraryTrack> scanMedia(const QStringList &paths,
                                const QVector<LibraryTrack> &known = {},
                                const MediaScanOptions &options = {});

class MediaIndex : public QObject {
    Q_OBJECT
public:
    explicit MediaIndex(const QString &cacheFile, QObject *parent = nullptr);
    ~MediaIndex() override;

    static QString defaultCacheFile();
    static QStringList defaultFolders();

    // Reads the saved library. Returns false when there is none to use.
    bool load();

    QStringList folders() const { return m_folders; }
    void setFolders(const QStringList &folders);

    // Ordered by artist, album, disc and track number.
    const QVector<LibraryTrack> &tracks() const { return m_tracks; }
    const LibraryTrack *find(const QString &path) const;

    bool isScanning() const { return m_scanThread != nullptr; }
    // Checks the folders in the background. `rebuild` reads every file again.
    void rescan(bool rebuild = false);
    // Reads one file again, after its tags were edited in the player.
    void refreshFile(const QString &path);
    // Reads the media below `paths` in the background, then calls `done`.
    void collect(const QStringList &paths,
                 std::function<void(const QVector<LibraryTrack> &)> done);

signals:
    void scanProgress(int done, int total);
    void scanFinished();
    void tracksChanged();
    void foldersChanged();

private:
    void setTracks(const QVector<LibraryTrack> &tracks);
    void stopScan();

    QString m_cacheFile;
    QStringList m_folders;
    QVector<LibraryTrack> m_tracks;
    QHash<QString, int> m_byPath;
    QThread *m_scanThread = nullptr;
    std::shared_ptr<std::atomic<bool>> m_scanCancelled;
    QVector<QThread *> m_collectThreads;
    std::shared_ptr<std::atomic<bool>> m_closing =
        std::make_shared<std::atomic<bool>>(false);
};
