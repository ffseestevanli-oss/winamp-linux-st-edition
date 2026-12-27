// radio.h — Internet Radio: finds stations and lists them in the media library
//
// Stations come from Radio Browser (https://www.radio-browser.info), a free
// public directory that also lists SHOUTcast and Icecast stations. SHOUTcast's
// own directory needs a developer ID, and its license forbids sharing one, so
// an open source player cannot ship with it.
#pragma once

#include <QByteArray>
#include <QHash>
#include <QStringList>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include <functional>

class QListWidget;
class QNetworkAccessManager;
class QNetworkReply;
class QSplitter;
class QTreeWidget;
class RipperPanel;
class QUrlQuery;

struct RadioStation {
    QString id;       // the directory's own
    QString name;
    QString url;
    QString genre;
    QString country;  // two letters
    QString codec;
    int bitrate = 0;  // kbit/s, 0 when unknown

    QString format() const;
    // Reads the directory's answer. Leaves out what the player cannot play.
    static QVector<RadioStation> fromJson(const QByteArray &json, bool *ok = nullptr);
};

class RadioDirectory : public QObject {
    Q_OBJECT
public:
    // `server` is only for another directory of the same kind, such as a test's.
    explicit RadioDirectory(const QString &server = {}, QObject *parent = nullptr);

    // The most played stations that match. Calls back for the latest search only.
    void find(const QString &text, const QString &genre,
              std::function<void(bool ok, const QVector<RadioStation> &)> done);
    // Tells the directory that a station was chosen, which is how it ranks them.
    void countPlay(const RadioStation &station);

private:
    void findServers(std::function<void()> done);
    void get(const QString &path, const QString &query, int firstServer,
             std::function<void(bool ok, const QByteArray &)> done);

    QNetworkAccessManager *m_network;
    QStringList m_servers;
    bool m_serversKnown = false;
    quint64 m_search = 0;
};

class RadioView : public QWidget {
    Q_OBJECT
    friend class TestLibrary;
public:
    explicit RadioView(const QString &server = {}, QWidget *parent = nullptr);

    // Fetches the first stations when the page is opened.
    void open();
    void search(const QString &text);
    // The chosen stations, best one first
    QVector<RadioStation> chosen() const;
    void countPlay(const RadioStation &station) { m_directory->countPlay(station); }
    QString status() const { return m_notice.isEmpty() ? m_status : m_notice; }
    void setNotice(const QString &text);
    // For a phone: genres above the stations, and big rows
    void setCompact(bool on);
    QTreeWidget *stationList() const { return m_list; }
    // Records the chosen station. Hidden until its button is clicked.
    RipperPanel *ripper() const { return m_ripper; }

signals:
    void changed();        // the choice or the status
    void playRequested();  // a station was double-clicked

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void fitRipper();
    void load();
    void setStatus(const QString &text);

    RadioDirectory *m_directory;
    QSplitter *m_split;
    QListWidget *m_genres;
    QTreeWidget *m_list;
    RipperPanel *m_ripper;
    bool m_compact = false;
    QVector<RadioStation> m_stations;
    QTimer m_typing;
    QString m_text;
    QString m_status;
    QString m_notice;
    bool m_opened = false;
    bool m_failed = false;
};
