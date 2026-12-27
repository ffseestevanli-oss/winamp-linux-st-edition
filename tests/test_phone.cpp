#include <QtTest>
#include <QTemporaryDir>
#include "../src/phone.h"
#include "../src/phone_sync.h"

class TestPhone : public QObject {
    Q_OBJECT
private slots:
    void init();
    void testFindsPhonesInFileTransferMode();
    void testListsAMountedPhone();
    void testHelperOutput();
    void testFates();
    void testTagEditOfTheSameSize();
    void testPhoneOnlySongsStay();
    void testUntickedFolder();
    void testMissingFolderBlocks();
    void testRenames();
    void testNamesThePhoneSpellsOtherwise();
    void testTwoFoldersOfOneName();
    void testRecordIsKept();

private:
    void write(const QString &path, const QByteArray &data) const;
    void usb(const QString &port, const QString &interface, const QString &vendor = "1234");
    static SyncFolder folder(const QString &path, const QStringList &songs, bool on = true);
    static QHash<QString, qint64> phone(const QStringList &songs);
    static QStringList text(const SyncPlan &plan);

    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestPhone::init() {
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
}

void TestPhone::write(const QString &path, const QByteArray &data) const {
    const QString file = m_dir->filePath(path);
    QVERIFY(QDir().mkpath(QFileInfo(file).absolutePath()));
    QFile out(file);
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(data);
}

void TestPhone::usb(const QString &port, const QString &interface, const QString &vendor) {
    const QString dir = "usb/" + port + "/";
    write(dir + "idVendor", vendor.toUtf8() + "\n");
    write(dir + "idProduct", "4ee1\n");
    write(dir + "product", "Pixel 10 Pro\n");
    write(dir + "serial", "ABC/1\n");
    write(dir + "busnum", "1\n");
    write(dir + "devnum", "12\n");
    if (!interface.isEmpty()) write(dir + port + ":1.0/interface", interface.toUtf8() + "\n");
}

// "a/b.mp3=5" has 5 bytes, "a/b.mp3=5@9" was also changed at time 9.
SyncFolder TestPhone::folder(const QString &path, const QStringList &songs, bool on) {
    SyncFolder folder;
    folder.path = path;
    folder.on = on;
    for (const QString &song : songs) {
        const QString facts = song.section('=', 1);
        folder.songs.insert(song.section('=', 0, 0), {facts.section('@', 0, 0).toLongLong(), facts.section('@', 1).toLongLong()});
    }
    return folder;
}

QHash<QString, qint64> TestPhone::phone(const QStringList &songs) {
    QHash<QString, qint64> out;
    for (const QString &song : songs) out.insert(song.section('=', 0, 0), song.section('=', 1).toLongLong());
    return out;
}

QStringList TestPhone::text(const SyncPlan &plan) {
    static const char *const names[] = {"same", "add", "update", "rename", "remove", "keep", "blocked"};
    QStringList out;
    for (const SyncSong &song : plan.songs)
        out << QString("%1 %2").arg(names[song.fate], song.from.isEmpty() ? song.path : song.from + " > " + song.path);
    return out;
}

void TestPhone::testFindsPhonesInFileTransferMode() {
    usb("1-4", "MTP");
    usb("1-5", "");                    // charging only
    usb("2-1", "Still Image Camera");
    usb("3-1.2", "", "18d1");          // Google's own id for file transfer
    const QVector<UsbPhone> found = Phone::connected(m_dir->filePath("usb"));
    QCOMPARE(found.size(), 2);
    QCOMPARE(found[0].port, QString("1-4"));
    QCOMPARE(found[0].name, QString("Pixel 10 Pro"));
    QCOMPARE(found[0].bus, 1);
    QCOMPARE(found[0].device, 12);
    QVERIFY(!found[0].key().contains('/'));
    QCOMPARE(found[1].port, QString("3-1.2"));
    QVERIFY(Phone::connected(m_dir->filePath("nothing")).isEmpty());
}

void TestPhone::testListsAMountedPhone() {
    const QString music = "gvfs/mtp:host=Google_Pixel_ABC%2F1/Internal shared storage/Music/";
    write(music + "Albums/Kx5/Alive.mp3", "12345");
    write(music + "Albums/Kx5/cover.jpg", "1");
    write(music + ".thumbnails/x.mp3", "1");
    write(music + "loose.FLAC", "123");
    UsbPhone pixel;
    pixel.serial = "ABC/1";
    const QString found = Phone::mountedMusic(pixel, m_dir->filePath("gvfs"));
    QVERIFY(found.endsWith("/Internal shared storage/Music"));
    const PhoneListing listing = Phone::listFolder(found);
    QVERIFY(listing.ok);
    QCOMPARE(listing.songs, phone({"Albums/Kx5/Alive.mp3=5", "loose.FLAC=3"}));
    pixel.serial = "another";
    QVERIFY(Phone::mountedMusic(pixel, m_dir->filePath("gvfs")).isEmpty());
    QVERIFY(!Phone::listFolder(m_dir->filePath("nothing")).ok);
}

void TestPhone::testHelperOutput() {
    const QByteArray start = "Device 0 is a Google Pixel.\n"
        "{\"storage\":\"Internal\",\"name\":\"My phone\",\"capacity\":256000000000,\"free\":38000000000}\n"
        "{\"path\":\"A/\\\"b\\\".mp3\",\"size\":5000000000}\n{\"path\":\"A/.hidden/c.mp3\",\"size\":1}\n{\"path\":\"A/d.jpg\",\"size\":1}\n";
    PhoneListing listing = Phone::readHelperOutput(start + "{\"done\":true}\n");
    QVERIFY(listing.ok);
    QCOMPARE(listing.name, QString("My phone"));
    QCOMPARE(listing.capacity, 256000000000LL);
    QCOMPARE(listing.songs, phone({"A/\"b\".mp3=5000000000"}));
    // One that ends early must not look like a phone with fewer songs.
    QVERIFY(!Phone::readHelperOutput(start).ok);
    listing = Phone::readHelperOutput(start + "{\"error\":\"It broke\"}\n");
    QVERIFY(!listing.ok);
    QCOMPARE(listing.error, QString("It broke"));
}

void TestPhone::testFates() {
    SyncRecord record;
    record.songs.insert("albums/x/gone.mp3", {4, 0});
    const SyncPlan plan = PhoneSync::compare(
        {folder("/m/Albums", {"x/1.mp3=5", "x/2.mp3=6", "x/new.mp3=7"})},
        phone({"Albums/x/1.mp3=5", "Albums/x/2.mp3=9", "Albums/x/gone.mp3=4"}), record);
    QCOMPARE(text(plan), QStringList({"same Albums/x/1.mp3", "update Albums/x/2.mp3", "remove Albums/x/gone.mp3", "add Albums/x/new.mp3"}));
    QVERIFY(plan.possible());
}

void TestPhone::testTagEditOfTheSameSize() {
    const auto onPhone = phone({"Albums/1.mp3=5"});
    SyncRecord record;
    QVector<SyncFolder> folders = {folder("/m/Albums", {"1.mp3=5@100"})};
    SyncPlan plan = PhoneSync::compare(folders, onPhone, record);
    QCOMPARE(text(plan), QStringList({"same Albums/1.mp3"}));
    QVERIFY(PhoneSync::remember(plan, folders, &record));
    QVERIFY(!PhoneSync::remember(plan, folders, &record));
    folders = {folder("/m/Albums", {"1.mp3=5@200"})};
    plan = PhoneSync::compare(folders, onPhone, record);
    QCOMPARE(text(plan), QStringList({"update Albums/1.mp3"}));
    // It stays an update until it has been copied.
    QVERIFY(!PhoneSync::remember(plan, folders, &record));
    QCOMPARE(text(PhoneSync::compare(folders, onPhone, record)), QStringList({"update Albums/1.mp3"}));
}

void TestPhone::testPhoneOnlySongsStay() {
    const SyncPlan plan = PhoneSync::compare({folder("/m/Albums", {"1.mp3=5"})},
        phone({"Albums/1.mp3=5", "Albums/bootleg.mp3=8", "Downloads/x.mp3=3", "loose.mp3=2"}), {});
    QCOMPARE(text(plan), QStringList({"same Albums/1.mp3", "keep Albums/bootleg.mp3", "keep Downloads/x.mp3", "keep loose.mp3"}));
}

void TestPhone::testUntickedFolder() {
    const auto onPhone = phone({"Albums/1.mp3=5", "Albums/bootleg.mp3=8"});
    SyncRecord record;
    // Never synced: nothing is Winamp's to delete.
    QCOMPARE(text(PhoneSync::compare({folder("/m/Albums", {"1.mp3=5"}, false)}, onPhone, record)),
             QStringList({"keep Albums/1.mp3", "keep Albums/bootleg.mp3"}));
    record.songs.insert("albums/1.mp3", {5, 0});
    QCOMPARE(text(PhoneSync::compare({folder("/m/Albums", {"1.mp3=5"}, false)}, onPhone, record)),
             QStringList({"remove Albums/1.mp3", "keep Albums/bootleg.mp3"}));
    // Taken off the list instead, for example because the library folder changed
    QCOMPARE(text(PhoneSync::compare({}, onPhone, record)),
             QStringList({"keep Albums/1.mp3", "keep Albums/bootleg.mp3"}));
}

void TestPhone::testMissingFolderBlocks() {
    SyncRecord record;
    record.songs.insert("albums/1.mp3", {5, 0});
    const auto onPhone = phone({"Albums/1.mp3=5", "Mixes/2.mp3=6"});
    SyncFolder gone = PhoneSync::scan(m_dir->filePath("Albums"), true, true);
    QCOMPARE(gone.state, SyncFolder::Missing);
    SyncPlan plan = PhoneSync::compare({gone, folder("/m/Mixes", {"2.mp3=6"})}, onPhone, record);
    QCOMPARE(text(plan), QStringList({"blocked Albums/1.mp3", "same Mixes/2.mp3"}));
    QCOMPARE(plan.blocked, QStringList({"Albums"}));
    QVERIFY(!plan.possible());

    // An empty folder is where an unplugged drive was, unless it never had songs.
    QVERIFY(QDir().mkpath(m_dir->filePath("Albums/x")));
    QCOMPARE(PhoneSync::scan(m_dir->filePath("Albums"), true, true).state, SyncFolder::Missing);
    QCOMPARE(PhoneSync::scan(m_dir->filePath("Albums"), true, false).state, SyncFolder::Ready);

    write("Albums/x/1.mp3", "12345");
    write("Albums/x/cover.jpg", "1");
    write("Albums/.hidden/2.mp3", "1");
    const SyncFolder back = PhoneSync::scan(m_dir->filePath("Albums"), true, true);
    QCOMPARE(back.state, SyncFolder::Ready);
    QCOMPARE(back.songs.keys(), QStringList({"x/1.mp3"}));
    QCOMPARE(back.bytes, 5);

    // Songs in a folder that cannot be read are not gone.
    const QString locked = m_dir->filePath("Albums/locked");
    QVERIFY(QDir().mkpath(locked));
    QFile::setPermissions(locked, {});
    if (!QDir(locked).isReadable()) // root can read it all the same
        QCOMPARE(PhoneSync::scan(m_dir->filePath("Albums"), true, true).state, SyncFolder::Unreadable);
    QFile::setPermissions(locked, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

void TestPhone::testRenames() {
    // A folder, matched even before the first sync
    QCOMPARE(text(PhoneSync::compare({folder("/m/Albums", {"Best Of/cd1/1.mp3=5", "Best Of/cd2/1.mp3=6"})},
                                     phone({"Albums/Best Of (old)/cd1/1.mp3=5", "Albums/Best Of (old)/cd2/1.mp3=6"}), {})),
             QStringList({"rename Albums/Best Of (old)/cd1/1.mp3 > Albums/Best Of/cd1/1.mp3",
                          "rename Albums/Best Of (old)/cd2/1.mp3 > Albums/Best Of/cd2/1.mp3"}));
    // Not when the songs differ, or when two folders would fit
    QCOMPARE(text(PhoneSync::compare({folder("/m/Albums", {"b/1.mp3=5"})}, phone({"Albums/a/1.mp3=4"}), {})),
             QStringList({"keep Albums/a/1.mp3", "add Albums/b/1.mp3"}));
    QCOMPARE(text(PhoneSync::compare({folder("/m/Albums", {"b/1.mp3=5", "c/1.mp3=5"})}, phone({"Albums/a/1.mp3=5"}), {})),
             QStringList({"keep Albums/a/1.mp3", "add Albums/b/1.mp3", "add Albums/c/1.mp3"}));
    // A single song, but only one that was synced
    SyncRecord record;
    const QVector<SyncFolder> now = {folder("/m/Albums", {"x/new.mp3=5", "x/2.mp3=1"})};
    const auto onPhone = phone({"Albums/x/old.mp3=5", "Albums/x/2.mp3=1"});
    QCOMPARE(text(PhoneSync::compare(now, onPhone, record)),
             QStringList({"same Albums/x/2.mp3", "add Albums/x/new.mp3", "keep Albums/x/old.mp3"}));
    record.songs.insert("albums/x/old.mp3", {5, 0});
    QCOMPARE(text(PhoneSync::compare(now, onPhone, record)),
             QStringList({"same Albums/x/2.mp3", "rename Albums/x/old.mp3 > Albums/x/new.mp3"}));
}

void TestPhone::testNamesThePhoneSpellsOtherwise() {
    const QString composed = QString::fromUtf8("Bj\u00f6rk"), split = QString::fromUtf8("Bjo\u0308rk");
    const SyncPlan plan = PhoneSync::compare({folder("/m/Albums", {composed + "/Who: Why?.mp3=5", "A/x.mp3=1", "a/X.mp3=1"})},
                                             phone({"albums/" + split + "/Who_ Why_.mp3=5"}), {});
    QCOMPARE(plan.songs.size(), 2);
    QCOMPARE(plan.songs[1].fate, SyncSong::Same);
    QCOMPARE(plan.unclear, 1);
}

void TestPhone::testTwoFoldersOfOneName() {
    QVector<SyncFolder> folders = {folder("/a/Mixes", {"1.mp3=1"}), folder("/b/mixes", {"2.mp3=1"})};
    QVERIFY(!PhoneSync::compare(folders, {}, {}).possible());
    folders[1].on = false;
    QVERIFY(PhoneSync::compare(folders, {}, {}).possible());
}

void TestPhone::testRecordIsKept() {
    const QString file = m_dir->filePath("phones/one.json");
    SyncRecord record;
    QVERIFY(!record.load(file));
    record.songs.insert("a/b.mp3", {5000000000LL, 1798374735123LL});
    QVERIFY(record.save(file));
    SyncRecord again;
    QVERIFY(again.load(file));
    QVERIFY(!again.foldersChosen);
    record.foldersChosen = true;
    record.folders = {{"/m/Albums", true}, {"/m/Extras", false}};
    QVERIFY(record.save(file));
    QVERIFY(again.load(file));
    QVERIFY(again.foldersChosen);
    QCOMPARE(again.folders, record.folders);
    QCOMPARE(again.songs.value("a/b.mp3").size, 5000000000LL);
    QCOMPARE(again.songs.value("a/b.mp3").modifiedMs, 1798374735123LL);
    write("phones/one.json", "damaged");
    QVERIFY(!again.load(file));
}

QTEST_GUILESS_MAIN(TestPhone)
#include "test_phone.moc"
