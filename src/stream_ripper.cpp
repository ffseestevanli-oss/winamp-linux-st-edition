// stream_ripper.cpp — saves an internet radio station as it is sent, without re-encoding
#include "stream_ripper.h"
#include "constants.h"
#include "stream_address.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QRunnable>
#include <QSslSocket>
#include <QtEndian>
#include <functional>

namespace {

constexpr int kMaxHops = 5;
constexpr int kMaxHeaders = 32 * 1024;
constexpr int kMaxPlaylist = 64 * 1024;
// Nothing playable in this much data means that it is not MP3 or AAC.
constexpr int kMaxNoise = 256 * 1024;

QString decode(const QByteArray &bytes) {
    const QString text = QString::fromUtf8(bytes);
    return text.contains(QChar::ReplacementCharacter) ? QString::fromLatin1(bytes) : text;
}

class Task : public QRunnable {
public:
    explicit Task(std::function<void()> work) : m_work(std::move(work)) {}
    void run() override { m_work(); }

private:
    std::function<void()> m_work;
};

} // namespace

// ---- StationStream

void StationStream::open(const QUrl &url) {
    m_hops = 0;
    connectTo(url);
}

void StationStream::close() {
    m_silence.stop();
    if (!m_socket) return;
    m_socket->disconnect(this);
    m_socket->abort();
    m_socket->deleteLater();
    m_socket = nullptr;
}

void StationStream::connectTo(const QUrl &url) {
    close();
    m_url = url;
    m_buffer.clear();
    m_title.clear();
    m_inBody = m_playlist = m_chunked = false;
    m_chunkLeft = 0;
    m_interval = m_audioLeft = 0;
    m_titleLeft = -1;

    const bool secure = url.scheme() == QLatin1String("https");
    if (url.host().isEmpty() || (!secure && url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("icy"))) {
        // Not from inside open(), so that callers see every failure the same way
        QTimer::singleShot(0, this, [this] { emit failed("The station's address is not valid"); });
        return;
    }
    m_socket = new QSslSocket(this);
    const auto ask = [this] {
        // The player refuses these addresses too. A pretend directory may have pretend stations.
        // The address is unknown behind a proxy.
        const QHostAddress address = m_socket->peerAddress();
        if (!address.isNull() && isDisallowedStreamAddress(address) && qEnvironmentVariableIsEmpty("WINAMP_RADIO_SERVER")) {
            ended("The station's address is inside your own network");
            return;
        }
        QByteArray path = m_url.path(QUrl::FullyEncoded).toLatin1();
        if (path.isEmpty()) path = "/";
        if (m_url.hasQuery()) path += '?' + m_url.query(QUrl::FullyEncoded).toLatin1();
        QByteArray host = m_url.host(QUrl::FullyEncoded).toLatin1();
        if (host.contains(':')) host = '[' + host + ']';
        if (m_url.port() > 0) host += ':' + QByteArray::number(m_url.port());
        QByteArray request = "GET " + path + " HTTP/1.0\r\nHost: " + host + "\r\nUser-Agent: WinampLinux/"
            + QByteArray(kWinampVersion) + "\r\nAccept: */*\r\nIcy-MetaData: 1\r\nConnection: close\r\n";
        if (!m_url.userName().isEmpty())
            request += "Authorization: Basic " + (m_url.userName() + ':' + m_url.password()).toUtf8().toBase64() + "\r\n";
        m_socket->write(request + "\r\n");
    };
    connect(m_socket, &QIODevice::readyRead, this, &StationStream::read);
    connect(m_socket, &QAbstractSocket::disconnected, this, [this] {
        read();
        if (m_socket) ended("The station closed the connection");
    });
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_socket, &QAbstractSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error) {
#else
    connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::error), this,
            [this](QAbstractSocket::SocketError error) {
#endif
        // disconnected() follows, after the last data has been read.
        if (error != QAbstractSocket::RemoteHostClosedError) ended("Cannot reach the station");
    });
    m_silence.setSingleShot(true);
    m_silence.disconnect(this);
    connect(&m_silence, &QTimer::timeout, this, [this] { ended("The station does not answer"); });
    m_silence.start(m_timeout);
    if (secure) {
        connect(m_socket, &QSslSocket::encrypted, this, ask);
        m_socket->connectToHostEncrypted(url.host(), quint16(url.port(443)));
    } else {
        connect(m_socket, &QAbstractSocket::connected, this, ask);
        m_socket->connectToHost(url.host(), quint16(url.port(80)));
    }
}

