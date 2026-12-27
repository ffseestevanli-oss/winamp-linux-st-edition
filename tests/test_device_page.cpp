#include <QtTest>
#include <QLabel>
#include <QTemporaryDir>
#include <QTreeWidget>
#include "../src/device_page.h"
#include "../src/media_index.h"

// The phone here is a folder that looks like one GNOME has mounted.
class TestDevicePage : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void init();
    void testCandidates();
    void testFirstScan();
    void testMissingFolder();
    void testUnpluggedAndBack();

private:
    void write(const QString &path, int bytes) const;
    void plug(int device = 7);
    QString phoneFile(const QString &path) const { return "run/gvfs/mtp:host=Pixel_S1/Internal/Music/" + path; }
    QString record() const { return m_dir->filePath("phones/S1.json"); }
    static QTreeWidgetItem *row(const DevicePage &page, const QString &text);
    static QString chip(const DevicePage &page, const QString &text);
    static bool ready(const DevicePage &page) { return !page.m_job && page.m_listing.ok; }

    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestDevicePage::initTestCase() {
    qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nonexistent"); // no real phone service
}

void TestDevicePage::init() {
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    qputenv("XDG_RUNTIME_DIR", m_dir->filePath("run").toUtf8());
    qputenv("WINAMP_USB_DEVICES", m_dir->filePath("usb").toUtf8());
    write("Music/Albums/Kx5/1.mp3", 10);
    write("Music/Albums/Kx5/2.mp3", 20);
    write("Music/Albums/New/1.mp3", 30);
    write("Music/Albums/New/2.mp3", 31);
    write("Music/Extras/x.mp3", 40);
    write("Music/Covers/a.jpg", 1);
    write(phoneFile("Albums/Kx5/1.mp3"), 10);
    write(phoneFile("Albums/Kx5/2.mp3"), 25);
    write(phoneFile("Albums/Kx5/live.mp3"), 5);
    write(phoneFile("Downloads/y.mp3"), 6);
    QFile::setPermissions(m_dir->filePath("run"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

void TestDevicePage::write(const QString &path, int bytes) const {
    const QString file = m_dir->filePath(path);
    QVERIFY(QDir().mkpath(QFileInfo(file).absolutePath()));
    QFile out(file);
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(QByteArray(bytes, 'x'));
}

void TestDevicePage::plug(int device) {
    const QMap<QString, QByteArray> facts = {{"product", "Pixel 10 Pro"}, {"serial", "S1"}, {"busnum", "1"},
                                             {"devnum", QByteArray::number(device)}, {"1-4:1.0/interface", "MTP"}};
    for (auto it = facts.cbegin(); it != facts.cend(); ++it) {
        write("usb/1-4/" + it.key(), 0);
        QFile out(m_dir->filePath("usb/1-4/" + it.key()));
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(it.value());
    }
}

QTreeWidgetItem *TestDevicePage::row(const DevicePage &page, const QString &text) {
    return page.m_tree->findItems(text, Qt::MatchExactly | Qt::MatchRecursive).value(0);
}

QString TestDevicePage::chip(const DevicePage &page, const QString &text) {
    const QTreeWidgetItem *item = row(page, text);
    return item ? item->data(1, Qt::UserRole + 2).toString() : QString("no such row");
}

void TestDevicePage::testCandidates() {
    const QString music = m_dir->filePath("Music");
    const QStringList inside = {music + "/Albums", music + "/Covers", music + "/Extras"};
    QCOMPARE(syncCandidates({music}, {}), inside);
    QCOMPARE(syncCandidates({music}, {"albums"}), inside);
    // Someone added the big folders one by one.
    QCOMPARE(syncCandidates({music + "/Albums", music + "/Extras"}, {}), QStringList({music + "/Albums", music + "/Extras"}));
    QCOMPARE(syncCandidates({music + "/Albums"}, {"Albums"}), QStringList({music + "/Albums"}));
}

void TestDevicePage::testFirstScan() {
    plug();
    MediaIndex index(m_dir->filePath("library.cache"));
    index.setFolders({m_dir->filePath("Music")});
    DevicePage page(Phone::connected(m_dir->filePath("usb")).value(0), &index, record());
    page.resize(700, 400);
    page.show();
    QTRY_VERIFY(ready(page));

    // Covers has no songs. Albums is on the phone already, so it is ticked.
    QCOMPARE(page.m_folderList->topLevelItemCount(), 2);
    QCOMPARE(page.m_folderList->topLevelItem(0)->checkState(0), Qt::Checked);
    QCOMPARE(page.m_folderList->topLevelItem(1)->checkState(0), Qt::Unchecked);
    QCOMPARE(chip(page, "New (2 songs)"), QString("ADD"));
    QCOMPARE(chip(page, "Kx5 / 2.mp3"), QString("UPDATE"));
    QCOMPARE(chip(page, "Kx5 / live.mp3"), QString("KEEP"));
    QCOMPARE(chip(page, "Downloads / y.mp3"), QString("KEEP"));
    QVERIFY(row(page, "1 more song, nothing to change"));
    QVERIFY(page.m_status->text().startsWith("A sync would add 2, update 1."));
    QCOMPARE(int(page.m_notice), int(DevicePage::Notice::Preview));
    QVERIFY(!page.m_sync->isEnabled());

    // Tick a song that is only on the phone
    row(page, "Kx5 / live.mp3")->setCheckState(0, Qt::Checked);
    QCOMPARE(chip(page, "Kx5 / live.mp3"), QString("DELETE"));
    QVERIFY(page.m_status->text().contains("delete 1"));

    // Tick a folder. The choice comes back with the next page for this phone.
    page.m_folderList->topLevelItem(1)->setCheckState(0, Qt::Checked);
    QTRY_COMPARE(chip(page, "x.mp3"), QString("ADD"));
    QCOMPARE(chip(page, "Kx5 / live.mp3"), QString("DELETE"));
    SyncRecord saved;
    QVERIFY(saved.load(record()));
    QCOMPARE(saved.folders.size(), 2);
    QVERIFY(saved.folders.at(1).second);
    QCOMPARE(saved.songs.keys(), QStringList({"albums/kx5/1.mp3"}));

    // A narrow page shows one or the other
    page.resize(340, 400);
    QTRY_VERIFY(!page.m_folderPane->isVisible());
    page.m_foldersToggle->click();
    QVERIFY(page.m_folderPane->isVisible());
    QVERIFY(!page.m_planPane->isVisible());
}

void TestDevicePage::testMissingFolder() {
    plug();
    MediaIndex index(m_dir->filePath("library.cache"));
    index.setFolders({m_dir->filePath("Music")});
    DevicePage page(Phone::connected(m_dir->filePath("usb")).value(0), &index, record());
    page.show();
    QTRY_VERIFY(ready(page));
    QVERIFY(QDir(m_dir->path()).rename("Music/Albums", "away"));
    page.scan(false);
    QTRY_VERIFY(!page.m_job);
    QCOMPARE(int(page.m_notice), int(DevicePage::Notice::Blocked));
    QVERIFY(page.m_find->isVisible());
    QCOMPARE(chip(page, "Kx5 (3 songs)"), QString("LEFT ALONE"));
    QVERIFY(!page.m_status->text().contains("delete"));
    QVERIFY(QDir(m_dir->path()).rename("away", "Music/Albums"));
    page.m_again->click();
    QTRY_COMPARE(int(page.m_notice), int(DevicePage::Notice::Preview));
}

void TestDevicePage::testUnpluggedAndBack() {
    MediaIndex index(m_dir->filePath("library.cache"));
    index.setFolders({m_dir->filePath("Music")});
    LibraryView view(&index);
    PhoneWatcher watcher(&view, &index, m_dir->filePath("phones"));
    view.show();
    watcher.look();
    QVERIFY(!view.findChild<DevicePage *>());
    plug();
    watcher.look();
    auto *page = view.findChild<DevicePage *>();
    QVERIFY(page);
    QVERIFY(!page->m_job); // not read before someone looks at it
    page->window()->resize(800, 400);
    view.setTree(false);
    plug(8);
    watcher.look();
    QCOMPARE(view.findChild<DevicePage *>(), page);
    QCOMPARE(page->phone().device, 8);
    QVERIFY(QDir(m_dir->filePath("usb")).removeRecursively());
    watcher.look();
    QVERIFY(!view.findChild<DevicePage *>());
}

QTEST_MAIN(TestDevicePage)
#include "test_device_page.moc"
