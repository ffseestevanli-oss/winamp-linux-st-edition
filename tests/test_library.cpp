#include <QtTest>
#include <QBuffer>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTabBar>
#include <QListWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <attachedpictureframe.h>
#include <id3v2tag.h>
#include <mpegfile.h>
#include "../src/album_grid.h"
#include "../src/cover_art.h"
#include "../src/library_view.h"
#include "../src/media_index.h"
#include "../src/radio.h"
#include "../src/ripper_panel.h"
#include "../src/tag_metadata.h"

class TestLibrary : public QObject {
    Q_OBJECT
private slots:
    void init();
    void testScanReadsTags();
    void testScanSkipsUnchangedFiles();
    void testSavedLibrary();
    void testRescanFindsChanges();
    void testUnpluggedFolderKeepsTracks();
    void testDamagedCacheIsIgnored();
    void testRemovingAFolder();
    void testRefreshAfterTagEdit();
    void testAlbumKeys();
    void testGroupsAndShuffle();
    void testFolderCollect();
    void testBottomBarIsOneRow();
    void testTree();
    void testPlaylistFiles();
    void testSkinButtons();
    void testStationsFromJson();
    void testRadio();
    void testRadioServerDown();
    void testCoverSources();
    void testCoverLoader();
    void testAlbumCoverGrid();
    void testArtistAlbums();

private:
    QString addSong(const QString &name, const QString &artist, const QString &album,
                    const QString &genre, int track = 0);
    void scan(MediaIndex &index);
    void addPicture(const QString &name, const QColor &color, const QSize &size = {40, 40});
    void embedPicture(const QString &path, const QColor &color);
    QString cache() const { return m_dir->filePath("library.cache"); }
    QString music() const { return m_dir->filePath("Music"); }

    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestLibrary::init() {
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    QVERIFY(QDir().mkpath(music()));
}

// 128 kbit/s MPEG-1 Layer III frames of silence: 417 bytes and 26 ms each.
QString TestLibrary::addSong(const QString &name, const QString &artist, const QString &album,
                             const QString &genre, int track) {
    const QString path = music() + '/' + name;
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return {};
    for (int i = 0; i < 100; ++i)
        file.write(QByteArray("\xFF\xFB\x90\x40", 4) + QByteArray(413, '\0'));
    file.close();
    MediaTags tags;
    tags.title = QFileInfo(name).completeBaseName().toUpper();
    tags.artist = artist;
    tags.album = album;
    tags.genre = genre;
    tags.track = track;
    return TagMetadata::writeTags(path, tags) ? path : QString();
}

void TestLibrary::scan(MediaIndex &index) {
    QSignalSpy finished(&index, &MediaIndex::scanFinished);
    if (index.folders() == QStringList{music()})
        index.rescan();
    else
        index.setFolders({music()});
    QVERIFY(finished.wait(10000));
}

void TestLibrary::testScanReadsTags() {
    addSong("b/two.mp3", "Ann", "First", "Rock", 2);
    addSong("a/one.mp3", "Bob", "Second", "Jazz", 1);
    QFile notes(music() + "/notes.txt");
    QVERIFY(notes.open(QIODevice::WriteOnly));
    notes.close();
    QFile broken(music() + "/broken.flac");
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write("not audio");
    broken.close();

    const auto tracks = scanMedia({music()});
    QCOMPARE(tracks.size(), 3);
    QCOMPARE(tracks[0].playlistTitle(), QString("Bob - ONE"));
    QCOMPARE(tracks[0].genre, QString("Jazz"));
    QCOMPARE(tracks[0].track, 1);
    QVERIFY(qAbs(tracks[0].lengthMs - 2612) < 60);
    QCOMPARE(tracks[1].album, QString("First"));
    QCOMPARE(tracks[2].playlistTitle(), QString("broken"));
}

void TestLibrary::testScanSkipsUnchangedFiles() {
    addSong("one.mp3", "Ann", "First", "Rock");
    auto known = scanMedia({music()});
    known[0].title = "Kept from before";
    QCOMPARE(scanMedia({music()}, known)[0].title, QString("Kept from before"));
    known[0].modifiedMs -= 1000;
    QCOMPARE(scanMedia({music()}, known)[0].title, QString("ONE"));
}

void TestLibrary::testSavedLibrary() {
    addSong("one.mp3", "Ann", "First", "Rock", 7);
    {
        MediaIndex index(cache());
        QVERIFY(!index.load());
        scan(index);
        QCOMPARE(index.tracks().size(), 1);
    }
    MediaIndex again(cache());
    QVERIFY(again.load());
    QCOMPARE(again.folders(), QStringList{music()});
    QCOMPARE(again.tracks().size(), 1);
    QCOMPARE(again.tracks()[0].artist, QString("Ann"));
    QCOMPARE(again.tracks()[0].track, 7);
    QVERIFY(again.find(music() + "/one.mp3"));
    QVERIFY(!again.find(music() + "/two.mp3"));
}

void TestLibrary::testRescanFindsChanges() {
    const QString one = addSong("one.mp3", "Ann", "First", "Rock");
    MediaIndex index(cache());
    scan(index);
    addSong("two.mp3", "Bob", "First", "Rock");
    QVERIFY(QFile::remove(one));
    scan(index);
    QCOMPARE(index.tracks().size(), 1);
    QCOMPARE(index.tracks()[0].artist, QString("Bob"));

    QSignalSpy changed(&index, &MediaIndex::tracksChanged);
    scan(index);
    QCOMPARE(changed.count(), 0);
}

void TestLibrary::testUnpluggedFolderKeepsTracks() {
    addSong("one.mp3", "Ann", "First", "Rock");
    MediaIndex index(cache());
    scan(index);
    QVERIFY(QDir().rename(music(), music() + ".away"));
    scan(index);
    QCOMPARE(index.tracks().size(), 1);
}

void TestLibrary::testDamagedCacheIsIgnored() {
    addSong("one.mp3", "Ann", "First", "Rock");
    {
        MediaIndex index(cache());
        scan(index);
    }
    QFile file(cache());
    QVERIFY(file.resize(file.size() - 10));
    MediaIndex index(cache());
    QVERIFY(!index.load());
    QVERIFY(index.tracks().isEmpty());
}

void TestLibrary::testRemovingAFolder() {
    addSong("one.mp3", "Ann", "First", "Rock");
    MediaIndex index(cache());
    scan(index);
    index.setFolders({});
    QVERIFY(index.tracks().isEmpty());
    QTRY_VERIFY(!index.isScanning());
    QVERIFY(index.tracks().isEmpty());
}

void TestLibrary::testRefreshAfterTagEdit() {
    const QString one = addSong("one.mp3", "Ann", "First", "Rock");
    MediaIndex index(cache());
    scan(index);
    MediaTags tags;
    tags.artist = "Cleo";
    QVERIFY(TagMetadata::writeTags(one, tags));
    index.refreshFile(one);
    QCOMPARE(index.find(one)->artist, QString("Cleo"));
}

void TestLibrary::testAlbumKeys() {
    LibraryTrack a, b;
    a.album = b.album = "Greatest Hits";
    a.path = "/m/Ann/x.mp3";
    b.path = "/m/Bob/x.mp3";
    QVERIFY(a.albumKey() != b.albumKey());
    a.path = "/m/Ann/CD 1/x.mp3";
    b.path = "/m/Ann/CD 2/x.mp3";
    QCOMPARE(a.albumKey(), b.albumKey());
    b.path = "/elsewhere/x.mp3";
    a.albumArtist = "Ann";
    b.albumArtist = "ann";
    QCOMPARE(a.albumKey(), b.albumKey());
}

void TestLibrary::testGroupsAndShuffle() {
    addSong("1.mp3", "Ann", "First", "Rock");
    addSong("2.mp3", "ann", "First", "Rock");
    addSong("3.mp3", "Bob", "Second", "Jazz");
    addSong("4.mp3", "", "", "");
    MediaIndex index(cache());
    LibraryView view(&index);
    scan(index);
    QSignalSpy play(&view, &LibraryView::playRequested);
    const auto sent = [&play](int call) {
        return play.at(call).at(0).value<QVector<LibraryTrack>>().size();
    };

    QCOMPARE(view.m_model->rowCount(), 4);
    QVERIFY(!view.m_shuffle->isEnabled());
    view.m_shuffleAll->click();
    QCOMPARE(sent(0), 4);
    QCOMPARE(play.at(0).at(2).toBool(), true);

    view.m_tabs->setCurrentIndex(LibraryView::Artists);
    QCOMPARE(view.m_groupList->count(), 3); // Ann, Bob, unknown
    QCOMPARE(view.m_groupList->item(0)->text(), QString("Ann (2)"));
    QCOMPARE(view.m_groupList->item(2)->text(), QString("Unknown artist (1)"));

    view.m_tabs->setCurrentIndex(LibraryView::Albums);
    QCOMPARE(view.m_groupList->item(0)->text(), QString("First - Ann (2)"));
    view.m_groupList->setCurrentRow(1);
    QCOMPARE(view.m_shuffle->text(), QString("Shuffle album"));

    view.m_tabs->setCurrentIndex(LibraryView::Genres);
    QVERIFY(!view.m_shuffle->isEnabled());
    view.m_groupList->setCurrentRow(1);
    QCOMPARE(view.m_shuffle->text(), QString("Shuffle genre"));
    QCOMPARE(view.m_model->rowCount(), 2);
    view.m_shuffle->click();
    QCOMPARE(sent(1), 2);
    view.m_groupList->selectAll();
    QCOMPARE(view.m_shuffle->text(), QString("Shuffle 3 genres"));

    // On a phone, choosing a group opens its songs in place of the list.
    view.setCompact(true);
    view.m_tabs->setCurrentIndex(LibraryView::Artists);
    QVERIFY(view.m_trackPane->isHidden() && !view.m_groupPane->isHidden() && view.m_back->isHidden());
    view.m_groupList->setCurrentRow(0);
    emit view.m_groupList->itemClicked(view.m_groupList->item(0));
    QVERIFY(!view.m_trackPane->isHidden() && view.m_groupPane->isHidden() && !view.m_back->isHidden());
    QVERIFY(view.m_back->text().endsWith("Ann"));
    QCOMPARE(view.m_model->rowCount(), 2);
    view.m_back->click();
    QVERIFY(view.m_trackPane->isHidden() && !view.m_groupPane->isHidden());
    view.m_allGroups->click();
    QVERIFY(!view.m_trackPane->isHidden());
    QVERIFY(view.m_back->text().endsWith("Artists"));
    view.setCompact(false);
    QVERIFY(!view.m_trackPane->isHidden() && !view.m_groupPane->isHidden() && view.m_back->isHidden());

    view.m_tabs->setCurrentIndex(LibraryView::Tracks);
    view.m_search->setText("jazz bob");
    QCOMPARE(view.m_model->rowCount(), 1);
    QCOMPARE(view.m_shuffleAll->text(), QString("Shuffle results"));
    view.m_shuffleAll->click();
    QCOMPARE(sent(2), 1);
}

void TestLibrary::testFolderCollect() {
    addSong("a/1.mp3", "Ann", "First", "Rock");
    addSong("b/2.mp3", "Bob", "Second", "Jazz");
    MediaIndex index(cache());
    int found = -1;
    index.collect({music() + "/a"}, [&found](const QVector<LibraryTrack> &tracks) {
        found = tracks.size();
    });
    QTRY_COMPARE(found, 1);
}

void TestLibrary::addPicture(const QString &name, const QColor &color, const QSize &size) {
    QImage image(size, QImage::Format_RGB32);
    image.fill(color);
    const QString path = music() + '/' + name;
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QVERIFY(image.save(path));
}

void TestLibrary::embedPicture(const QString &path, const QColor &color) {
    QImage image(600, 600, QImage::Format_RGB32);
    image.fill(color);
    QByteArray png;
    QBuffer buffer(&png);
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QVERIFY(image.save(&buffer, "PNG"));
    TagLib::MPEG::File file(QFile::encodeName(path).constData());
    auto *frame = new TagLib::ID3v2::AttachedPictureFrame;
    frame->setMimeType("image/png");
    frame->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
    frame->setPicture(TagLib::ByteVector(png.constData(), png.size()));
    file.ID3v2Tag(true)->addFrame(frame);
    QVERIFY(file.save());
}

static QTreeWidgetItem *entry(QTreeWidget *tree, const QString &name) {
    return tree->findItems(name, Qt::MatchExactly | Qt::MatchRecursive).value(0);
}

void TestLibrary::testTree() {
    addSong("1.mp3", "Ann", "First", "Rock");
    MediaIndex index(cache());
    LibraryView view(&index);
    scan(index);
    view.show();
    QVERIFY(view.m_treePane->isVisible());
    QVERIFY(!view.m_tabs->isVisible());
    QCOMPARE(view.m_tree->currentItem()->text(0), QString("All tracks"));
    view.m_tree->setCurrentItem(entry(view.m_tree, "Albums"));
    QCOMPARE(view.tab(), LibraryView::Albums);
    view.m_tabs->setCurrentIndex(LibraryView::Genres);
    QCOMPARE(view.m_tree->currentItem()->text(0), QString("Genres"));
    QVERIFY(!entry(view.m_tree, "Video"));

    view.m_tree->setCurrentItem(entry(view.m_tree, "Devices"));
    QVERIFY(!view.m_play->isVisible());
    auto *help = new QLabel("help");
    view.setDevicesPage(help);
    QTRY_VERIFY(help->isVisible());
    auto *page = new QLabel("phone");
    view.m_tree->setCurrentItem(entry(view.m_tree, "All tracks"));
    view.addDevice("serial", "Pixel", page);
    QCOMPARE(view.tab(), LibraryView::Tracks); // a new phone does not take over another page
    view.m_tree->setCurrentItem(entry(view.m_tree, "Devices"));
    QTRY_VERIFY(page->isVisible());            // with one phone, Devices shows it
    view.m_tree->setCurrentItem(entry(view.m_tree, "Pixel"));
    QCOMPARE(view.tab(), LibraryView::Devices);
    QTRY_VERIFY(page->isVisible());
    view.m_tabs->setCurrentIndex(LibraryView::Tracks);
    view.m_tabs->setCurrentIndex(LibraryView::Devices);
    QCOMPARE(view.m_tree->currentItem()->text(0), QString("Pixel"));
    auto *newer = new QLabel("newer");
    view.addDevice("serial", "My Pixel", newer);
    QVERIFY(entry(view.m_tree, "My Pixel"));
    QTRY_VERIFY(newer->isVisible());
    view.removeDevice("serial");
    QVERIFY(!entry(view.m_tree, "My Pixel"));
    QCOMPARE(view.m_tree->currentItem()->text(0), QString("Devices"));
    QTRY_VERIFY(help->isVisible());
    auto *back = new QLabel("back");
    view.addDevice("serial", "Pixel", back);
    QTRY_VERIFY(back->isVisible());            // someone was waiting for it
    view.removeDevice("serial");
    view.setTree(false);
    view.m_tabs->setCurrentIndex(LibraryView::Playlists);
    view.setCompact(true); // the page goes with its tab
    QVERIFY(view.tab() != LibraryView::Playlists);
    QVERIFY(view.m_tabs->isTabVisible(LibraryView::Radio));
    view.setCompact(false);
    QVERIFY(view.m_tabs->isVisible());
    QVERIFY(!view.m_treePane->isVisible());
}

void TestLibrary::testPlaylistFiles() {
    addSong("1.mp3", "Ann", "First", "Rock");
    QVERIFY(QDir().mkpath(music() + "/lists"));
    for (const char *name : {"/lists/Party.m3u", "/lists/calm.pls", "/lists/notes.txt"}) {
        QFile file(music() + name);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    MediaIndex index(cache());
    LibraryView view(&index);
    scan(index);
    view.show();
    QSignalSpy asked(&view, &LibraryView::playlistRequested);
    view.m_tabs->setCurrentIndex(LibraryView::Playlists);
    QTRY_COMPARE(view.m_playlistView->count(), 2);
    QCOMPARE(view.m_playlistView->item(0)->text(), QString("calm"));
    QVERIFY(!view.m_play->isEnabled());
    view.m_playlistView->setCurrentRow(1);
    view.m_play->click();
    view.m_enqueue->click();
    QCOMPARE(asked.size(), 2);
    QCOMPARE(asked[0][0].toString(), music() + "/lists/Party.m3u");
    QVERIFY(asked[0][1].toBool());
    QVERIFY(!asked[1][1].toBool());
    view.m_search->setText("cal");
    QVERIFY(view.m_playlistView->item(1)->isHidden());
    QVERIFY(!view.m_play->isEnabled());
}

void TestLibrary::testSkinButtons() {
    // genex.bmp of a red skin: the raised button on top, the pressed one below
    QImage sheet(130, 75, QImage::Format_RGB32);
    sheet.fill(Qt::red);
    for (int y = 15; y < 30; ++y)
        for (int x = 0; x < 47; ++x) sheet.setPixelColor(x, y, Qt::blue);
    sheet.setPixelColor(54, 0, Qt::white);
    QVERIFY(sheet.save(m_dir->filePath("genex.bmp")));
    AppTheme theme;
    theme.button = Qt::green;
    theme.buttonText = Qt::black;
    WinampBitmaps::instance().basePath = m_dir->path();
    const SkinButtonLook skinned = SkinButtonLook::fromClassicSkin(theme);
    WinampBitmaps::instance().basePath = music(); // a skin without genex.bmp
    const SkinButtonLook older = SkinButtonLook::fromClassicSkin(theme);
    WinampBitmaps::instance().basePath.clear();

    SkinButton button;
    button.resize(80, 22);
    const auto color = [&button] { return button.grab().toImage().pixelColor(10, 10); };
    button.setLook(skinned);
    QCOMPARE(color(), QColor(Qt::red));
    button.setDown(true);
    QCOMPARE(color(), QColor(Qt::blue));
    button.setDown(false);
    button.setLook(older);
    QCOMPARE(color(), QColor(Qt::green));
}

// What Radio Browser answers, with an HLS station, a repeated one and a bad address
static const QByteArray stationsJson = R"([
 {"stationuuid":"a-1","name":" Jazz\n One ","url":"http://x.example/listen.pls","url_resolved":"http://x.example/jazz",
  "tags":"jazz,smooth,,blues,soul","countrycode":"US","codec":"MP3","bitrate":128,"hls":0},
 {"stationuuid":"a-2","name":"HLS","url":"http://x.example/a.m3u8","url_resolved":"http://x.example/a.m3u8","hls":1},
 {"stationuuid":"a-3","name":"Again","url":"http://x.example/jazz","url_resolved":"","hls":0},
 {"stationuuid":"a-4","name":"File","url":"file:///etc/passwd","url_resolved":"","hls":0},
 {"stationuuid":"a-5","name":"","url":"https://y.example/s","url_resolved":"","codec":"UNKNOWN","bitrate":0,"hls":0}])";