void StationStream::ended(const QString &why) {
    if (m_playlist && m_inBody && !m_title.isEmpty()) {
        readPlaylist();
        return;
    }
    close();
    emit failed(why);
}

void StationStream::read() {
    const QSslSocket *socket = m_socket;
    if (!socket) return;
    QByteArray data = m_socket->readAll();
    if (data.isEmpty()) return;
    m_silence.start(m_timeout);
    if (!m_inBody) {
        m_buffer += data;
        if (!readHeaders()) return;
        data = m_buffer;
        m_buffer.clear();
    }
    // A listener may have closed this connection, or opened another one.
    if (m_socket == socket) readBody(data);
}

// True when the body starts, with its first bytes in m_buffer
bool StationStream::readHeaders() {
    int end = m_buffer.indexOf("\r\n\r\n");
    int skip = 4;
    const int bare = m_buffer.indexOf("\n\n"); // some old servers
    if (bare >= 0 && (end < 0 || bare < end)) {
        end = bare;
        skip = 2;
    }
    if (end < 0) {
        if (m_buffer.size() > kMaxHeaders) ended("The station's answer makes no sense");
        return false;
    }
    const QList<QByteArray> lines = m_buffer.left(end).split('\n');
    m_buffer.remove(0, end + skip);
    const QList<QByteArray> status = lines.first().simplified().split(' ');
    const int code = status.size() > 1 ? status[1].toInt() : 0;
    QHash<QByteArray, QByteArray> headers;
    for (int i = 1; i < lines.size(); ++i) {
        const int colon = lines[i].indexOf(':');
        if (colon > 0) headers.insert(lines[i].left(colon).trimmed().toLower(), lines[i].mid(colon + 1).trimmed());
    }
    if (code >= 300 && code < 400 && headers.contains("location")) {
        const QUrl next = m_url.resolved(QUrl(decode(headers.value("location"))));
        if (++m_hops > kMaxHops) ended("The station's address leads in circles");
        else connectTo(next);
        return false;
    }
    if (code != 200) {
        ended(code == 404 ? QStringLiteral("The station is not at this address any more")
              : code == 401 || code == 403 ? QStringLiteral("The station does not let us in")
              : code == 503 ? QStringLiteral("The station is full")
              : QStringLiteral("The station answered with error %1").arg(code));
        return false;
    }
    const QString type = QString::fromLatin1(headers.value("content-type")).section(';', 0, 0).trimmed().toLower();
    if (type == QLatin1String("text/html")) {
        ended("This address is a web page, not a station");
        return false;
    }
    m_inBody = true;
    m_chunked = headers.value("transfer-encoding").toLower() == "chunked";
    m_interval = m_audioLeft = qMax(0, headers.value("icy-metaint").toInt());
    m_playlist = type.contains(QLatin1String("mpegurl")) || type.contains(QLatin1String("scpls"));
    if (m_playlist) return true;
    const QSslSocket *socket = m_socket;
    emit opened(type, m_interval > 0);
    return m_socket == socket;
}

