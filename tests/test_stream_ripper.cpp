// Recording internet radio: the saved bytes, the songs, the tags and the panel
#include <QtTest>
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTreeWidget>
#include "../src/cue_sheet.h"
#include "../src/ripper_panel.h"
#include "../src/stream_ripper.h"

namespace {

// 128 kbit/s MP3 at 44.1 kHz: 417 bytes and 26 ms each
QByteArray mp3(int frames, char fill) {
    return (QByteArray("\xff\xfb\x90\x00", 4) + QByteArray(413, fill)).repeated(frames);
}

QByteArray adts(int frames) {
    QByteArray out;
    for (int i = 0; i < frames; ++i) {
        const int size = 7 + 100 + i % 5;
        const char head[] = {char(0xff), char(0xf1), 0x50, char(0x80 | size >> 11), char(size >> 3), char((size & 7) << 5 | 0x1f), char(0xfc)};
        out += QByteArray(head, 7) + QByteArray(size - 7, char(i % 100));
    }
    return out;
}

QByteArray contents(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

struct Piece {
    QByteArray sound;
    QByteArray title; // comes in the first title block after the sound begins
};

// A station that sends the pieces, once for each connection, and then hangs up or waits.
class FakeStation : public QTcpServer {
public:
    QByteArray status = "ICY 200 OK";
    QByteArray type = "audio/mpeg";
    QByteArray extra;
    bool titles = true;
    bool chunked = false;
    QVector<QVector<Piece>> shows; // the last one stays connected
    int visits = 0;
    QByteArray request;

    FakeStation() {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *socket = nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                request = socket->readAll();
                const int show = visits++;
                socket->write(answer(show));
                if (show + 1 < shows.size()) socket->disconnectFromHost();
            });
        });
    }
    QString url(const QString &path = "/live") const { return QStringLiteral("http://127.0.0.1:%1%2").arg(serverPort()).arg(path); }

    QByteArray answer(int show) const {
        constexpr int interval = 1000;
        QByteArray out = status + "\r\nContent-Type: " + type + "\r\n" + extra;
        if (titles) out += "icy-metaint: 1000\r\n";
        if (chunked) out += "Transfer-Encoding: chunked\r\n";
        out += "\r\n";
        QByteArray body;
        int left = interval;
        for (const Piece &piece : shows.value(show)) {
            bool said = false;
            for (int at = 0; at < piece.sound.size();) {
                const int take = titles ? qMin(left, int(piece.sound.size()) - at) : piece.sound.size();
                body += piece.sound.mid(at, take);
                at += take;
                left -= take;
                if (!titles || left > 0) continue;
                left = interval;
                QByteArray block = said ? QByteArray() : "StreamTitle='" + piece.title + "';StreamUrl='';";
                said = true;
                block = block.leftJustified((block.size() + 15) / 16 * 16, '\0');
                body += char(block.size() / 16);
                body += block;
            }
        }
        if (!chunked) return out + body;
        for (int at = 0; at < body.size(); at += 777) {
            const QByteArray part = body.mid(at, 777);
            out += QByteArray::number(part.size(), 16) + "\r\n" + part + "\r\n";
        }
        return out;
    }
};

} // namespace

class TestRipper : public QObject {
    Q_OBJECT
private slots:
    void init();
    void testPrivateAddressIsRefused();
    void testNames();
    void testFrames();
    void testSongs();
    void testLeavesOutCutSongs();
    void testLongFile();
    void testNoTitles();
    void testAac();
    void testOgg();
    void testChunkedAndRedirect();
    void testPlaylistAddress();
    void testReconnects();
    void testErrors();
    void testDiskError();
    void testStopsByItself();
    void testDestroyedWhileRecording();
    void testPanel();
    void testPanelNoTitles();

private:
    StreamRipper::Station station(const FakeStation &server, const QString &name = "Test/FM") const {
        return {name, server.url(), "jazz, smooth"};
    }
    StreamRipper::Options options(bool perSong = true, bool keepCut = true) const {
        StreamRipper::Options o;
        o.folder = m_dir->path() + "/rips";
        o.perSong = perSong;
        o.keepCut = keepCut;
        return o;
    }
    static QStringList names(const StreamRipper &ripper) {
        return QDir(ripper.folder()).entryList(QDir::Files, QDir::Name);
    }
    QScopedPointer<QTemporaryDir> m_dir;
};

void TestRipper::init() {
    m_dir.reset(new QTemporaryDir);
    qputenv("HOME", m_dir->path().toUtf8());
    qputenv("WINAMP_RADIO_SERVER", "http://127.0.0.1"); // lets the pretend stations be on this machine
}

