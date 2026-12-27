// stream_ripper.h — saves an internet radio station as it is sent, without re-encoding
//
// The bytes go from the station to the disk. Nothing decodes them, so the
// player's equalizer and volume cannot get in. Stations mix song titles into the
// sound (the ICY protocol of SHOUTcast and Icecast); those become files and tags.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVector>
#include "tag_metadata.h"

class QSslSocket;

// One connection to a station. QNetworkAccessManager cannot be used for it: many
// SHOUTcast servers answer "ICY 200 OK", which it does not take for HTTP.
class StationStream : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    ~StationStream() override { close(); }

    void open(const QUrl &url);
    void close();
    void setTimeout(int ms) { m_timeout = ms; }

signals:
    // `titles`: the station announces its songs. `type` is the MIME type.
    void opened(const QString &type, bool titles);
    void audio(const QByteArray &data);
    void title(const QString &title);
    void failed(const QString &why);  // also when the station hangs up

private:
    void connectTo(const QUrl &url);
    void read();
    bool readHeaders();
    void readBody(QByteArray data);
    void demux(const QByteArray &data);
    void readPlaylist();
    void ended(const QString &why);

    QSslSocket *m_socket = nullptr;
    QTimer m_silence;
    int m_timeout = 15000;
    QUrl m_url;
    int m_hops = 0;
    QByteArray m_buffer;
    bool m_inBody = false;
    bool m_playlist = false;
    bool m_chunked = false;
    qint64 m_chunkLeft = 0;
    int m_interval = 0;    // sound bytes between two titles, 0 without titles
    int m_audioLeft = 0;
    int m_titleLeft = -1;  // -1 when the next byte is the length of a title
    QByteArray m_title;
};

// Finds the frames of an MP3 or AAC (ADTS) stream, so that files start and end on one.
class FrameReader {
public:
    enum Kind { Unknown, Mpeg, Aac };
    struct Frame {
        Kind kind = Unknown;
        int size = 0;
        int samples = 0;
        int rate = 0;
        // AAC only
        int header = 0;
        int object = 0;
        int rateIndex = 0;
        int channels = 0;
        double seconds() const { return rate > 0 ? double(samples) / rate : 0; }
    };

    // Reads the header at `data`, which has at least 7 bytes.
    static bool parse(const char *data, Frame *frame);

    void add(const QByteArray &data) { m_data += data; }
    // The next whole frame. False when more data is needed.
    bool next(Frame *frame, QByteArray *bytes);
    void restart() { m_data.clear(); m_pos = 0; m_synced = false; }
    void reset() { restart(); m_kind = Unknown; m_skipped = 0; }
    qint64 skipped() const { return m_skipped; } // bytes that are not in any frame

private:
    QByteArray m_data;
    int m_pos = 0;
    bool m_synced = false;
    Kind m_kind = Unknown;
    qint64 m_skipped = 0;
};

// Packs the AAC frames of `aacFile` into an .m4a file, which can hold tags.
bool aacToM4a(const QString &aacFile, const QString &m4aFile);

class StreamRipper : public QObject {
    Q_OBJECT
    friend class TestRipper;
public:
    struct Station {
        QString name, url, genre;
    };
    struct Options {
        QString folder;         // gets Station/Date_Time/ inside
        bool perSong = true;    // else one long file with a cue sheet
        bool keepCut = true;    // songs that were joined or left in the middle
        int seconds = 0;        // stops by itself after this time, 0 never
    };
    enum State { Idle, Connecting, Recording, Lost, Saving, Done };
    struct File {
        enum State { Recording, Saving, Saved, LeftOut, Failed };
        int number = 0;
        QString title;          // as sent by the station, may be empty
        QString path;           // the finished file
        double seconds = 0;
        bool cut = false;
        State state = Recording;
    };

    explicit StreamRipper(QObject *parent = nullptr);
    ~StreamRipper() override;

    void start(const Station &station, const Options &options);
    void stop();
    void waitForFiles();        // after stop(), until every file is tagged
    void clear();               // back to Idle after a finished recording

    State state() const { return m_state; }
    bool isLive() const { return m_state == Connecting || m_state == Recording || m_state == Lost; }
    const Station &station() const { return m_station; }
    const QVector<File> &files() const { return m_files; }
    QString folder() const { return m_folder; }
    QString cueFile() const { return m_cuePath; }
    int cueSongs() const { return m_marks.size(); }
    bool perSong() const { return m_perSong; }
    bool hasTitles() const { return m_titles; }
    QString nowPlaying() const { return m_title; }
    double seconds() const { return m_seconds; }
    qint64 bytes() const { return m_bytes; }
    QString error() const { return m_error; }

    // A name that Linux, Windows and phones all accept
    static QString safeName(const QString &name);
    static QString titleOf(const QByteArray &metadata); // StreamTitle='...';

signals:
    void changed();             // the state, the files or the title
    void ticked();              // the time and the size
    void finished();            // stopped, and every file is ready

private:
    struct Mark {
        QString title;
        double at;
    };

    void onOpened(const QString &type, bool titles);
    void onAudio(const QByteArray &data);
    void onTitle(const QString &title);
    void onFailed(const QString &why);
    void setState(State state);
    bool beginFile();
    void endFile(bool cut);
    void write(const QByteArray &data, double seconds);
    void fail(const QString &why);
    void writeCue();
    MediaTags tagsFor(const File &file) const;
    void settle();

    StationStream m_stream;
    FrameReader m_frames;
    QThreadPool m_pool;
    QTimer m_retry, m_tick;
    QElapsedTimer m_clock;
    int m_tries = 0;
    Station m_station;
    Options m_options;
    QDateTime m_started;
    State m_state = Idle;
    QString m_error;
    bool m_perSong = true;
    bool m_titles = false;
    bool m_raw = false;         // Ogg and FLAC are saved whole, without looking inside
    bool m_opened = false;      // the station has answered at least once
    bool m_joined = false;      // the current file began in the middle of a song
    bool m_named = false;       // a title came since the last connection
    bool m_splitNext = false;
    QString m_suffix;           // while recording; .aac becomes .m4a
    QString m_title;
    QString m_folder;
    QString m_cuePath;
    QVector<File> m_files;
    QVector<Mark> m_marks;
    QFile m_file;
    bool m_fileOpen = false;
    int m_pending = 0;
    int m_run = 0;              // tells late files of an earlier recording apart
    double m_seconds = 0;
    qint64 m_bytes = 0;
};