void StationStream::readBody(QByteArray data) {
    if (!m_chunked) {
        demux(data);
        return;
    }
    m_buffer += data;
    QByteArray plain;
    while (!m_buffer.isEmpty()) {
        if (m_chunkLeft > 0) {
            const int take = int(qMin<qint64>(m_chunkLeft, m_buffer.size()));
            plain += m_buffer.left(take);
            m_buffer.remove(0, take);
            m_chunkLeft -= take;
            continue;
        }
        const int line = m_buffer.indexOf('\n');
        if (line < 0) break;
        const QByteArray size = m_buffer.left(line).trimmed();
        m_buffer.remove(0, line + 1);
        if (size.isEmpty()) continue; // the end of the chunk before
        m_chunkLeft = size.split(';').first().toLongLong(nullptr, 16);
        if (m_chunkLeft <= 0) break;  // the last one; the server hangs up next
    }
    if (!plain.isEmpty()) demux(plain);
}

// Takes the titles out of the sound.
void StationStream::demux(const QByteArray &data) {
    if (m_playlist) {
        m_title += data;
        if (m_title.size() > kMaxPlaylist) {
            m_playlist = false;
            ended("This address is not a station");
        }
        return;
    }
    if (m_interval == 0) {
        emit audio(data);
        return;
    }
    const QSslSocket *socket = m_socket;
    int at = 0;
    while (at < data.size() && m_socket == socket) {
        if (m_audioLeft > 0) {
            const int take = qMin(m_audioLeft, int(data.size()) - at);
            m_audioLeft -= take;
            at += take;
            emit audio(data.mid(at - take, take));
            continue;
        }
        if (m_titleLeft < 0) {
            m_titleLeft = uchar(data[at++]) * 16;
            m_title.clear();
        }
        const int take = qMin(m_titleLeft, int(data.size()) - at);
        m_title += data.mid(at, take);
        at += take;
        m_titleLeft -= take;
        if (m_titleLeft > 0) return;
        m_titleLeft = -1;
        m_audioLeft = m_interval;
        // An empty block means that nothing changed.
        if (m_title.contains("StreamTitle=")) emit title(StreamRipper::titleOf(m_title));
    }
}

// The address was a playlist file. The station is the first entry.
void StationStream::readPlaylist() {
    const QByteArray text = m_title;
    m_playlist = false;
    if (text.contains("#EXT-X-")) {
        ended("This kind of station (HLS) cannot be recorded yet");
        return;
    }
    const QList<QByteArray> lines = text.split('\n');
    for (QByteArray line : lines) {
        line = line.trimmed();
        if (line.toLower().startsWith("file")) line = line.mid(line.indexOf('=') + 1).trimmed();
        if (!line.startsWith("http://") && !line.startsWith("https://")) continue;
        if (++m_hops > kMaxHops) break;
        connectTo(QUrl(decode(line)));
        return;
    }
    ended("This address is not a station");
}

// ---- FrameReader

bool FrameReader::parse(const char *data, Frame *frame) {
    const auto *b = reinterpret_cast<const uchar *>(data);
    if (b[0] != 0xff || (b[1] & 0xe0) != 0xe0) return false;
    *frame = Frame();
    if ((b[1] & 0xf6) == 0xf0) {
        static const int rates[] = {96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350};
        frame->rateIndex = (b[2] >> 2) & 15;
        if (frame->rateIndex > 12) return false;
        frame->kind = Aac;
        frame->header = b[1] & 1 ? 7 : 9;
        frame->object = (b[2] >> 6) + 1;
        frame->channels = ((b[2] & 1) << 2) | (b[3] >> 6);
        frame->size = ((b[3] & 3) << 11) | (b[4] << 3) | (b[5] >> 5);
        frame->rate = rates[frame->rateIndex];
        frame->samples = 1024;
        return (b[6] & 3) == 0 && frame->size > frame->header;
    }
    const int version = (b[1] >> 3) & 3; // 3 is MPEG 1, 2 is MPEG 2, 0 is MPEG 2.5
    const int layer = 4 - ((b[1] >> 1) & 3);
    const int bitrateIndex = b[2] >> 4;
    const int rateIndex = (b[2] >> 2) & 3;
    if (version == 1 || layer < 2 || layer > 3 || bitrateIndex == 0 || bitrateIndex == 15 || rateIndex == 3) return false;
    static const int bitrates[3][15] = {
        {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384}, // MPEG 1 layer 2
        {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320},  // MPEG 1 layer 3
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},      // MPEG 2
    };
    static const int rates[] = {44100, 48000, 32000};
    frame->kind = Mpeg;
    frame->rate = rates[rateIndex] >> (version == 3 ? 0 : version == 2 ? 1 : 2);
    frame->samples = layer == 3 && version != 3 ? 576 : 1152;
    const int bitrate = bitrates[version != 3 ? 2 : layer - 2][bitrateIndex] * 1000;
    frame->size = frame->samples / 8 * bitrate / frame->rate + ((b[2] >> 1) & 1);
    return true;
}

