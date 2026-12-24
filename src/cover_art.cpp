// cover_art.cpp — finds album covers and loads them in the background
#include "cover_art.h"
#include "tag_metadata.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QRegularExpression>
#include <QRunnable>
#include <functional>
#include <memory>

#include <aifffile.h>
#include <asffile.h>
#include <asfpicture.h>
#include <attachedpictureframe.h>
#include <fileref.h>
#include <flacfile.h>
#include <flacpicture.h>
#include <id3v2tag.h>
#include <mp4coverart.h>
#include <mp4file.h>
#include <mp4tag.h>
#include <mpegfile.h>
#include <wavfile.h>
#include <xiphcomment.h>

namespace {

constexpr int CoverPixels = 256;
constexpr int CacheKilobytes = 64 * 1024;
constexpr int MaxWaiting = 200;
constexpr int MaxRunning = 3;
constexpr int FilesToTry = 3;

QByteArray bytes(const TagLib::ByteVector &data) {
    return QByteArray(data.data(), static_cast<int>(data.size()));
}

QByteArray fromId3v2(const TagLib::ID3v2::Tag *tag) {
    if (!tag)
        return {};
    QByteArray first;
    for (const auto *frame : tag->frameList("APIC")) {
        const auto *picture = dynamic_cast<const TagLib::ID3v2::AttachedPictureFrame *>(frame);
        if (!picture || picture->picture().isEmpty())
            continue;
        if (picture->type() == TagLib::ID3v2::AttachedPictureFrame::FrontCover)
            return bytes(picture->picture());
        if (first.isEmpty())
            first = bytes(picture->picture());
    }
    return first;
}

QByteArray fromFlacPictures(const TagLib::List<TagLib::FLAC::Picture *> &pictures) {
    QByteArray first;
    for (const auto *picture : pictures) {
        if (picture->data().isEmpty())
            continue;
        if (picture->type() == TagLib::FLAC::Picture::FrontCover)
            return bytes(picture->data());
        if (first.isEmpty())
            first = bytes(picture->data());
    }
    return first;
}

QByteArray fromMp4(const TagLib::MP4::Tag *tag) {
    if (!tag || !tag->contains("covr"))
        return {};
    const TagLib::MP4::CoverArtList covers = tag->item("covr").toCoverArtList();
    return covers.isEmpty() ? QByteArray() : bytes(covers.front().data());
}

QByteArray fromAsf(const TagLib::ASF::Tag *tag) {
    if (!tag)
        return {};
    QByteArray first;
    for (const auto &attribute : tag->attribute("WM/Picture")) {
        const TagLib::ASF::Picture picture = attribute.toPicture();
        if (!picture.isValid() || picture.picture().isEmpty())
            continue;
        if (picture.type() == TagLib::ASF::Picture::FrontCover)
            return bytes(picture.picture());
        if (first.isEmpty())
            first = bytes(picture.picture());
    }
    return first;
}

QString pictureIn(const QDir &dir) {
    static const QStringList names = {"cover", "folder", "front", "album", "albumart"};
    int best = names.size();
    QString found;
    const QFileInfoList files = dir.entryInfoList(
        {"*.jpg", "*.jpeg", "*.png", "*.gif", "*.bmp", "*.webp"}, QDir::Files, QDir::Name);
    for (const QFileInfo &file : files) {
        const int rank = names.indexOf(file.completeBaseName().toLower());
        if (rank >= 0 && rank < best) {
            best = rank;
            found = file.absoluteFilePath();
        }
    }
    return found;
}

// JPEG can be decoded at a smaller size, which is much faster for big scans.
QImage readSquare(QIODevice *device, int size) {
    QImageReader reader(device);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    const QSize full = reader.size();
    if (full.isValid() && qMin(full.width(), full.height()) > size)
        reader.setScaledSize(full.scaled(size, size, Qt::KeepAspectRatioByExpanding));
    QImage image = reader.read();
    if (image.isNull())
        return {};
    const int side = qMin(image.width(), image.height());
    image = image.copy((image.width() - side) / 2, (image.height() - side) / 2, side, side);
    if (side > size)
        image = image.scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    return image;
}

class Job : public QRunnable {
public:
    explicit Job(std::function<void()> work) : m_work(std::move(work)) {}
    void run() override { m_work(); }

private:
    std::function<void()> m_work;
};

} // namespace