void TestLibrary::testStationsFromJson() {
    bool ok = false;
    const auto stations = RadioStation::fromJson(stationsJson, &ok);
    QVERIFY(ok);
    QCOMPARE(stations.size(), 2);
    QCOMPARE(stations[0].name, QString("Jazz One"));
    QCOMPARE(stations[0].url, QString("http://x.example/jazz"));
    QCOMPARE(stations[0].genre, QString("jazz, smooth, blues"));
    QCOMPARE(stations[0].format(), QString("MP3 128k"));
    QCOMPARE(stations[1].name, QString("y.example"));
    QCOMPARE(stations[1].format(), QString());
    RadioStation::fromJson("<html>", &ok);
    QVERIFY(!ok);
}

void TestLibrary::testRadio() {
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QStringList asked;
    connect(&server, &QTcpServer::newConnection, &server, [&] {
        QTcpSocket *socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, socket, [&asked, socket] {
            asked << QString::fromLatin1(socket->readLine()).section(' ', 1, 1);
            socket->readAll();
            socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: "
                          + QByteArray::number(stationsJson.size()) + "\r\n\r\n" + stationsJson);
            socket->disconnectFromHost();
        });
    });
    qputenv("WINAMP_RADIO_SERVER", "http://127.0.0.1:" + QByteArray::number(server.serverPort()));
    MediaIndex index(cache());
    LibraryView view(&index);
    qunsetenv("WINAMP_RADIO_SERVER");
    view.show();
    view.m_search->setText("ann");
    QTest::qWait(20);
    QVERIFY(asked.isEmpty()); // nothing goes out before the page is opened

    view.m_tabs->setCurrentIndex(LibraryView::Radio);
    QVERIFY(view.m_search->text().isEmpty());
    QTRY_COMPARE(view.m_radio->m_list->topLevelItemCount(), 2);
    QCOMPARE(view.m_status->text(), QString("2 stations"));
    QVERIFY(asked[0].startsWith("/json/stations/search?hidebroken=true&order=clickcount&reverse=true"));
    QVERIFY(!view.m_play->isEnabled());

    view.m_radio->m_genres->setCurrentRow(1);
    view.m_search->setText("r&b +1");
    QTRY_VERIFY(asked.last().contains("name=r%26b%20%2B1&tag=alternative"));
    QTRY_COMPARE(view.m_status->text(), QString("2 stations"));

    QSignalSpy played(&view, &LibraryView::stationsRequested);
    view.m_radio->m_list->topLevelItem(0)->setSelected(true);
    QVERIFY(view.m_play->isEnabled());
    view.m_play->click();
    QCOMPARE(played.size(), 1);
    const auto tracks = played[0][0].value<QVector<LibraryTrack>>();
    QCOMPARE(tracks.size(), 1);
    QCOMPARE(tracks[0].title, QString("Jazz One"));
    QCOMPARE(tracks[0].path, QString("http://x.example/jazz"));

    RipperPanel *ripper = view.m_radio->ripper();
    QVERIFY(ripper->isHidden());
    QVERIFY(view.m_rip->isVisible());
    QCOMPARE(view.m_rip->text(), QString("Stream Ripper"));
    view.m_rip->click();
    QVERIFY(ripper->isVisible());
    view.m_rip->click();
    QVERIFY(ripper->isHidden());
    QTRY_COMPARE(asked.last(), QString("/json/url/a-1"));

    view.m_tabs->setCurrentIndex(LibraryView::Tracks);
    QCOMPARE(view.m_search->text(), QString("ann"));
    QVERIFY(!view.m_rip->isVisible());
}