bool FrameReader::next(Frame *frame, QByteArray *bytes) {
    constexpr int look = 7;
    while (m_data.size() - m_pos >= look) {
        const char *here = m_data.constData() + m_pos;
        bool good = parse(here, frame) && (m_kind == Unknown || frame->kind == m_kind);
        if (good && !m_synced) {
            // Sound can look like a header. The next frame has to be there too.
            if (m_data.size() - m_pos < frame->size + look) break;
            Frame second;
            good = parse(here + frame->size, &second) && second.kind == frame->kind && second.rate == frame->rate;
        }
        if (!good) {
            m_synced = false;
            ++m_pos;
            ++m_skipped;
            continue;
        }
        if (m_data.size() - m_pos < frame->size) break;
        m_synced = true;
        m_kind = frame->kind;
        *bytes = QByteArray(here, frame->size);
        m_pos += frame->size;
        return true;
    }
    m_data.remove(0, m_pos);
    m_pos = 0;
    return false;
}

// ---- AAC in an MP4 file

namespace {

QByteArray be32(quint32 value) {
    QByteArray out(4, 0);
    qToBigEndian(value, out.data());
    return out;
}
QByteArray be16(quint16 value) {
    QByteArray out(2, 0);
    qToBigEndian(value, out.data());
    return out;
}
QByteArray box(const char *name, const QByteArray &content) {
    return be32(quint32(content.size() + 8)) + QByteArray(name, 4) + content;
}
QByteArray descriptor(char tag, const QByteArray &content) {
    return QByteArray(1, tag) + QByteArray(1, char(content.size())) + content;
}

} // namespace

