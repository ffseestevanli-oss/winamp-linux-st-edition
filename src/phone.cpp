// phone.cpp — finds an Android phone on USB and lists the music on it
#include "phone.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>
#include <algorithm>

#ifdef QT_DBUS_LIB
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCall>
#include <QDBusVariant>
#endif

namespace {

constexpr int kMaxDepth = 32;

bool stopped(const Phone::ListOptions &options) {
    return options.cancelled && options.cancelled->load();
}

PhoneListing failed(const QString &error) {
    PhoneListing listing;
    listing.error = error;
    return listing;
}

bool isMusicFolder(const QString &name) {
    return name.compare(QLatin1String("Music"), Qt::CaseInsensitive) == 0;
}

QString readLine(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString();
}

// Android's "File transfer" mode names its interface MTP. A camera has the same
// class of interface under another name, or none.
bool transfersFiles(const QString &device) {
    const QDir dir(device);
    const QString port = dir.dirName();
    for (const QString &entry : dir.entryList({port + QStringLiteral(":*")}, QDir::Dirs)) {
        if (readLine(dir.filePath(entry + QStringLiteral("/interface"))) == QLatin1String("MTP"))
            return true;
    }
    // Google's ids for file transfer, without and with USB debugging
    const QString product = readLine(dir.filePath(QStringLiteral("idProduct")));
    return readLine(dir.filePath(QStringLiteral("idVendor"))) == QLatin1String("18d1")
        && (product == QLatin1String("4ee1") || product == QLatin1String("4ee2"));
}

#ifdef QT_DBUS_LIB
const QString kKdeService = QStringLiteral("org.kde.kmtpd5"); // still this name in Plasma 6
constexpr int kKdeTimeoutMs = 10 * 60 * 1000;                 // one large folder can take minutes

struct KdeFile {
    QString name;
    qint64 size = 0;
    bool folder = false;
};

QVector<KdeFile> kdeFiles(const QDBusArgument &list) {
    QVector<KdeFile> files;
    list.beginArray();
    while (!list.atEnd()) {
        uint id = 0, parent = 0, storage = 0;
        qulonglong size = 0;
        qlonglong modified = 0;
        QString name, type;
        list.beginStructure();
        list >> id >> parent >> storage >> name >> size >> modified >> type;
        list.endStructure();
        files.append({name, qint64(size), type == QLatin1String("inode/directory")});
    }
    list.endArray();
    return files;
}

class KdePhones {
public:
    explicit KdePhones(const Phone::ListOptions &options)
        : m_options(options), m_name(QStringLiteral("winamp-phone-%1").arg(quintptr(this))),
          m_bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus, m_name)) {}
    ~KdePhones() { QDBusConnection::disconnectFromBus(m_name); }

    // Whether the service runs, or starts when it is called.
    bool available() {
        if (!m_bus.isConnected()) return false;
        if (m_bus.interface()->isServiceRegistered(kKdeService)) return true;
        const QDBusMessage names = m_bus.call(QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
            QStringLiteral("org.freedesktop.DBus"), QStringLiteral("ListActivatableNames")));
        return names.arguments().value(0).toStringList().contains(kKdeService);
    }

    PhoneListing list(const UsbPhone &phone) {
        // KDE needs a moment after a phone was plugged in. Opening the phone
        // before KDE does would keep it from Dolphin.
        QString device = find(phone);
        for (int i = 0; device.isEmpty() && m_error.isEmpty() && i < 16 && !stopped(m_options); ++i) {
            QThread::msleep(500);
            device = find(phone);
        }
        if (device.isEmpty())
            return failed(m_error.isEmpty() ? QStringLiteral("KDE has not opened the phone") : m_error);
        PhoneListing listing;
        listing.name = property(device, "org.kde.kmtp.Device", "friendlyName").toString();
        const QStringList storages = paths(call(device, "org.kde.kmtp.Device", "listStorages"));
        if (storages.isEmpty())
            return failed(QStringLiteral("KDE sees no storage on the phone. It may be locked"));
        for (const QString &storage : storages) {
            QString music;
            QVector<KdeFile> root;
            if (!folder(storage, QStringLiteral("/"), &root)) return failed(m_error);
            for (const KdeFile &file : root) {
                if (file.folder && isMusicFolder(file.name)) music = file.name;
            }
            if (music.isEmpty()) continue;
            listing.storage = property(storage, "org.kde.kmtp.Storage", "description").toString();
            listing.capacity = property(storage, "org.kde.kmtp.Storage", "maxCapacity").toLongLong();
            listing.free = property(storage, "org.kde.kmtp.Storage", "freeSpaceInBytes").toLongLong();
            if (!walk(storage, QLatin1Char('/') + music, QString(), 0, &listing))
                return failed(stopped(m_options) ? QStringLiteral("Stopped") : m_error);
            listing.ok = true;
            return listing;
        }
        return failed(QStringLiteral("There is no Music folder on the phone"));
    }