void TestRipper::testPrivateAddressIsRefused() {
    qunsetenv("WINAMP_RADIO_SERVER");
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    bool asked = false;
    connect(&server, &QTcpServer::newConnection, this, [&] {
        QTcpSocket *socket = server.nextPendingConnection();
        connect(socket, &QIODevice::readyRead, this, [&asked] { asked = true; });
    });
    StationStream stream;
    QSignalSpy failed(&stream, &StationStream::failed);
    stream.open(QUrl(QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort())));
    QTRY_COMPARE(failed.count(), 1);
    QTest::qWait(50);
    QVERIFY(!asked);
}

void TestRipper::testNames() {
    QCOMPARE(StreamRipper::safeName("AC/DC: Live?"), QString("AC-DC- Live-"));
    QCOMPARE(StreamRipper::safeName(" ..hidden.. "), QString("hidden"));
    QCOMPARE(StreamRipper::safeName("../.."), QString("-"));
    QCOMPARE(StreamRipper::safeName(""), QString("Unknown"));
    QVERIFY(StreamRipper::safeName(QString(300, QChar(0x4e2d))).toUtf8().size() <= 180);
    QCOMPARE(StreamRipper::titleOf("StreamTitle='Ann - It's Now';StreamUrl='';"), QString("Ann - It's Now"));
    QCOMPARE(StreamRipper::titleOf("StreamTitle='Caf\xe9';"), QString::fromUtf8("Café"));
    QCOMPARE(StreamRipper::titleOf(QString::fromUtf8("StreamTitle='Café';").toUtf8()), QString::fromUtf8("Café"));
    QCOMPARE(StreamRipper::titleOf("StreamTitle=' - ';"), QString());
    QCOMPARE(StreamRipper::titleOf("StreamTitle='No end'"), QString("No end"));
}

void TestRipper::testFrames() {
    FrameReader::Frame frame;
    QVERIFY(FrameReader::parse("\xff\xfb\x90\x00\x00\x00\x00", &frame));
    QCOMPARE(frame.size, 417);
    QCOMPARE(frame.rate, 44100);
    QVERIFY(FrameReader::parse("\xff\xfb\xb2\x00\x00\x00\x00", &frame)); // 192k, padded
    QCOMPARE(frame.size, 627);
    QVERIFY(FrameReader::parse("\xff\xf3\x80\x00\x00\x00\x00", &frame)); // MPEG 2, 64k at 22050
    QCOMPARE(frame.size, 208);
    QCOMPARE(frame.samples, 576);
    QVERIFY(!FrameReader::parse("\xff\xff\xff\xff\xff\xff\xff", &frame));

    // Joined in the middle of a frame, a byte at a time, with noise in between
    FrameReader reader;
    QByteArray out, bytes;
    const QByteArray good = mp3(5, 'a');
    const QByteArray sent = good.mid(100) + "noise\xff\xfb noise" + good;
    for (const char c : sent) {
        reader.add(QByteArray(1, c));
        while (reader.next(&frame, &bytes)) out += bytes;
    }
    QCOMPARE(out, mp3(9, 'a'));
}

void TestRipper::testSongs() {
    FakeStation server;
    server.shows = {{{mp3(100, 'a'), "Ann - One"}, {mp3(100, 'b'), "Bob - It's Two?"}, {mp3(100, 'c'), "Three"}}};
    StreamRipper ripper;
    ripper.start(station(server), options());
    QCOMPARE(ripper.state(), StreamRipper::Connecting);
    QTRY_COMPARE(ripper.files().size(), 3);
    QTRY_VERIFY(ripper.bytes() > 124000);
    QVERIFY(server.request.startsWith("GET /live HTTP/1.0\r\n"));
    QVERIFY(server.request.contains("Icy-MetaData: 1"));
    QCOMPARE(ripper.nowPlaying(), QString("Three"));
    QSignalSpy finished(&ripper, &StreamRipper::finished);
    ripper.stop();
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(ripper.state(), StreamRipper::Done);

    QCOMPARE(QFileInfo(ripper.folder()).dir().dirName(), QString("Test-FM"));
    QCOMPARE(names(ripper), QStringList({"01 Ann - One (cut off).mp3", "02 Bob - It's Two-.mp3", "03 Three (cut off).mp3"}));
    // Every sound byte is there, unchanged and in order, between the tags.
    QByteArray sound;
    for (const auto &file : ripper.files()) {
        QCOMPARE(file.state, StreamRipper::File::Saved);
        QByteArray all = contents(file.path);
        QVERIFY(all.startsWith("ID3"));
        all.remove(0, all.indexOf(QByteArray("\xff\xfb\x90\x00", 4)));
        all.chop(128); // ID3v1
        QCOMPARE(all.size() % 417, 0);
        sound += all;
    }
    QByteArray sent = mp3(100, 'a') + mp3(100, 'b') + mp3(100, 'c');
    QVERIFY(sent.startsWith(sound));
    QVERIFY(sent.size() - sound.size() <= 2 * 417);

    const MediaTags tags = TagMetadata::readTags(ripper.files()[1].path);
    QCOMPARE(tags.artist, QString("Bob"));
    QCOMPARE(tags.title, QString("It's Two?"));
    QCOMPARE(tags.album, "Test/FM " + QDate::currentDate().toString("yyyy-MM-dd"));
    QCOMPARE(tags.genre, QString("jazz, smooth"));
    QCOMPARE(tags.comment, server.url());
    QCOMPARE(tags.track, 2);
    QCOMPARE(TagMetadata::readTags(ripper.files()[2].path).artist, QString("Test/FM"));

    // Again in the same minute
    const QString before = ripper.folder();
    server.visits = 0;
    ripper.start(station(server), options());
    QTRY_VERIFY(!ripper.folder().isEmpty());
    QVERIFY(ripper.folder() != before);
}