void TestLibrary::testRadioServerDown() {
    RadioView view("http://127.0.0.1:1");
    view.open();
    QTRY_COMPARE(view.status(), QString("Cannot reach the station list"));
}

void TestLibrary::testCoverSources() {
    const QString plain = addSong("plain/1.mp3", "Ann", "None", "Rock");
    QVERIFY(CoverArt::load({plain}, 64).isNull());

    const QString disc = addSong("set/CD 1/1.mp3", "Ann", "Set", "Rock");
    addPicture("set/back.png", Qt::black);
    QVERIFY(CoverArt::folderPicture(disc).isEmpty());
    addPicture("set/Folder.png", Qt::green);
    addPicture("set/Cover.PNG", Qt::blue, {100, 50});
    QCOMPARE(QFileInfo(CoverArt::folderPicture(disc)).fileName(), QString("Cover.PNG"));
    const QImage wide = CoverArt::load({disc}, 64);
    QCOMPARE(wide.size(), QSize(50, 50));
    QCOMPARE(wide.pixelColor(25, 25), QColor(Qt::blue));

    // The picture in the song wins over the one in its folder, and is reduced.
    embedPicture(disc, Qt::red);
    const QImage embedded = CoverArt::load({plain, disc}, 64);
    QCOMPARE(embedded.size(), QSize(64, 64));
    QCOMPARE(embedded.pixelColor(32, 32), QColor(Qt::red));

    // A damaged picture falls through to the next source.
    QFile broken(music() + "/plain/cover.jpg");
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write("not a picture");
    broken.close();
    QCOMPARE(CoverArt::load({plain, disc}, 64).pixelColor(32, 32), QColor(Qt::red));
}