QByteArray CoverArt::embeddedPicture(const QString &filePath) {
    if (!TagMetadata::canTagFile(filePath) || TagMetadata::isVideoContainer(filePath))
        return {};
    const QByteArray name = QFile::encodeName(filePath);
    const TagLib::FileRef ref(name.constData(), false);
    if (ref.isNull())
        return {};
    TagLib::File *file = ref.file();
    if (auto *mpeg = dynamic_cast<TagLib::MPEG::File *>(file))
        return fromId3v2(mpeg->ID3v2Tag());
    if (auto *flac = dynamic_cast<TagLib::FLAC::File *>(file)) {
        const QByteArray picture = fromFlacPictures(flac->pictureList());
        return picture.isEmpty() ? fromId3v2(flac->ID3v2Tag()) : picture;
    }
    if (auto *mp4 = dynamic_cast<TagLib::MP4::File *>(file))
        return fromMp4(mp4->tag());
    if (auto *asf = dynamic_cast<TagLib::ASF::File *>(file))
        return fromAsf(asf->tag());
    if (auto *wav = dynamic_cast<TagLib::RIFF::WAV::File *>(file))
        return fromId3v2(wav->ID3v2Tag());
    if (auto *aiff = dynamic_cast<TagLib::RIFF::AIFF::File *>(file))
        return fromId3v2(aiff->tag());
    // Ogg Vorbis, Opus, Speex and Ogg FLAC
    if (auto *xiph = dynamic_cast<TagLib::Ogg::XiphComment *>(ref.tag()))
        return fromFlacPictures(xiph->pictureList());
    return {};
}

QString CoverArt::folderPicture(const QString &filePath) {
    QDir dir = QFileInfo(filePath).absoluteDir();
    const QString found = pictureIn(dir);
    static const QRegularExpression discFolder(
        QStringLiteral("^(cd|disc|disk)[ _-]*\\d+$"), QRegularExpression::CaseInsensitiveOption);
    if (!found.isEmpty() || !discFolder.match(dir.dirName()).hasMatch() || !dir.cdUp())
        return found;
    return pictureIn(dir);
}

QImage CoverArt::load(const QStringList &filePaths, int size) {
    for (const QString &path : filePaths) {
        QByteArray data = embeddedPicture(path);
        if (data.isEmpty())
            continue;
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        const QImage image = readSquare(&buffer, size);
        if (!image.isNull())
            return image;
    }
    for (const QString &path : filePaths) {
        const QString picture = folderPicture(path);
        if (picture.isEmpty())
            continue;
        QFile file(picture);
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QImage image = readSquare(&file, size);
        if (!image.isNull())
            return image;
    }
    return {};
}

CoverLoader::CoverLoader(QObject *parent) : QObject(parent), m_covers(CacheKilobytes) {
    m_pool.setMaxThreadCount(MaxRunning);
}

CoverLoader::~CoverLoader() {
    // Jobs post their result to this object, so none may outlive it.
    m_pool.waitForDone();
}

QPixmap CoverLoader::cover(const QString &key, const QStringList &filePaths) {
    if (const QPixmap *known = m_covers.object(key))
        return *known;
    if (key.isEmpty() || filePaths.isEmpty() || m_missing.contains(key)
        || m_requested.contains(key))
        return {};
    m_requested.insert(key);
    m_waiting.append({key, filePaths.mid(0, FilesToTry)});
    // Scrolled past long ago. Painting the album again asks for it again.
    if (m_waiting.size() > MaxWaiting)
        m_requested.remove(m_waiting.takeFirst().key);
    startNext();
    return {};
}

void CoverLoader::clear() {
    ++m_generation;
    m_waiting.clear();
    m_requested.clear();
    m_missing.clear();
    m_covers.clear();
    emit cleared();
}

void CoverLoader::startNext() {
    while (m_running < MaxRunning && !m_waiting.isEmpty()) {
        const Request request = m_waiting.takeLast();
        ++m_running;
        m_pool.start(new Job([this, request, generation = m_generation] {
            const QImage image = CoverArt::load(request.filePaths, CoverPixels);
            QMetaObject::invokeMethod(this, [this, key = request.key, image, generation] {
                finished(key, image, generation);
            }, Qt::QueuedConnection);
        }));
    }
}

void CoverLoader::finished(const QString &key, const QImage &image, int generation) {
    --m_running;
    if (generation == m_generation) {
        m_requested.remove(key);
        if (image.isNull()) {
            m_missing.insert(key);
        } else {
            m_covers.insert(key, new QPixmap(QPixmap::fromImage(image)),
                            qMax(1, image.width() * image.height() * 4 / 1024));
            emit coverReady(key);
        }
    }
    startNext();
}