private:
    QDBusMessage call(const QString &path, const char *interface, const char *method, const QVariantList &arguments = {}) {
        QDBusMessage message = QDBusMessage::createMethodCall(kKdeService, path, QLatin1String(interface), QLatin1String(method));
        message.setArguments(arguments);
        // Not a blocking call, so that Stop works while the phone is slow.
        const QDBusPendingCall pending = m_bus.asyncCall(message, kKdeTimeoutMs);
        for (int wait = 1; !pending.isFinished(); wait = qMin(wait * 2, 50)) {
            if (stopped(m_options)) return QDBusMessage::createError(QStringLiteral("org.winamp.Stopped"), QStringLiteral("Stopped"));
            QThread::msleep(ulong(wait));
        }
        const QDBusMessage reply = pending.reply();
        if (reply.type() == QDBusMessage::ErrorMessage) m_error = reply.errorMessage();
        return reply;
    }

    QVariant property(const QString &path, const char *interface, const char *name) {
        const QVariant value = call(path, "org.freedesktop.DBus.Properties", "Get",
                                    {QLatin1String(interface), QLatin1String(name)}).arguments().value(0);
        return value.value<QDBusVariant>().variant();
    }

    static QStringList paths(const QDBusMessage &reply) {
        QStringList out;
        const QVariant value = reply.arguments().value(0);
        if (!value.canConvert<QDBusArgument>()) return out;
        const QDBusArgument list = value.value<QDBusArgument>();
        list.beginArray();
        while (!list.atEnd()) {
            QDBusObjectPath path;
            list >> path;
            out << path.path();
        }
        list.endArray();
        return out;
    }

    // A device's udi ends with the kernel's name for its port.
    QString find(const UsbPhone &phone) {
        for (const QString &device : paths(call(QStringLiteral("/modules/kmtpd"), "org.kde.kmtp.Daemon", "listDevices"))) {
            if (property(device, "org.kde.kmtp.Device", "udi").toString().endsWith(QLatin1Char('/') + phone.port))
                return device;
        }
        return {};
    }

    bool folder(const QString &storage, const QString &path, QVector<KdeFile> *files) {
        const QDBusMessage reply = call(storage, "org.kde.kmtp.Storage", "getFilesAndFolders", {path});
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() < 2) return false;
        if (reply.arguments().at(1).toInt() != 0) {
            m_error = QStringLiteral("KDE could not read %1 on the phone").arg(path);
            return false;
        }
        *files = kdeFiles(reply.arguments().at(0).value<QDBusArgument>());
        return true;
    }

    bool walk(const QString &storage, const QString &path, const QString &below, int depth, PhoneListing *listing) {
        if (stopped(m_options)) return false;
        QVector<KdeFile> files;
        if (!folder(storage, path, &files)) return false;
        for (const KdeFile &file : files) {
            if (file.name.startsWith(QLatin1Char('.'))) continue;
            if (file.folder) {
                if (depth < kMaxDepth && !walk(storage, path + QLatin1Char('/') + file.name,
                                               below + file.name + QLatin1Char('/'), depth + 1, listing))
                    return false;
            } else if (Phone::isSong(file.name)) {
                listing->songs.insert(below + file.name, file.size);
            }
        }
        if (m_options.progress) m_options.progress(int(listing->songs.size()));
        return true;
    }

    const Phone::ListOptions &m_options;
    QString m_name;
    QDBusConnection m_bus;
    QString m_error;
};
#endif

