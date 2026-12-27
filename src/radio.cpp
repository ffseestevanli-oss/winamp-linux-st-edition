// radio.cpp — Internet Radio: finds stations and lists them in the media library
#include "radio.h"
#include "constants.h"
#include "finger_scroll.h"
#include "ripper_panel.h"

#include <QHeaderView>
#include <QHostAddress>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QSet>
#include <QSplitter>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>

namespace {

constexpr int kStationLimit = 200;
constexpr const char *kServerList = "all.api.radio-browser.info";

const char *const genreNames[] = {
    "Alternative", "Blues", "Classical", "Country", "Dance", "Easy Listening", "Electronic", "Folk",
    "Funk", "Hip Hop", "House", "Indie", "Jazz", "Latin", "Lounge", "Metal", "News", "Oldies", "Pop",
    "Punk", "Reggae", "Rock", "Soul", "Soundtrack", "Talk", "Techno", "Trance", "World",
    "60s", "70s", "80s", "90s",
};

} // namespace

QString RadioStation::format() const {
    const QString name = codec.compare("UNKNOWN", Qt::CaseInsensitive) == 0 ? QString() : codec;
    if (bitrate <= 0) return name;
    return (name + QStringLiteral(" %1k").arg(bitrate)).trimmed();
}

QVector<RadioStation> RadioStation::fromJson(const QByteArray &json, bool *ok) {
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (ok) *ok = document.isArray();
    QVector<RadioStation> stations;
    QSet<QString> seen;
    const QJsonArray rows = document.array();
    for (const QJsonValue &value : rows) {
        const QJsonObject row = value.toObject();
        // HLS is a playlist of short pieces, which the player does not follow.
        if (row.value("hls").toInt() != 0) continue;
        RadioStation station;
        station.url = row.value("url_resolved").toString().trimmed();
        if (station.url.isEmpty()) station.url = row.value("url").toString().trimmed();
        const QUrl url(station.url);
        if (!url.isValid() || url.host().isEmpty() || (url.scheme() != "http" && url.scheme() != "https")) continue;
        if (seen.contains(station.url)) continue;
        seen.insert(station.url);
        station.id = row.value("stationuuid").toString();
        station.name = row.value("name").toString().simplified();
        if (station.name.isEmpty()) station.name = url.host();
        QStringList tags;
        const QStringList all = row.value("tags").toString().split(',');
        for (const QString &tag : all) {
            if (!tag.trimmed().isEmpty()) tags << tag.simplified();
            if (tags.size() == 3) break;
        }
        station.genre = tags.join(QStringLiteral(", "));
        station.country = row.value("countrycode").toString();
        station.codec = row.value("codec").toString();
        station.bitrate = row.value("bitrate").toInt();
        stations.append(station);
    }
    return stations;
}

RadioDirectory::RadioDirectory(const QString &server, QObject *parent)
    : QObject(parent), m_network(new QNetworkAccessManager(this)) {
    if (!server.isEmpty()) {
        m_servers << server;
        m_serversKnown = true;
    }
}

// The directory runs on several servers. It asks clients to look them up in DNS
// and to choose one at random.
void RadioDirectory::findServers(std::function<void()> done) {
    if (m_serversKnown) {
        done();
        return;
    }
    const auto finish = [this, done] {
        if (!m_serversKnown) {
            m_serversKnown = !m_servers.isEmpty();
            std::shuffle(m_servers.begin(), m_servers.end(), *QRandomGenerator::global());
            // Also there when the lookup by address does not work
            for (const char *known : {"https://de1.api.radio-browser.info", "https://all.api.radio-browser.info"}) {
                if (!m_servers.contains(QLatin1String(known))) m_servers << QLatin1String(known);
            }
        }
        done();
    };
    QHostInfo::lookupHost(kServerList, this, [this, finish](const QHostInfo &info) {
        const QList<QHostAddress> addresses = info.addresses();
        if (addresses.isEmpty()) {
            finish();
            return;
        }
        auto left = std::make_shared<int>(addresses.size());
        for (const QHostAddress &address : addresses) {
            QHostInfo::lookupHost(address.toString(), this, [this, finish, left](const QHostInfo &name) {
                const QString server = QStringLiteral("https://") + name.hostName();
                if (server.endsWith(".radio-browser.info") && !m_servers.contains(server) && !m_serversKnown)
                    m_servers << server;
                if (--*left == 0) finish();
            });
        }
    });
}

void RadioDirectory::get(const QString &path, const QString &query, int firstServer,
                         std::function<void(bool, const QByteArray &)> done) {
    QUrl url(m_servers.at(firstServer) + path);
    url.setQuery(query, QUrl::StrictMode);
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", QByteArray("WinampLinux/") + kWinampVersion);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    request.setTransferTimeout(10000);
#endif
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, path, query, firstServer, done] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            done(true, reply->readAll());
        } else if (firstServer + 1 < m_servers.size()) {
            get(path, query, firstServer + 1, done);
        } else {
            qWarning() << "Internet Radio:" << reply->errorString();
            done(false, {});
        }
    });
}

void RadioDirectory::find(const QString &text, const QString &genre,
                          std::function<void(bool, const QVector<RadioStation> &)> done) {
    const quint64 search = ++m_search;
    QString query = QStringLiteral("hidebroken=true&order=clickcount&reverse=true&limit=%1").arg(kStationLimit);
    if (!text.isEmpty()) query += "&name=" + QString::fromLatin1(QUrl::toPercentEncoding(text));
    if (!genre.isEmpty()) query += "&tag=" + QString::fromLatin1(QUrl::toPercentEncoding(genre.toLower()));
    findServers([this, search, query, done] {
        if (search != m_search) return;
        get(QStringLiteral("/json/stations/search"), query, 0, [this, search, done](bool ok, const QByteArray &json) {
            if (search != m_search) return;
            QVector<RadioStation> stations;
            if (ok) stations = RadioStation::fromJson(json, &ok);
            done(ok, stations);
        });
    });
}

