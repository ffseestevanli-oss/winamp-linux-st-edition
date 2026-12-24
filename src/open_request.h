// open_request.h — what a command line asks for, and handing it to a running Winamp
#pragma once

#include <QCryptographicHash>
#include <QDataStream>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QObject>
#include <QPointer>
#include <QStandardPaths>
#include <QStringList>
#include <QThread>
#include <QUrl>
#include <functional>
#include "constants.h"
#include "compat.h"

// Paths are absolute, so another process in another folder can use them.
struct OpenRequest {
    QStringList files;   // songs, playlists, cue sheets and web addresses
    QStringList folders;
    bool enqueue = false;
    bool pause = false;
    bool stop = false;

    bool hasMedia() const { return !files.isEmpty() || !folders.isEmpty(); }

    static OpenRequest fromArguments(const QStringList &arguments) {
        OpenRequest request;
        for (const QString &arg : arguments) {
            if (arg == "-enqueue" || arg == "--enqueue") {
                request.enqueue = true;
            } else if (arg == "-pause" || arg == "--pause") {
                request.pause = true;
            } else if (arg == "-stop" || arg == "--stop") {
                request.stop = true;
            } else if (arg.startsWith("-")) {
                // --play is the default. Unknown options are ignored.
            } else {
                const QUrl url(arg);
                if (!url.scheme().isEmpty() && isRemoteMediaLocation(arg)) {
                    request.files << arg;
                    continue;
                }
                const QFileInfo info(url.isLocalFile() ? url.toLocalFile() : arg);
                if (info.isDir())
                    request.folders << info.absoluteFilePath();
                else if (info.exists())
                    request.files << info.absoluteFilePath();
            }
        }
        return request;
    }
};

inline QDataStream &operator<<(QDataStream &out, const OpenRequest &r) {
    return out << r.files << r.folders << r.enqueue << r.pause << r.stop;
}
inline QDataStream &operator>>(QDataStream &in, OpenRequest &r) {
    return in >> r.files >> r.folders >> r.enqueue >> r.pause >> r.stop;
}

// The first Winamp of a user holds a lock and listens on a socket. A later one
// sends its request there and quits.
class SingleInstance : public QObject {
public:
    explicit SingleInstance(const QString &socketPath = defaultSocketPath(), QObject *parent = nullptr)
        : QObject(parent), path(socketPath), lock(socketPath + ".lock") {
        lock.setStaleLockTime(0); // only a lock whose process is gone is stale
    }

    // One per settings file: players with different settings do not share.
    static QString defaultSocketPath() {
        const QByteArray id = QCryptographicHash::hash(configPath().toUtf8(), QCryptographicHash::Sha1).toHex().left(12);
        return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
            + "/winamp-se-" + QString::fromLatin1(id);
    }

    // Returns true when a running Winamp took the request. Otherwise this
    // process is the one that should open its window.
    bool handOver(const OpenRequest &request, int waitMs = 5000) {
        QElapsedTimer waited;
        waited.start();
        // The other one may just be starting, or just be quitting.
        do {
            if (lock.tryLock(0)) {
                listen();
                return false;
            }
            if (lock.error() != QLockFile::LockFailedError) return false;
            if (send(request)) return true;
            QThread::msleep(100);
        } while (waited.elapsed() < waitMs);
        return false;
    }

    // Requests that arrive before this is set are kept for it.
    void setHandler(std::function<void(const OpenRequest &)> function) {
        handler = std::move(function);
        const QVector<OpenRequest> early = std::exchange(waiting, {});
        for (const OpenRequest &request : early) handler(request);
    }

private:
    static constexpr quint32 Magic = 0x57415345; // also the version of the message

    void listen() {
        server = new QLocalServer(this);
        server->setSocketOptions(QLocalServer::UserAccessOption);
        QLocalServer::removeServer(path); // left behind by a crash; the lock is ours
        connect(server, &QLocalServer::newConnection, this, [this] {
            while (QLocalSocket *socket = server->nextPendingConnection()) {
                connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
                connect(socket, &QLocalSocket::readyRead, this, [this, socket] { receive(socket); });
                receive(socket);
            }
        });
        if (!server->listen(path))
            qWarning() << "Files opened later will start another Winamp:" << server->errorString();
    }

    void receive(QLocalSocket *socket) {
        QDataStream in(socket);
        in.setVersion(QDataStream::Qt_5_15);
        in.startTransaction();
        quint32 magic = 0;
        OpenRequest request;
        in >> magic >> request;
        if (!in.commitTransaction() || magic != Magic) return;
        socket->write("k");
        socket->flush();
        if (handler) handler(request);
        else waiting.append(request);
    }

    bool send(const OpenRequest &request) const {
        QLocalSocket socket;
        socket.connectToServer(path);
        if (!socket.waitForConnected(500)) return false;
        QByteArray message;
        QDataStream out(&message, QIODevice::WriteOnly);
        out.setVersion(QDataStream::Qt_5_15);
        out << Magic << request;
        socket.write(message);
        while (socket.bytesToWrite() > 0)
            if (!socket.waitForBytesWritten(2000)) return false;
        // It answers once its window is up, which can take a while with a long
        // playlist. It has the request by now, so never open a second window.
        socket.waitForReadyRead(20000);
        return true;
    }

    QString path;
    QLockFile lock;
    QLocalServer *server = nullptr;
    std::function<void(const OpenRequest &)> handler;
    QVector<OpenRequest> waiting;
};