PhoneListing listWithHelper(const UsbPhone &phone, const Phone::ListOptions &options) {
    const QString program = Phone::helperPath();
    if (program.isEmpty())
        return failed(QStringLiteral("winamp-mtp, the part of Winamp that reads phones, is not installed"));
    QProcess helper;
    helper.start(program, {QString::number(phone.bus), QString::number(phone.device)});
    if (!helper.waitForStarted())
        return failed(QStringLiteral("winamp-mtp did not start: ") + helper.errorString());
    QByteArray output;
    int songs = 0;
    QElapsedTimer quiet; // since the phone last answered
    quiet.start();
    while (helper.state() != QProcess::NotRunning) {
        helper.waitForReadyRead(200);
        const QByteArray more = helper.readAllStandardOutput();
        if (!more.isEmpty()) {
            quiet.start();
            output += more;
            songs += more.count('\n');
            if (options.progress) options.progress(songs);
        }
        const bool stuck = quiet.elapsed() > 120000;
        if (stopped(options) || stuck) {
            helper.kill();
            helper.waitForFinished(2000);
            return failed(stuck ? QStringLiteral("The phone stopped answering") : QStringLiteral("Stopped"));
        }
    }
    output += helper.readAllStandardOutput();
    return Phone::readHelperOutput(output);
}

} // namespace

QString UsbPhone::key() const {
    // The settings use '/' for groups.
    QString id = serial.isEmpty() ? name : serial;
    return QString::fromLatin1(QUrl::toPercentEncoding(id));
}

bool Phone::isSong(const QString &name) {
    static const QSet<QString> types = {
        "mp3", "flac", "m4a", "m4b", "aac", "ogg", "oga", "opus", "wav", "wma",
        "aif", "aiff", "ape", "mpc", "wv", "tta", "dsf", "dff"};
    return !name.startsWith(QLatin1Char('.')) && types.contains(QFileInfo(name).suffix().toLower());
}

QVector<UsbPhone> Phone::connected(const QString &usbDevices) {
    QVector<UsbPhone> phones;
    const QDir dir(usbDevices);
    // "1-4" or "1-4.2" is a device. "1-4:1.0" is one of its interfaces, "usb1" a hub.
    for (const QString &port : dir.entryList({QStringLiteral("*-*")}, QDir::Dirs, QDir::Name)) {
        const QString path = dir.filePath(port);
        if (port.contains(QLatin1Char(':')) || !transfersFiles(path)) continue;
        UsbPhone phone;
        phone.port = port;
        phone.name = readLine(path + QStringLiteral("/product"));
        if (phone.name.isEmpty()) phone.name = QStringLiteral("Android phone");
        phone.serial = readLine(path + QStringLiteral("/serial"));
        phone.bus = readLine(path + QStringLiteral("/busnum")).toInt();
        phone.device = readLine(path + QStringLiteral("/devnum")).toInt();
        phones.append(phone);
    }
    return phones;
}

PhoneListing Phone::list(const UsbPhone &phone, const ListOptions &options) {
    QStringList log;
    const auto finish = [&](PhoneListing listing, const char *source) {
        log << QStringLiteral("%1: %2").arg(QLatin1String(source), listing.ok
            ? QStringLiteral("listed %1 songs").arg(listing.songs.size()) : listing.error);
        listing.source = QLatin1String(source);
        listing.log = log;
        return listing;
    };
    PhoneListing result;
#ifdef QT_DBUS_LIB
    KdePhones kde(options);
    if (kde.available()) {
        result = finish(kde.list(phone), "KDE's phone service");
        if (result.ok || stopped(options)) return result;
    } else {
        log << QStringLiteral("KDE's phone service: not installed");
    }
#endif
    const PhoneListing fromKde = result;
    const QString mounted = mountedMusic(phone, QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
                                                    + QStringLiteral("/gvfs"));
    if (!mounted.isEmpty()) {
        result = finish(listFolder(mounted, options), "mounted folder");
        if (result.ok || stopped(options)) return result;
    } else {
        log << QStringLiteral("mounted folder: none");
    }
    result = finish(listWithHelper(phone, options), "winamp-mtp");
    // On KDE the helper is refused because KDE holds the phone. KDE's own answer says more.
    if (!result.ok && !fromKde.error.isEmpty()) result.error = fromKde.error;
    return result;
}