bool aacToM4a(const QString &aacFile, const QString &m4aFile) {
    constexpr int perChunk = 64;
    QFile in(aacFile), out(m4aFile);
    // Offsets and sizes in this kind of file have 32 bits.
    if (!in.open(QIODevice::ReadOnly) || in.size() > 0xf0000000LL || !out.open(QIODevice::WriteOnly)) return false;
    const auto give = [&](const QByteArray &data) { return out.write(data) == data.size(); };
    const auto abandon = [&] {
        out.close();
        out.remove();
        return false;
    };

    const QByteArray ftyp = box("ftyp", QByteArray("M4A ") + be32(0) + "M4A mp42isom");
    if (!give(ftyp + be32(0) + "mdat")) return abandon();
    FrameReader reader;
    FrameReader::Frame frame, first;
    QByteArray bytes, sizes, offsets;
    quint32 count = 0, chunks = 0, biggest = 0;
    quint64 total = 0;
    while (!in.atEnd()) {
        const QByteArray data = in.read(256 * 1024);
        if (data.isEmpty()) return abandon();
        reader.add(data);
        while (reader.next(&frame, &bytes)) {
            if (frame.kind != FrameReader::Aac) return abandon();
            if (count == 0) first = frame;
            if (count % perChunk == 0) {
                offsets += be32(quint32(out.pos()));
                ++chunks;
            }
            bytes.remove(0, frame.header);
            if (!give(bytes)) return abandon();
            sizes += be32(quint32(bytes.size()));
            biggest = qMax(biggest, quint32(bytes.size()));
            total += quint64(bytes.size());
            ++count;
        }
    }
    if (count == 0) return abandon();

    const quint32 rate = quint32(first.rate);
    const quint32 length = count * 1024;
    const quint32 bitrate = quint32(total * 8 * rate / length);
    const QByteArray none = be32(0);
    const QByteArray matrix = be32(0x10000) + none + none + none + be32(0x10000) + none + none + none + be32(0x40000000);
    const quint16 config = quint16(first.object << 11 | first.rateIndex << 7 | first.channels << 3);
    const QByteArray esds = box("esds", none + descriptor(3, be16(1) + QByteArray(1, 0)
        + descriptor(4, QByteArray("\x40\x15", 2) + be32(biggest).mid(1) + be32(bitrate) + be32(bitrate)
                     + descriptor(5, be16(config)))
        + descriptor(6, QByteArray(1, 2))));
    const QByteArray mp4a = box("mp4a", QByteArray(6, 0) + be16(1) + none + none
        + be16(quint16(first.channels ? first.channels : 2)) + be16(16) + none + be32(rate << 16) + esds);
    QByteArray layout = be32(1) + be32(qMin<quint32>(count, perChunk)) + be32(1);
    quint32 runs = 1;
    if (count > perChunk && count % perChunk) {
        layout += be32(chunks) + be32(count % perChunk) + be32(1);
        ++runs;
    }
    const QByteArray stbl = box("stbl", box("stsd", none + be32(1) + mp4a)
        + box("stts", none + be32(1) + be32(count) + be32(1024))
        + box("stsc", none + be32(runs) + layout)
        + box("stsz", none + none + be32(count) + sizes)
        + box("stco", none + be32(chunks) + offsets));
    const QByteArray minf = box("minf", box("smhd", none + none)
        + box("dinf", box("dref", none + be32(1) + box("url ", be32(1)))) + stbl);
    const QByteArray mdia = box("mdia", box("mdhd", none + none + none + be32(rate) + be32(length) + be16(0x55c4) + be16(0))
        + box("hdlr", none + none + "soun" + none + none + none + QByteArray("SoundHandler", 13)) + minf);
    const QByteArray tkhd = box("tkhd", be32(3) + none + none + be32(1) + none + be32(length) + none + none
        + be16(0) + be16(1) + be16(0x100) + be16(0) + matrix + none + none);
    const QByteArray mvhd = box("mvhd", none + none + none + be32(rate) + be32(length) + be32(0x10000) + be16(0x100)
        + QByteArray(10, 0) + matrix + QByteArray(24, 0) + be32(2));
    if (!give(box("moov", mvhd + box("trak", tkhd + mdia)))) return abandon();
    if (!out.seek(ftyp.size()) || !give(be32(quint32(total + 8))) || !out.flush()) return abandon();
    return true;
}

// ---- StreamRipper

StreamRipper::StreamRipper(QObject *parent) : QObject(parent) {
    m_pool.setMaxThreadCount(1);
    m_retry.setSingleShot(true);
    m_tick.setInterval(1000);
    connect(&m_stream, &StationStream::opened, this, &StreamRipper::onOpened);
    connect(&m_stream, &StationStream::audio, this, &StreamRipper::onAudio);
    connect(&m_stream, &StationStream::title, this, &StreamRipper::onTitle);
    connect(&m_stream, &StationStream::failed, this, &StreamRipper::onFailed);
    connect(&m_retry, &QTimer::timeout, this, [this] { m_stream.open(QUrl(m_station.url)); });
    connect(&m_tick, &QTimer::timeout, this, [this] {
        if (m_options.seconds > 0 && m_clock.isValid() && m_clock.elapsed() >= m_options.seconds * 1000LL) stop();
        else emit ticked();
    });
    // Leaving the player ends the recording properly.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        blockSignals(true);
        stop();
        waitForFiles();
    });
}

StreamRipper::~StreamRipper() {
    blockSignals(true);
    stop();
    waitForFiles();
}