void TestLibrary::testCoverLoader() {
    const QString song = addSong("a/1.mp3", "Ann", "First", "Rock");
    const QString none = addSong("b/1.mp3", "Bob", "Second", "Rock");
    addPicture("a/cover.png", Qt::red);
    CoverLoader loader;
    QSignalSpy ready(&loader, &CoverLoader::coverReady);
    QVERIFY(loader.cover("a", {song}).isNull());
    QVERIFY(loader.cover("b", {none}).isNull());
    QTRY_COMPARE(ready.count(), 1);
    QCOMPARE(loader.cover("a", {song}).toImage().pixelColor(5, 5), QColor(Qt::red));

    addPicture("a/cover.png", Qt::blue);
    loader.clear();
    QVERIFY(loader.cover("a", {song}).isNull());
    QTRY_COMPARE(ready.count(), 2);
    QCOMPARE(loader.cover("a", {song}).toImage().pixelColor(5, 5), QColor(Qt::blue));
}

void TestLibrary::testAlbumCoverGrid() {
    for (const QString &album : {"A", "B", "C", "D"})
        addSong(album + "/1.mp3", "Ann", album, "Rock");
    addPicture("A/cover.png", Qt::red);
    MediaIndex index(cache());
    LibraryView view(&index);
    view.resize(572, 352);
    scan(index);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    view.m_tabs->setCurrentIndex(LibraryView::Albums);
    AlbumGrid *grid = view.m_groupList;
    QVERIFY(grid->coverMode());
    QCOMPARE(view.m_allGroups->text(), QString("All (4 albums)"));
    QVERIFY(view.m_allGroups->isChecked());

    // Two tiles in a row, the third below the first.
    const auto rect = [grid](int row) { return grid->visualItemRect(grid->item(row)); };
    QTRY_COMPARE(rect(0).top(), rect(1).top());
    QCOMPARE(rect(2).left(), rect(0).left());
    QVERIFY(rect(2).top() > rect(0).top());
    QTRY_COMPARE(grid->viewport()->grab().toImage().pixelColor(rect(0).center()), QColor(Qt::red));

    QTest::mouseClick(grid->viewport(), Qt::LeftButton, {}, rect(1).center());
    QCOMPARE(view.m_model->rowCount(), 1);
    QCOMPARE(view.m_model->tracks()[0].album, QString("B"));
    QCOMPARE(view.m_shuffle->text(), QString("Shuffle album"));
    QVERIFY(!view.m_allGroups->isChecked());
    view.m_allGroups->click();
    QCOMPARE(view.m_model->rowCount(), 4);
    QVERIFY(view.m_allGroups->isChecked());
    view.m_allGroups->click();
    QVERIFY(view.m_allGroups->isChecked());

    view.m_coverToggle->click();
    QVERIFY(!view.albumCovers());
    QVERIFY(!grid->coverMode());
    QVERIFY(rect(1).top() > rect(0).top());
    view.setAlbumCovers(true);
    view.m_tabs->setCurrentIndex(LibraryView::Artists);
    QVERIFY(!grid->coverMode());
    QVERIFY(view.m_allGroups->isVisible());
    QVERIFY(!view.m_coverToggle->isVisible());
}