PhoneListing Phone::listFolder(const QString &musicFolder, const ListOptions &options) {
    PhoneListing listing;
    listing.storage = QStringLiteral("Phone storage");
    const std::function<bool(const QString &, const QString &, int)> walk =
        [&](const QString &path, const QString &below, int depth) {
            if (stopped(options)) return false;
            const QDir dir(path);
            if (!dir.isReadable()) {
                listing.error = QStringLiteral("Could not read %1").arg(path);
                return false;
            }
            for (const QFileInfo &entry : dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
                if (entry.isDir()) {
                    if (depth < kMaxDepth && !walk(entry.filePath(), below + entry.fileName() + QLatin1Char('/'), depth + 1))
                        return false;
                } else if (isSong(entry.fileName())) {
                    listing.songs.insert(below + entry.fileName(), entry.size());
                }
            }
            if (options.progress) options.progress(int(listing.songs.size()));
            return true;
        };
    listing.ok = walk(musicFolder, QString(), 0);
    if (stopped(options)) listing.error = QStringLiteral("Stopped");
    return listing;
}

QString Phone::mountedMusic(const UsbPhone &phone, const QString &gvfsFolder) {
    // mtp:host=Google_Pixel_10_Pro_<serial>/Internal shared storage/Music
    const QDir gvfs(gvfsFolder);
    for (const QString &mount : gvfs.entryList({QStringLiteral("mtp:*")}, QDir::Dirs)) {
        if (!phone.serial.isEmpty() && !QUrl::fromPercentEncoding(mount.toUtf8()).contains(phone.serial)) continue;
        const QDir device(gvfs.filePath(mount));
        for (const QString &storage : device.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QDir inside(device.filePath(storage));
            for (const QString &folder : inside.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                if (isMusicFolder(folder)) return inside.filePath(folder);
            }
        }
    }
    return {};
}

QString Phone::helperPath() {
    const QString beside = QCoreApplication::applicationDirPath() + QStringLiteral("/winamp-mtp");
    return QFileInfo(beside).isExecutable() ? beside : QStandardPaths::findExecutable(QStringLiteral("winamp-mtp"));
}

// One JSON object per line. The last one says "done", so a helper that stopped
// half-way never passes for a phone with fewer songs.
PhoneListing Phone::readHelperOutput(const QByteArray &output) {
    PhoneListing listing;
    bool done = false;
    for (const QByteArray &line : output.split('\n')) {
        if (line.isEmpty()) continue;
        const QJsonObject row = QJsonDocument::fromJson(line).object();
        if (row.contains(QLatin1String("path"))) {
            const QString path = row.value(QLatin1String("path")).toString();
            const QStringList parts = path.split(QLatin1Char('/'));
            const bool hidden = std::any_of(parts.cbegin(), parts.cend(), [](const QString &part) { return part.startsWith(QLatin1Char('.')); });
            if (!hidden && isSong(parts.last()))
                listing.songs.insert(path, qint64(row.value(QLatin1String("size")).toDouble()));
        } else if (row.contains(QLatin1String("error"))) {
            return failed(row.value(QLatin1String("error")).toString());
        } else if (row.contains(QLatin1String("storage"))) {
            listing.name = row.value(QLatin1String("name")).toString();
            listing.storage = row.value(QLatin1String("storage")).toString();
            listing.capacity = qint64(row.value(QLatin1String("capacity")).toDouble());
            listing.free = qint64(row.value(QLatin1String("free")).toDouble());
        } else if (row.value(QLatin1String("done")).toBool()) {
            done = true;
        }
    }
    if (!done) return failed(QStringLiteral("The phone's list of songs broke off"));
    listing.ok = true;
    return listing;
}
