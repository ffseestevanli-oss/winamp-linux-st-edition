#include <QtTest>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTabBar>
#include <QTemporaryDir>
#include "../src/library_view.h"
#include "../src/media_index.h"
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

private:
    QString addSong(const QString &name, const QString &artist, const QString &album,
                    const QString &genre, int track = 0);
    void scan(MediaIndex &index);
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

QTEST_MAIN(TestLibrary)
#include "test_library.moc"
