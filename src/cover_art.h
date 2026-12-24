// cover_art.h — finds album covers and loads them in the background
#pragma once

#include <QByteArray>
#include <QCache>
#include <QImage>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QStringList>
#include <QThreadPool>
#include <QVector>

namespace CoverArt {

// The picture stored in the file's tags, the front cover if it is marked.
QByteArray embeddedPicture(const QString &filePath);

// cover.jpg, folder.jpg and similar next to the file. For a "CD 1" folder the
// album folder above it is searched as well. Empty when there is none.
QString folderPicture(const QString &filePath);

// First cover found for the files, cropped to a square of at most `size`
// pixels. Null when there is none. Safe to call from any thread.
QImage load(const QStringList &filePaths, int size);

} // namespace CoverArt

// Covers for the views. Only what is asked for is read, newest request first,
// so the album on screen loads before one that was scrolled past.
class CoverLoader : public QObject {
    Q_OBJECT
public:
    explicit CoverLoader(QObject *parent = nullptr);
    ~CoverLoader() override;

    // Returns the cover if it is in memory. Otherwise returns a null pixmap,
    // starts loading it and emits coverReady() if the album has one.
    QPixmap cover(const QString &key, const QStringList &filePaths);
    // Forgets everything, so that changed pictures are read again.
    void clear();

signals:
    void coverReady(const QString &key);
    void cleared();

private:
    struct Request {
        QString key;
        QStringList filePaths;
    };

    void startNext();
    void finished(const QString &key, const QImage &image, int generation);

    QThreadPool m_pool;
    QVector<Request> m_waiting;
    QSet<QString> m_requested; // waiting or being read
    QSet<QString> m_missing;   // albums without a cover
    QCache<QString, QPixmap> m_covers;
    int m_running = 0;
    int m_generation = 0;
};