void TestRipper::testLeavesOutCutSongs() {
    FakeStation server;
    server.shows = {{{mp3(100, 'a'), "One"}, {mp3(100, 'b'), "Two"}, {mp3(100, 'c'), "Three"}}};
    StreamRipper ripper;
    ripper.start(station(server), options(true, false));
    QTRY_COMPARE(ripper.files().size(), 3);
    QTRY_VERIFY(ripper.bytes() > 124000);
    ripper.stop();
    QTRY_COMPARE(ripper.state(), StreamRipper::Done);
    QCOMPARE(names(ripper), QStringList("02 Two.mp3"));
    QCOMPARE(ripper.files()[0].state, StreamRipper::File::LeftOut);
}

void TestRipper::testLongFile() {
    FakeStation server;
    server.shows = {{{mp3(100, 'a'), "Ann - One"}, {mp3(100, 'b'), "Bob - \"Two\""}}};
    StreamRipper ripper;
    ripper.start(station(server), options(false));
    QTRY_VERIFY(ripper.bytes() > 83000);
    ripper.stop();
    QTRY_COMPARE(ripper.state(), StreamRipper::Done);
    QCOMPARE(names(ripper), QStringList({"Test-FM.cue", "Test-FM.mp3"}));
    CueSheet sheet;
    QVERIFY(loadCueSheetFile(ripper.cueFile(), &sheet));
    QCOMPARE(sheet.tracks.size(), 2);
    QCOMPARE(sheet.tracks[0].audioFile, ripper.files()[0].path);
    QCOMPARE(sheet.tracks[0].startMs, qint64(0));
    QCOMPARE(sheet.tracks[1].performer, QString("Bob"));
    QCOMPARE(sheet.tracks[1].title, QString("'Two'"));
    QVERIFY(qAbs(sheet.tracks[1].startMs - 2612) < 100);
}

void TestRipper::testNoTitles() {
    FakeStation server;
    server.titles = false;
    server.shows = {{{mp3(100, 'a'), {}}}};
    StreamRipper ripper;
    ripper.start(station(server), options());
    QTRY_VERIFY(ripper.bytes() > 41000);
    QVERIFY(!ripper.perSong());
    ripper.stop();
    QTRY_COMPARE(ripper.state(), StreamRipper::Done);
    QCOMPARE(names(ripper), QStringList("Test-FM.mp3"));
    QVERIFY(!ripper.files()[0].cut);
}

void TestRipper::testAac() {
    FakeStation server;
    server.type = "audio/aacp";
    server.shows = {{{adts(200), "Ann - One"}, {adts(200), "Bob - Two"}, {adts(200), "Three"}}};
    StreamRipper ripper;
    ripper.start(station(server), options());
    QTRY_COMPARE(ripper.files().size(), 3);
    QTRY_VERIFY(ripper.bytes() > 64000);
    ripper.stop();
    QTRY_COMPARE(ripper.state(), StreamRipper::Done);
    QCOMPARE(names(ripper), QStringList({"01 Ann - One (cut off).m4a", "02 Bob - Two.m4a", "03 Three (cut off).m4a"}));
    const QString second = ripper.files()[1].path;
    QCOMPARE(TagMetadata::readTags(second).artist, QString("Bob"));
    QVERIFY(qAbs(TagMetadata::mediaLengthMs(second) - 4644) < 100);
    // The same sound, without the ADTS headers
    QVERIFY(contents(second).contains(adts(1).mid(7) + QByteArray(101, 1) + QByteArray(102, 2)));
}

