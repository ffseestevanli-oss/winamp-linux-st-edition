// phone.h — finds an Android phone on USB and lists the music on it
//
// Nothing here writes to a phone. There are three ways to read one, because only
// one program at a time can hold its USB connection:
//   1. KDE's own phone service (kmtpd), which holds the phone while Plasma runs
//   2. a folder where GNOME's file manager has mounted the phone (gvfs)
//   3. winamp-mtp, a small helper program that talks to the phone with libmtp
#pragma once

#include <QByteArray>
#include <QHash>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>
#include <atomic>
#include <functional>

// A phone in "File transfer" mode, as the kernel reports it. Reading this does not
// open the phone, so it never gets in another program's way.
struct UsbPhone {
    QString port;   // the kernel's name for the USB port, such as "1-4"
    QString name;
    QString serial;
    int bus = 0;
    int device = 0;

    // Names the phone in the settings, on whichever port it is plugged in.
    QString key() const;
    bool operator==(const UsbPhone &other) const {
        return port == other.port && device == other.device && serial == other.serial;
    }
};

struct PhoneListing {
    bool ok = false;
    QString error;      // for the person, when not ok
    QString name;       // the phone's own name, when it has one
    QString storage;
    qint64 capacity = 0;
    qint64 free = 0;
    // Songs in the phone's Music folder: path below it, and size
    QHash<QString, qint64> songs;
    QString source;     // which of the three ways worked
    QStringList log;    // what each way said, for Diagnose
};
Q_DECLARE_METATYPE(PhoneListing)

namespace Phone {

// The file types that count as music, on the PC and on the phone.
bool isSong(const QString &name);

QVector<UsbPhone> connected(const QString &usbDevices = QStringLiteral("/sys/bus/usb/devices"));

struct ListOptions {
    const std::atomic<bool> *cancelled = nullptr;
    std::function<void(int songs)> progress;  // called from the listing thread
};

// Reads the phone's Music folder. Takes seconds to minutes: call it from a worker thread.
PhoneListing list(const UsbPhone &phone, const ListOptions &options = {});

// The parts of list(), apart for the tests
PhoneListing listFolder(const QString &musicFolder, const ListOptions &options = {});
PhoneListing readHelperOutput(const QByteArray &output);
// Where gvfs shows the phone's Music folder, or nothing
QString mountedMusic(const UsbPhone &phone, const QString &gvfsFolder);
QString helperPath();

} // namespace Phone
