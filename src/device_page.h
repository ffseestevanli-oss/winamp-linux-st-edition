// device_page.h — the library's page for a phone on USB
//
// It shows what a sync would do. Nothing here writes to the phone.
#pragma once

#include <QHash>
#include <QObject>
#include <QWidget>
#include <memory>
#include "library_view.h"
#include "phone.h"
#include "phone_sync.h"

class QBoxLayout;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;
class StorageBar;

// The music folders that can be ticked: the folders inside the library's folders,
// or a library folder itself, whichever the phone has already.
QStringList syncCandidates(const QStringList &libraryFolders, const QStringList &phoneFolders);

class DevicePage : public QWidget {
    Q_OBJECT
    friend class TestDevicePage;
public:
    // `recordFile` keeps what is known about this phone.
    DevicePage(const UsbPhone &phone, MediaIndex *index, const QString &recordFile, QWidget *parent = nullptr);
    ~DevicePage() override;

    const UsbPhone &phone() const { return m_phone; }
    void setPhone(const UsbPhone &phone); // the same phone, plugged in again
    void setColors(const LibraryColors &colors);

    void stopReading() { stop(); }
    // Waits until no page reads a phone any more, but not longer than this.
    static void waitForReaders(int ms);

signals:
    void named(const QString &name); // the phone told its own name

protected:
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    // Work on another thread. The page looks at it now and then, so that it can be
    // left behind when a phone does not answer.
    struct Job;
    enum class Notice { None, Reading, Failed, Twice, Blocked, Full, Preview };

    void scan(bool phoneToo);
    void stop();
    void setReading(bool on);
    void look();                    // at the job
    void compare();
    void fillFolders();
    void fillPlan();
    void updateChip(QTreeWidgetItem *item);
    void updateTotals();
    void showNotice(Notice notice, const QString &title, const QString &text);
    void folderTicked(QTreeWidgetItem *item);
    void addFolder();
    void findFolder();
    void diagnose();
    void arrange();

    UsbPhone m_phone;
    MediaIndex *m_index;
    QString m_recordFile;
    SyncRecord m_record;
    PhoneListing m_listing;
    QVector<SyncFolder> m_folders;
    SyncPlan m_plan;
    QHash<QString, bool> m_ticks;   // songs to delete or keep, where the person changed it
    std::shared_ptr<Job> m_job;
    LibraryColors m_colors;
    Notice m_notice = Notice::None;
    bool m_wanted = true;           // the phone has not been read yet
    bool m_showFolders = false;     // on a narrow page, in place of the songs
    bool m_filling = false;

    QBoxLayout *m_head;
    QLabel *m_name, *m_link, *m_music, *m_free;
    StorageBar *m_bar;
    QWidget *m_folderPane, *m_planPane, *m_noticeBox;
    QBoxLayout *m_noticeLayout;
    QTreeWidget *m_folderList, *m_tree;
    QLabel *m_noticeText, *m_status;
    SkinButton *m_addFolder, *m_find, *m_again, *m_stop, *m_foldersToggle, *m_diagnose, *m_scan, *m_sync;
    QTimer *m_timer;
};

// Looks for phones while the library is open, and gives each one a page there.
class PhoneWatcher : public QObject {
    Q_OBJECT
public:
    PhoneWatcher(LibraryView *view, MediaIndex *index, const QString &recordFolder, QObject *parent = nullptr);
    ~PhoneWatcher() override;

    void look();

private:
    LibraryView *m_view;
    MediaIndex *m_index;
    QString m_records;
    QString m_usbDevices;
    QHash<QString, DevicePage *> m_pages;
};