void TestRipper::testOgg() {
    FakeStation server;
    server.type = "application/ogg";
    server.titles = false;
    const QByteArray sound = "OggS" + QByteArray(50000, 'x');
    server.shows = {{{sound, {}}}};
    StreamRipper ripper;
    ripper.start(station(server), options());
    QTRY_COMPARE(ripper.bytes(), qint64(sound.size()));
    ripper.stop();
    QTRY_COMPARE(ripper.state(), StreamRipper::Done);
    QCOMPARE(names(ripper), QStringList("Test-FM.ogg"));
    QCOMPARE(contents(ripper.files()[0].path), sound);
}

void TestRipper::testChunkedAndRedirect() {
    FakeStation server;
    server.status = "HTTP/1.1 200 OK";
    server.chunked = true;
    server.shows = {{{mp3(100, 'a'), "One"}, {mp3(100, 'b'), "Two"}}};
    FakeStation door;
    door.status = "HTTP/1.1 302 Found";
    door.extra = "Location: " + server.url("/real?x=1").toUtf8() + "\r\n";
    StreamRipper ripper;
    ripper.start(station(door), options());
    QTRY_COMPARE(ripper.nowPlaying(), QString("Two"));
    QTRY_VERIFY(ripper.bytes() > 83000);
    QVERIFY(server.request.startsWith("GET /real?x=1 "));
}

void TestRipper::testPlaylistAddress() {
    FakeStation server;
    server.shows = {{{mp3(100, 'a'), "One"}}};
    FakeStation list;
    list.status = "HTTP/1.0 200 OK";
    list.type = "audio/x-scpls";
    list.titles = false;
    list.shows = {{{"[playlist]\r\nFile1=" + server.url().toUtf8() + "\r\n", {}}}, {}};
    StreamRipper ripper;
    ripper.start(station(list), options());
    QTRY_COMPARE(ripper.nowPlaying(), QString("One"));

    list.visits = 0;
    list.type = "application/vnd.apple.mpegurl";
    list.shows = {{{"#EXTM3U\n#EXT-X-VERSION:3\n", {}}}, {}};
    ripper.start(station(list), options());
    QTRY_VERIFY(ripper.error().contains("HLS"));
}

void TestRipper::testReconnects() {
    FakeStation server;
    server.shows = {{{mp3(100, 'a'), "One"}, {mp3(100, 'b'), "Two"}}, {{mp3(100, 'c'), "Two"}, {mp3(100, 'd'), "Three"}}};
    StreamRipper ripper;
    ripper.start(station(server), options());
    QTRY_COMPARE(ripper.state(), StreamRipper::Lost);
    QTRY_COMPARE_WITH_TIMEOUT(ripper.nowPlaying(), QString("Three"), 8000);
    QCOMPARE(ripper.state(), StreamRipper::Recording);
    QTRY_VERIFY(ripper.bytes() > 165000);
    ripper.stop();
    QTRY_COMPARE(ripper.state(), StreamRipper::Done);
    QCOMPARE(names(ripper), QStringList({"01 One (cut off).mp3", "02 Two (cut off).mp3", "03 Two (cut off).mp3", "04 Three (cut off).mp3"}));
}

void TestRipper::testErrors() {
    StreamRipper ripper;
    const auto errorOf = [&](const QString &url) {
        ripper.start({"X", url, {}}, options());
        return QTest::qWaitFor([&] { return ripper.state() == StreamRipper::Idle; }, 5000) ? ripper.error() : QString();
    };
    QCOMPARE(errorOf("http://127.0.0.1:1/"), QString("Cannot reach the station"));
    QCOMPARE(errorOf("file:///etc/passwd"), QString("The station's address is not valid"));
    FakeStation server;
    server.status = "HTTP/1.0 404 Not Found";
    QCOMPARE(errorOf(server.url()), QString("The station is not at this address any more"));
    server.status = "HTTP/1.0 200 OK";
    server.type = "text/html";
    QCOMPARE(errorOf(server.url()), QString("This address is a web page, not a station"));
    server.type = "audio/mpeg";
    server.titles = false;
    server.visits = 0;
    server.shows = {{{QByteArray(300000, 'x'), {}}}};
    QCOMPARE(errorOf(server.url()), QString("This station's sound format cannot be recorded"));
    FakeStation loop;
    loop.status = "HTTP/1.0 301 Moved";
    loop.extra = "Location: /live\r\n";
    QCOMPARE(errorOf(loop.url()), QString("The station's address leads in circles"));
    QVERIFY(!QFileInfo::exists(m_dir->path() + "/rips"));
}