QString StreamRipper::safeName(const QString &name) {
    QString safe = name;
    static const QRegularExpression bad(QStringLiteral("[/\\\\:*?\"<>|\\x00-\\x1f\\x7f]"));
    safe.replace(bad, QStringLiteral("-"));
    safe = safe.simplified();
    // File systems count bytes, up to 255 with number, mark and suffix.
    while (safe.toUtf8().size() > 180) {
        safe.chop(1);
        if (!safe.isEmpty() && safe.back().isHighSurrogate()) safe.chop(1);
    }
    while (safe.endsWith('.') || safe.endsWith(' ')) safe.chop(1);
    while (safe.startsWith('.') || safe.startsWith(' ')) safe.remove(0, 1);
    return safe.isEmpty() ? QStringLiteral("Unknown") : safe;
}

QString StreamRipper::titleOf(const QByteArray &metadata) {
    int from = metadata.indexOf("StreamTitle='");
    if (from < 0) return {};
    from += 13;
    // Titles have apostrophes of their own.
    int to = metadata.indexOf("';", from);
    if (to < 0) to = metadata.lastIndexOf('\'');
    if (to < from) return {};
    const QString title = decode(metadata.mid(from, to - from)).simplified();
    // Some stations send " - " between songs.
    for (const QChar &c : title) {
        if (c.isLetterOrNumber()) return title;
    }
    return {};
}

void StreamRipper::setState(State state) {
    m_state = state;
    emit changed();
}

void StreamRipper::start(const Station &station, const Options &options) {
    if (isLive()) stop();
    ++m_run;
    m_pending = 0;
    m_station = station;
    m_options = options;
    m_started = QDateTime::currentDateTime();
    m_error.clear();
    m_title.clear();
    m_folder.clear();
    m_cuePath.clear();
    m_suffix.clear();
    m_files.clear();
    m_marks.clear();
    m_frames.reset();
    m_clock.invalidate();
    m_seconds = 0;
    m_bytes = 0;
    m_tries = 0;
    m_opened = m_titles = m_raw = m_splitNext = false;
    m_perSong = options.perSong;
    m_tick.start();
    setState(Connecting);
    m_stream.open(QUrl(station.url));
}

void StreamRipper::stop() {
    if (!isLive()) return;
    m_stream.close();
    m_retry.stop();
    m_tick.stop();
    endFile(true);
    settle();
}

void StreamRipper::settle() {
    if (m_pending > 0) {
        if (m_state != Saving) setState(Saving);
        return;
    }
    writeCue();
    setState(m_files.isEmpty() ? Idle : Done);
    emit finished();
}

void StreamRipper::waitForFiles() {
    m_pool.waitForDone();
    QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
}

void StreamRipper::clear() {
    if (m_state != Done && m_state != Idle) return;
    m_files.clear();
    m_error.clear();
    setState(Idle);
}

// Ends the recording, but keeps what is there.
void StreamRipper::fail(const QString &why) {
    m_error = why;
    stop();
}

void StreamRipper::onOpened(const QString &type, bool titles) {
    if (!m_opened) {
        m_opened = true;
        m_titles = titles;
        const bool flac = type.contains(QLatin1String("flac"));
        const bool ogg = type.contains(QLatin1String("ogg")) || type.contains(QLatin1String("opus"));
        m_raw = flac || ogg;
        if (m_raw) m_suffix = ogg ? QStringLiteral(".ogg") : QStringLiteral(".flac");
        if (!titles || m_raw) m_perSong = false;
        m_clock.start();
    }
    m_tries = 0;
    m_joined = true;
    m_named = false;
    m_splitNext = false;
    m_frames.restart();
    setState(Recording);
}

void StreamRipper::onFailed(const QString &why) {
    if (!m_opened) {
        fail(why);
        return;
    }
    // Ogg and FLAC need a new file for a new connection, and a song has a gap here.
    if (m_perSong || m_raw) endFile(true);
    m_title.clear();
    static const int pauses[] = {2, 5, 10, 20, 30};
    m_retry.start(pauses[qMin(m_tries++, 4)] * 1000);
    setState(Lost);
}