void RadioDirectory::countPlay(const RadioStation &station) {
    if (station.id.isEmpty() || m_servers.isEmpty()) return;
    get("/json/url/" + QString::fromLatin1(QUrl::toPercentEncoding(station.id)), {}, 0, [](bool, const QByteArray &) {});
}

RadioView::RadioView(const QString &server, QWidget *parent)
    : QWidget(parent), m_directory(new RadioDirectory(server, this)) {
    m_genres = new QListWidget;
    m_genres->addItem("Top stations");
    for (const char *name : genreNames) m_genres->addItem(QString::fromLatin1(name));
    m_genres->setCurrentRow(0);

    m_list = new QTreeWidget;
    m_list->setHeaderLabels({"Station", "Genre", "Country", "Format"});
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setAllColumnsShowFocus(true);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setMinimumSectionSize(30);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->setColumnWidth(1, 110);
    m_list->setColumnWidth(2, 60);
    m_list->setColumnWidth(3, 70);

    m_split = new QSplitter;
    m_split->addWidget(m_genres);
    m_split->addWidget(m_list);
    m_split->setStretchFactor(0, 0);
    m_split->setStretchFactor(1, 1);
    m_split->setSizes({100, 360});
    m_split->setChildrenCollapsible(false);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(m_split, 1);
    m_ripper = new RipperPanel;
    m_ripper->hide();
    m_ripper->installEventFilter(this);
    connect(m_ripper, &RipperPanel::changed, this, &RadioView::fitRipper);
    layout->addWidget(m_ripper);

    m_typing.setSingleShot(true);
    m_typing.setInterval(400);
    connect(&m_typing, &QTimer::timeout, this, &RadioView::load);
    connect(m_genres, &QListWidget::currentRowChanged, this, &RadioView::load);
    // After an error, a click on the same genre tries again.
    connect(m_genres, &QListWidget::itemClicked, this, [this] { if (m_failed) load(); });
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &RadioView::changed);
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, [this] {
        const RadioStation station = chosen().value(0);
        m_ripper->setStation({station.name, station.url, station.genre}, station.format());
        fitRipper();
    });
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, &RadioView::playRequested);
}

void RadioView::open() {
    if (m_opened && !m_failed) return;
    m_opened = true;
    load();
}

void RadioView::search(const QString &text) {
    const QString wanted = text.simplified();
    if (wanted == m_text) return;
    m_text = wanted;
    m_typing.start();
}

void RadioView::load() {
    m_typing.stop();
    m_failed = false;
    setStatus("Finding stations...");
    const QString genre = m_genres->currentRow() > 0 ? m_genres->currentItem()->text() : QString();
    m_directory->find(m_text, genre, [this](bool ok, const QVector<RadioStation> &stations) {
        m_failed = !ok;
        if (ok) {
            m_stations = stations;
            m_list->clear();
            QList<QTreeWidgetItem *> rows;
            for (const RadioStation &station : stations) {
                auto *row = new QTreeWidgetItem({station.name, station.genre, station.country, station.format()});
                row->setToolTip(0, station.name);
                row->setToolTip(1, station.genre);
                rows << row;
            }
            m_list->addTopLevelItems(rows);
        }
        setStatus(!ok ? QStringLiteral("Cannot reach the station list")
                  : stations.isEmpty() ? QStringLiteral("No stations found")
                  : stations.size() == 1 ? QStringLiteral("1 station")
                  : QStringLiteral("%1 stations").arg(QLocale().toString(int(stations.size()))));
    });
}

void RadioView::setStatus(const QString &text) {
    m_status = text;
    m_notice.clear();
    emit changed();
}

void RadioView::setNotice(const QString &text) {
    if (text == m_notice) return;
    m_notice = text;
    emit changed();
}

QVector<RadioStation> RadioView::chosen() const {
    QVector<RadioStation> stations;
    for (int row = 0; row < m_list->topLevelItemCount(); ++row) {
        if (m_list->topLevelItem(row)->isSelected()) stations << m_stations.at(row);
    }
    return stations;
}

void RadioView::setCompact(bool on) {
    m_split->setOrientation(on ? Qt::Vertical : Qt::Horizontal);
    m_split->setSizes(on ? QList<int>{150, 400} : QList<int>{100, 360});
    for (int column = 1; column < m_list->columnCount(); ++column) m_list->setColumnHidden(column, on);
    setStyleSheet(on ? QStringLiteral("QListView::item, QTreeView::item { min-height: 36px; }") : QString());
    setFingerScroll(m_genres, on);
    setFingerScroll(m_list, on);
    m_ripper->setCompact(on);
    m_compact = on;
    fitRipper();
}

// In a narrow window the ripper takes the place of the stations, once one is chosen.
void RadioView::fitRipper() {
    m_split->setVisible(!m_compact || m_ripper->isHidden() || (chosen().isEmpty() && m_ripper->ripper()->state() == StreamRipper::Idle));
}

bool RadioView::eventFilter(QObject *watched, QEvent *event) {
    if (event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent) fitRipper();
    return QWidget::eventFilter(watched, event);
}