void TestRipper::testDiskError() {
    FakeStation server;
    server.shows = {{{mp3(100, 'a'), "One"}}};
    StreamRipper ripper;
    StreamRipper::Options o = options();
    o.folder = "/proc/nothing";
    ripper.start(station(server), o);
    QTRY_VERIFY(ripper.error().startsWith("Cannot make the folder"));
    QCOMPARE(ripper.state(), StreamRipper::Idle);
}

void TestRipper::testStopsByItself() {
    FakeStation server;
    server.shows = {{{mp3(100, 'a'), "One"}}};
    StreamRipper ripper;
    StreamRipper::Options o = options();
    o.seconds = 1;
    ripper.start(station(server), o);
    QTRY_COMPARE_WITH_TIMEOUT(ripper.state(), StreamRipper::Done, 6000);
    QVERIFY(ripper.error().isEmpty());
}

void TestRipper::testDestroyedWhileRecording() {
    FakeStation server;
    server.shows = {{{mp3(100, 'a'), "One"}}};
    QString folder;
    {
        StreamRipper ripper;
        ripper.start(station(server), options());
        QTRY_VERIFY(ripper.bytes() > 40000);
        folder = ripper.folder();
    }
    QCOMPARE(QDir(folder).entryList(QDir::Files), QStringList("01 One (cut off).mp3"));
    QCOMPARE(TagMetadata::readTags(folder + "/01 One (cut off).mp3").title, QString("One"));
}

void TestRipper::testPanel() {
    FakeStation server;
    server.shows = {{}, {{mp3(100, 'a'), "One"}, {mp3(100, 'b'), "Two"}}};
    RipperPanel panel;
    panel.show();
    QVERIFY(!panel.m_record->isEnabled());
    QVERIFY(panel.m_folder->text().startsWith("~/"));
    QVERIFY(panel.m_folder->text().endsWith("/StreamRipper"));
    panel.m_folder->setText("~/rips/../here");
    emit panel.m_folder->editingFinished();
    QCOMPARE(panel.m_folder->text(), QString("~/here"));
    panel.setStation(station(server), "MP3 128k");
    QTRY_COMPARE(server.visits, 1); // asked for titles
    QTest::qWait(50);
    QVERIFY(panel.m_songs->isEnabled());
    QCOMPARE(panel.m_line->text(), QString("MP3 128k, saved exactly as the station sends it"));

    QSignalSpy listen(&panel, &RipperPanel::listenRequested);
    QSignalSpy play(&panel, &RipperPanel::playRequested);
    panel.m_record->click();
    QCOMPARE(listen.size(), 1);
    QTRY_COMPARE(panel.m_line->text(), QString("Now: Two"));
    QVERIFY(panel.m_stop->isVisible());
    QCOMPARE(panel.m_files->topLevelItem(0)->text(0), QString("02 Two"));
    // Looking at another station does not disturb it.
    panel.setStation({"Other", "http://127.0.0.1:1/", {}}, {});
    QVERIFY(panel.ripper()->isLive());
    QCOMPARE(panel.m_name->text(), QString("Test/FM"));
    panel.m_stop->click();
    QTRY_VERIFY(panel.m_finished->isVisible());
    QVERIFY(panel.ripper()->folder().startsWith(m_dir->path() + "/here/Test-FM/"));
    QCOMPARE(panel.m_files->topLevelItem(0)->text(0), QString("01 One (cut off).mp3"));
    panel.m_play->click();
    QCOMPARE(play[0][0].toStringList().size(), 2);
    panel.m_again->click();
    QCOMPARE(panel.m_name->text(), QString("Record Other"));

    // The choices are there the next time.
    panel.m_long->click();
    panel.m_listen->click();
    RipperPanel next;
    QVERIFY(next.m_long->isChecked());
    QVERIFY(!next.m_listen->isChecked());
    QCOMPARE(next.m_folder->text(), QString("~/here"));
}

void TestRipper::testPanelNoTitles() {
    FakeStation server;
    server.titles = false;
    server.shows = {{{mp3(10, 'a'), {}}}};
    RipperPanel panel;
    panel.show();
    panel.setStation(station(server), {});
    QTRY_VERIFY(!panel.m_songs->isEnabled());
    QVERIFY(panel.m_line->text().contains("no song titles"));
    panel.setStation({"Other", "http://127.0.0.1:1/", {}}, {});
    QVERIFY(panel.m_songs->isEnabled());
}

QTEST_MAIN(TestRipper)
#include "test_stream_ripper.moc"