void StreamRipper::onTitle(const QString &title) {
    if (title == m_title && m_named) return;
    const bool first = !m_named;
    const QString before = m_title;
    m_title = title;
    m_named = true;
    if (m_perSong) {
        // The first title belongs to the sound that came just before it.
        if (first && m_fileOpen) m_files.last().title = title;
        else if (!first) m_splitNext = true;
    } else if (!m_raw && (m_marks.isEmpty() || title != m_marks.last().title)) {
        m_marks.append({title, m_marks.isEmpty() ? 0 : m_seconds});
        writeCue();
    }
    if (before != title) emit changed();
}

void StreamRipper::onAudio(const QByteArray &data) {
    if (m_raw) {
        write(data, 0);
        return;
    }
    m_frames.add(data);
    FrameReader::Frame frame;
    QByteArray bytes;
    while (isLive() && m_frames.next(&frame, &bytes)) {
        if (m_splitNext) {
            m_splitNext = false;
            endFile(m_joined);
            m_joined = false;
        }
        if (m_suffix.isEmpty()) m_suffix = frame.kind == FrameReader::Aac ? QStringLiteral(".aac") : QStringLiteral(".mp3");
        write(bytes, frame.seconds());
    }
    if (isLive() && m_seconds == 0 && m_frames.skipped() > kMaxNoise) fail("This station's sound format cannot be recorded");
}

void StreamRipper::write(const QByteArray &data, double seconds) {
    if (!m_fileOpen && !beginFile()) return;
    if (m_file.write(data) != data.size()) {
        fail("Cannot write to the disk: " + m_file.errorString());
        return;
    }
    if (m_raw) seconds = qMax(0.0, m_clock.elapsed() / 1000.0 - m_seconds);
    m_files.last().seconds += seconds;
    m_seconds += seconds;
    m_bytes += data.size();
}

bool StreamRipper::beginFile() {
    if (m_folder.isEmpty()) {
        const QString base = QDir(m_options.folder).absoluteFilePath(
            safeName(m_station.name) + m_started.toString(QStringLiteral("/yyyy-MM-dd_HH-mm")));
        QString folder = base;
        for (int i = 2; QFileInfo::exists(folder); ++i) folder = base + QStringLiteral(" (%1)").arg(i);
        if (!QDir().mkpath(folder)) {
            fail("Cannot make the folder " + folder);
            return false;
        }
        m_folder = folder;
    }
    File file;
    file.number = m_files.size() + 1;
    file.title = m_perSong ? m_title : QString();
    // The name is known at the end. A crash leaves a file that still plays.
    m_file.setFileName(m_folder + QStringLiteral("/%1 recording").arg(file.number, 2, 10, QLatin1Char('0')) + m_suffix);
    if (!m_file.open(QIODevice::WriteOnly)) {
        fail("Cannot write to the disk: " + m_file.errorString());
        return false;
    }
    m_fileOpen = true;
    m_files.append(file);
    emit changed();
    return true;
}

MediaTags StreamRipper::tagsFor(const File &file) const {
    const QString day = m_started.toString(QStringLiteral("yyyy-MM-dd"));
    MediaTags tags;
    tags.title = file.title;
    tags.artist = m_station.name;
    const int dash = file.title.indexOf(QStringLiteral(" - "));
    if (dash > 0) {
        tags.artist = file.title.left(dash).trimmed();
        tags.title = file.title.mid(dash + 3).trimmed();
    }
    if (tags.title.isEmpty()) tags.title = m_station.name + m_started.toString(QStringLiteral(" yyyy-MM-dd HH:mm"));
    tags.album = m_station.name + QLatin1Char(' ') + day;
    tags.genre = m_station.genre;
    tags.year = m_started.toString(QStringLiteral("yyyy"));
    tags.comment = m_station.url;
    tags.track = m_perSong ? file.number : 0;
    tags.valid = true;
    return tags;
}