void TestLibrary::testArtistAlbums() {
    addSong("A/1.mp3", "Ann", "A", "Rock", 1);
    addSong("A/2.mp3", "Ann", "A", "Rock", 2);
    addSong("B/1.mp3", "Ann", "B", "Rock");
    addSong("loose.mp3", "Ann", "", "Rock");
    addSong("C/1.mp3", "Bob", "C", "Rock");
    MediaIndex index(cache());
    LibraryView view(&index);
    view.resize(900, 600);
    scan(index);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    AlbumGrid *albums = view.m_albumPane;
    const auto click = [](AlbumGrid *list, int row) {
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {},
                          list->visualItemRect(list->item(row)).center());
    };
    view.m_tabs->setCurrentIndex(LibraryView::Artists);
    // Every album is there before an artist is chosen.
    QVERIFY(albums->isVisible());
    QCOMPARE(albums->count(), 4);
    QCOMPARE(view.m_allGroups->text(), QString("All (2 artists)"));
    QVERIFY(view.m_allGroups->isChecked());
    click(albums, 2);
    QCOMPARE(view.m_model->tracks()[0].album, QString("C"));
    QCOMPARE(view.m_shuffle->text(), QString("Shuffle album"));
    QVERIFY(!view.m_allGroups->isChecked());
    view.m_allGroups->click();
    QCOMPARE(view.m_model->rowCount(), 5);
    QVERIFY(!view.m_shuffle->isEnabled());

    click(view.m_groupList, 0);
    QCOMPARE(albums->count(), 3);
    QCOMPARE(albums->item(0)->text(), QString("A - Ann (2)"));
    QCOMPARE(albums->item(2)->text(), QString("Unknown album (1)"));
    QCOMPARE(view.m_model->rowCount(), 4);
    QCOMPARE(view.m_shuffle->text(), QString("Shuffle artist"));

    // Tiles keep their size and sit side by side.
    QTRY_COMPARE(albums->gridSize(), QSize(81, 81));
    QTRY_COMPARE(albums->visualItemRect(albums->item(1)).topLeft(), QPoint(81, 0));
    QCOMPARE(albums->verticalScrollBar()->singleStep() * 3, 81);
    click(albums, 0);
    QCOMPARE(view.m_model->rowCount(), 2);
    QCOMPARE(view.m_shuffle->text(), QString("Shuffle album"));
    QSignalSpy play(&view, &LibraryView::playRequested);
    view.m_shuffle->click();
    QCOMPARE(play.at(0).at(0).value<QVector<LibraryTrack>>().size(), 2);

    // The artist is still chosen. Clicking it again lists every album's songs.
    click(view.m_groupList, 0);
    QCOMPARE(view.m_model->rowCount(), 4);
    QVERIFY(albums->selectedItems().isEmpty());
    QCOMPARE(view.m_shuffle->text(), QString("Shuffle artist"));

    click(albums, 1);
    click(view.m_groupList, 1);
    QCOMPARE(albums->count(), 1);
    QCOMPARE(view.m_model->rowCount(), 1);
    QCOMPARE(view.m_model->tracks()[0].artist, QString("Bob"));

    // A new library list must not leave rows that point at other songs.
    click(albums, 0);
    QVERIFY(QFile::remove(music() + "/A/1.mp3"));
    scan(index);
    QCOMPARE(view.m_model->rowCount(), 4);
    QCOMPARE(albums->count(), 4);
    for (const auto tab : {LibraryView::Albums, LibraryView::Tracks, LibraryView::Folders}) {
        view.m_tabs->setCurrentIndex(tab);
        QVERIFY(!albums->isVisible());
        QCOMPARE(albums->count(), 0);
    }

    // Genres works the same way.
    addSong("D/1.mp3", "Bob", "D", "Jazz");
    scan(index);
    view.m_tabs->setCurrentIndex(LibraryView::Genres);
    QVERIFY(albums->isVisible());
    QCOMPARE(albums->count(), 5);
    QCOMPARE(view.m_allGroups->text(), QString("All (2 genres)"));
    click(view.m_groupList, 0);
    QCOMPARE(albums->count(), 1);
    QCOMPARE(view.m_model->tracks()[0].album, QString("D"));
    view.m_allGroups->click();
    QCOMPARE(albums->count(), 5);

    // The album in the corner stays there when the covers change size.
    for (int i = 0; i < 60; ++i)
        addSong(QString("many/%1/1.mp3").arg(i), "Cleo", QString("M%1").arg(i), "Pop");
    scan(index);
    QCOMPARE(albums->count(), 65);
    QCoreApplication::processEvents();
    albums->verticalScrollBar()->setValue(3 * 81);
    const QListWidgetItem *corner = albums->itemAt(40, 40);
    QVERIFY(corner && corner != albums->item(0));
    view.setPaneCoverSize(150);
    QCOMPARE(albums->gridSize(), QSize(150, 150));
    QCOMPARE(albums->visualItemRect(corner).top(), 0);
    QCoreApplication::processEvents();
    QCOMPARE(albums->visualItemRect(corner).top(), 0);
    view.setPaneCoverSize(0); // not one of the sizes
    QCOMPARE(view.paneCoverSize(), 150);
}