void StreamRipper::endFile(bool cut) {
    if (!m_fileOpen) return;
    m_fileOpen = false;
    m_file.close();
    const QString from = m_file.fileName();
    const bool whole = m_file.error() == QFileDevice::NoError;
    // Too short to be worth a file, such as a title sent just before the end
    if (m_perSong && m_files.last().seconds < 1) {
        QFile::remove(from);
        m_files.removeLast();
        emit changed();
        return;
    }
    File &file = m_files.last();
    file.cut = cut && m_perSong;
    if (file.cut && !m_options.keepCut) {
        QFile::remove(from);
        file.state = File::LeftOut;
        emit changed();
        return;
    }
    const bool aac = m_suffix == QLatin1String(".aac");
    const QString stem = !m_perSong
        ? safeName(m_station.name) + (file.number > 1 ? QStringLiteral(" (%1)").arg(file.number) : QString())
        : QStringLiteral("%1 ").arg(file.number, 2, 10, QLatin1Char('0'))
              + safeName(file.title.isEmpty() ? m_station.name : file.title)
              + (file.cut ? QStringLiteral(" (cut off)") : QString());
    const QString base = m_folder + QLatin1Char('/') + stem;
    const QString raw = base + m_suffix;
    file.path = aac ? base + QStringLiteral(".m4a") : raw;
    file.state = File::Saving;
    ++m_pending;
    const MediaTags tags = tagsFor(file);
    // Tags go to the front of an MP3, which copies the whole file.
    m_pool.start(new Task([this, run = m_run, index = m_files.size() - 1, from, raw, to = file.path, aac, tags, whole,
                           tagged = !m_raw] {
        QString path = to;
        bool ok = whole;
        if (aac && aacToM4a(from, to)) {
            QFile::remove(from);
        } else {
            path = raw;
            ok = QFile::rename(from, raw) && ok;
            if (!ok && QFileInfo::exists(from)) path = from;
        }
        // Raw AAC has no place for tags.
        if (ok && tagged && !path.endsWith(QLatin1String(".aac"))) ok = TagMetadata::writeTags(path, tags);
        QMetaObject::invokeMethod(this, [this, run, index, path, ok] {
            if (run != m_run) return;
            m_files[index].path = path;
            m_files[index].state = ok ? File::Saved : File::Failed;
            --m_pending;
            if (m_state == Saving) settle();
            else emit changed();
        }, Qt::QueuedConnection);
    }));
    emit changed();
}

// Written again for every song, so that a crash loses nothing.
void StreamRipper::writeCue() {
    if (m_perSong || m_raw || !m_titles || m_marks.isEmpty() || m_folder.isEmpty()) return;
    const auto quoted = [](QString text) { return '"' + text.replace('"', '\'').toUtf8() + '"'; };
    const QString name = safeName(m_station.name);
    const QString sound = m_state == Saving && !m_files.isEmpty() ? QFileInfo(m_files.first().path).fileName()
                                                                 : QFileInfo(m_file.fileName()).fileName();
    QByteArray cue = "TITLE " + quoted(m_station.name + m_started.toString(QStringLiteral(" yyyy-MM-dd HH:mm"))) + "\r\n";
    cue += "PERFORMER " + quoted(m_station.name) + "\r\n";
    cue += "FILE " + quoted(sound) + (sound.endsWith(QLatin1String(".mp3")) ? " MP3" : " WAVE") + "\r\n";
    for (int i = 0; i < m_marks.size(); ++i) {
        File song;
        song.title = m_marks[i].title;
        const MediaTags tags = tagsFor(song);
        const qint64 at = qint64(m_marks[i].at * 75);
        const auto two = [](qint64 n) { return QByteArray::number(n).rightJustified(2, '0'); };
        cue += "  TRACK " + two(i + 1) + " AUDIO\r\n    TITLE " + quoted(tags.title)
             + "\r\n    PERFORMER " + quoted(tags.artist)
             + "\r\n    INDEX 01 " + two(at / 75 / 60) + ':' + two(at / 75 % 60) + ':' + two(at % 75) + "\r\n";
    }
    const QString path = m_folder + QLatin1Char('/') + name + QStringLiteral(".cue");
    QFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(cue) == cue.size()) m_cuePath = path;
}