void TestLibrary::testBottomBarIsOneRow() {
    addSong("1.mp3", "Ann", "First", "Rock");
    MediaIndex index(cache());
    LibraryView view(&index);
    scan(index);
    view.resize(536, 300); // the smallest library window, without its frame
    view.show();
    // Showing it starts a scan, and the status text changes when that ends.
    QTRY_VERIFY(!index.isScanning());
    QCoreApplication::processEvents();
    const auto check = [&view](const QList<QWidget *> &row) {
        for (int i = 1; i < row.size(); ++i) {
            QVERIFY(row[i]->isVisible());
            QCOMPARE(row[i]->geometry().center().y(), row[1]->geometry().center().y());
            QVERIFY(row[i]->x() > row[i - 1]->geometry().right());
            QVERIFY(row[i]->width() >= row[i]->sizeHint().width());
        }
        QVERIFY(row.last()->mapTo(&view, QPoint(row.last()->width(), 0)).x() <= view.width());
    };
    check({view.m_status, view.m_shuffleAll, view.m_shuffle, view.m_play, view.m_enqueue, view.m_playAll});
    QVERIFY(!view.m_rescan->isVisible()); // in the Library menu
    // Inside a skin there is no pane on the left
    view.setTree(false);
    QCoreApplication::processEvents();
    check({view.m_status, view.m_shuffleAll, view.m_shuffle, view.m_play, view.m_enqueue, view.m_rescan});
}

QTEST_MAIN(TestLibrary)
#include "test_library.moc"
