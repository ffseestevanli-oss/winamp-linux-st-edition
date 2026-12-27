// library_view.cpp — what the media library window shows inside its frame
#include "app_theme.h"
#include "library_view.h"
#include "album_grid.h"
#include "constants.h"
#include "file_dialogs.h"
#include "finger_scroll.h"
#include "radio.h"
#include "ripper_panel.h"
#include "tag_metadata.h"

#include <QContextMenuEvent>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileSystemModel>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QTabBar>
#include <QThread>
#include <QTreeView>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace {

constexpr int deviceIdRole = Qt::UserRole + 1;

QString lengthText(qint64 ms) {
    if (ms <= 0)
        return QString();
    const qint64 seconds = ms / 1000;
    const QString tail = QStringLiteral("%1").arg(seconds % 60, 2, 10, QLatin1Char('0'));
    if (seconds < 3600)
        return QStringLiteral("%1:%2").arg(seconds / 60).arg(tail);
    return QStringLiteral("%1:%2:%3").arg(seconds / 3600)
        .arg(seconds / 60 % 60, 2, 10, QLatin1Char('0')).arg(tail);
}

// The title, with the artist and album in a smaller line under it
class TwoLineDelegate : public QStyledItemDelegate {
public:
    TwoLineDelegate(const LibraryTrackModel *model, QObject *parent) : QStyledItemDelegate(parent), m_model(model) {}

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QString title = opt.text;
        opt.text.clear();
        opt.widget->style()->drawControl(QStyle::CE_ItemViewItem, &opt, p, opt.widget);
        const LibraryTrack &track = m_model->tracks().at(index.row());
        QStringList parts = {track.artist, track.album};
        parts.removeAll(QString());
        const bool selected = opt.state & QStyle::State_Selected;
        QColor color = opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
        const QRect line = opt.rect.adjusted(6, 5, -4, -5);
        p->save();
        p->setPen(color);
        p->setFont(opt.font);
        p->drawText(line, Qt::AlignLeft | (parts.isEmpty() ? Qt::AlignVCenter : Qt::AlignTop),
                    opt.fontMetrics.elidedText(title, Qt::ElideRight, line.width()));
        QFont small = opt.font;
        small.setPixelSize(12);
        p->setFont(small);
        if (!selected) color.setAlpha(175);
        p->setPen(color);
        p->drawText(line, Qt::AlignLeft | Qt::AlignBottom,
                    p->fontMetrics().elidedText(parts.join(QStringLiteral(" \u00b7 ")), Qt::ElideRight, line.width()));
        p->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return {60, 48}; }

private:
    const LibraryTrackModel *m_model;
};

// Offered in the menu of the album pane. The first one is the default. Sizes
// divide by three so that wheel clicks land on whole rows.
constexpr struct { const char *name; int side; } paneCoverSizes[] = {
    {"Small", 81}, {"Medium", 117}, {"Large", 150},
};

QString trackCountText(int count) {
    return count == 1 ? QStringLiteral("1 track")
                      : QStringLiteral("%1 tracks").arg(QLocale().toString(count));
}

// The playlist files below the music folders and beside the last one opened or saved
QStringList playlistFiles(const QStringList &folders, const QString &lastFolder) {
    const QStringList names = {"*.m3u", "*.m3u8", "*.pls"};
    QStringList found;
    const auto look = [&](const QString &folder, QDirIterator::IteratorFlags flags) {
        QDirIterator it(folder, names, QDir::Files, flags);
        while (it.hasNext() && !QThread::currentThread()->isInterruptionRequested())
            found << QDir::cleanPath(it.next());
    };
    for (const QString &folder : folders) look(folder, QDirIterator::Subdirectories);
    if (!lastFolder.isEmpty()) look(lastFolder, QDirIterator::NoIteratorFlags);
    found.removeDuplicates();
    std::sort(found.begin(), found.end(), [](const QString &a, const QString &b) {
        return QString::compare(QFileInfo(a).fileName(), QFileInfo(b).fileName(), Qt::CaseInsensitive) < 0;
    });
    return found;
}

} // namespace

void LibraryTrackModel::setTracks(const QVector<LibraryTrack> &tracks) {
    beginResetModel();
    m_tracks = tracks;
    sortTracks();
    endResetModel();
}

int LibraryTrackModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_tracks.size();
}

int LibraryTrackModel::columnCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant LibraryTrackModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_tracks.size())
        return {};
    const LibraryTrack &track = m_tracks.at(index.row());
    if (role == Qt::TextAlignmentRole && (index.column() == Number || index.column() == Length))
        return int(Qt::AlignRight | Qt::AlignVCenter);
    if (role != Qt::DisplayRole && role != Qt::ToolTipRole)
        return {};
    switch (index.column()) {
    case Title: return track.displayTitle();
    case Artist: return track.artist;
    case Album: return track.album;
    case Number: return track.track > 0 ? QString::number(track.track) : QString();
    case Genre: return track.genre;
    case Length: return lengthText(track.lengthMs);
    }
    return {};
}

QVariant LibraryTrackModel::headerData(int section, Qt::Orientation orientation, int role) const {
    static const char *const names[] = {"Title", "Artist", "Album", "#", "Genre", "Length"};
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole || section < 0
        || section >= ColumnCount)
        return {};
    return QString::fromLatin1(names[section]);
}

void LibraryTrackModel::sort(int column, Qt::SortOrder order) {
    m_sortColumn = column;
    m_sortOrder = order;
    // Rows move, so a selection kept by row number would point at other songs.
    beginResetModel();
    sortTracks();
    endResetModel();
}

void LibraryTrackModel::sortTracks() {
    if (m_sortColumn < 0)
        return;
    const auto sortBy = [this](auto value) {
        const bool up = m_sortOrder == Qt::AscendingOrder;
        std::stable_sort(m_tracks.begin(), m_tracks.end(),
                         [&](const LibraryTrack &a, const LibraryTrack &b) {
            return up ? value(a, b) < 0 : value(a, b) > 0;
        });
    };
    const auto text = [](QString LibraryTrack::*field) {
        return [field](const LibraryTrack &a, const LibraryTrack &b) {
            return QString::compare(a.*field, b.*field, Qt::CaseInsensitive);
        };
    };
    switch (m_sortColumn) {
    case Title:
        sortBy([](const LibraryTrack &a, const LibraryTrack &b) {
            return QString::compare(a.displayTitle(), b.displayTitle(), Qt::CaseInsensitive);
        });
        break;
    case Artist: sortBy(text(&LibraryTrack::artist)); break;
    case Album: sortBy(text(&LibraryTrack::album)); break;
    case Genre: sortBy(text(&LibraryTrack::genre)); break;
    case Number:
        sortBy([](const LibraryTrack &a, const LibraryTrack &b) { return a.track - b.track; });
        break;
    case Length:
        sortBy([](const LibraryTrack &a, const LibraryTrack &b) { return a.lengthMs - b.lengthMs; });
        break;
    }
}

LibraryView::LibraryView(MediaIndex *index, QWidget *parent) : QWidget(parent), m_index(index) {
    m_tabs = new QTabBar(this);
    for (const char *name : {"All tracks", "Artists", "Albums", "Genres", "Folders", "Playlists", "Devices", "Radio"})
        m_tabs->addTab(QString::fromLatin1(name));
    m_tabs->setDrawBase(false);
    m_tabs->setExpanding(false);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText("Search");
    m_search->setClearButtonEnabled(true);

    m_groupPane = new QWidget;
    m_allGroups = new QPushButton(m_groupPane);
    m_allGroups->setObjectName("allGroups");
    m_allGroups->setCheckable(true);
    m_allGroups->setToolTip("Show the songs of all of them");
    m_coverToggle = new SkinButton(m_groupPane);
    m_coverToggle->setToolTip("Switch between album covers and names");
    m_covers = new CoverLoader(this);
    m_groupList = new AlbumGrid(m_covers);
    m_groupList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    auto *albumHeader = new QHBoxLayout;
    albumHeader->setSpacing(2);
    albumHeader->addWidget(m_allGroups, 1);
    albumHeader->addWidget(m_coverToggle);
    auto *groupLayout = new QVBoxLayout(m_groupPane);
    groupLayout->setContentsMargins(0, 0, 0, 0);
    groupLayout->setSpacing(2);
    groupLayout->addLayout(albumHeader);
    groupLayout->addWidget(m_groupList, 1);
    m_model = new LibraryTrackModel(this);
    m_trackView = new QTreeView;
    m_trackView->setModel(m_model);
    m_trackView->setRootIsDecorated(false);
    m_trackView->setUniformRowHeights(true);
    m_trackView->setAllColumnsShowFocus(true);
    m_trackView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_trackView->header()->setSortIndicator(-1, Qt::AscendingOrder);
    m_trackView->setSortingEnabled(true);
    m_trackView->header()->setStretchLastSection(false);
    m_trackView->header()->setSectionResizeMode(LibraryTrackModel::Title, QHeaderView::Stretch);
    m_trackView->setColumnWidth(LibraryTrackModel::Artist, 110);
    m_trackView->setColumnWidth(LibraryTrackModel::Album, 110);
    m_trackView->setColumnWidth(LibraryTrackModel::Number, 32);
    m_trackView->setColumnWidth(LibraryTrackModel::Genre, 70);
    m_trackView->setColumnWidth(LibraryTrackModel::Length, 52);

    auto *splitter = new QSplitter;
    splitter->addWidget(m_groupPane);
    m_albumPane = new AlbumGrid(m_covers);
    m_albumPane->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_albumPane->setTileSide(paneCoverSizes[0].side);
    m_albumPane->setCoverMode(true);
    auto *trackPane = new QSplitter(Qt::Vertical);
    m_trackPane = trackPane;
    trackPane->addWidget(m_albumPane);
    trackPane->addWidget(m_trackView);
    trackPane->setStretchFactor(0, 0);
    trackPane->setStretchFactor(1, 1);
    trackPane->setChildrenCollapsible(false);
    splitter->addWidget(trackPane);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    splitter->setChildrenCollapsible(false);

    m_folderModel = new QFileSystemModel(this);
    QStringList filters;
    for (const QString &suffix : TagMetadata::audioSuffixes())
        filters << "*." + suffix;
    filters << "*.mp4" << "*.avi" << "*.mkv" << "*.mov" << "*.webm";
    m_folderModel->setNameFilters(filters);
    m_folderModel->setNameFilterDisables(false);
    m_folderView = new QTreeView;
    m_folderView->setObjectName("folders");
    m_folderView->setModel(m_folderModel);
    m_folderView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_folderView->setColumnWidth(0, 260);

    m_pages = new QStackedWidget(this);
    m_pages->addWidget(splitter);
    m_pages->addWidget(m_folderView);
    m_playlistView = new QListWidget;
    m_playlistView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pages->addWidget(m_playlistView);
    m_radio = new RadioView(qEnvironmentVariable("WINAMP_RADIO_SERVER"));
    m_pages->addWidget(m_radio);
    m_devices = new QStackedWidget;
    auto *soon = new QLabel("Phone sync is not in this build yet.");
    soon->setAlignment(Qt::AlignCenter);
    m_devices->addWidget(soon);
    m_pages->addWidget(m_devices);
    updateTabs();

    // The pane on the left
    m_treePane = new QWidget;
    m_tree = new QTreeWidget;
    m_tree->setObjectName("libraryTree");
    m_tree->setHeaderHidden(true);
    m_tree->setIndentation(14);
    m_tree->setFocusPolicy(Qt::StrongFocus);
    m_tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_tree->setRootIsDecorated(false);
    m_tree->setItemsExpandable(false);
    auto *local = new QTreeWidgetItem(m_tree, {"Local Media"});
    local->setFlags(Qt::ItemIsEnabled);
    const auto addPage = [this](QTreeWidgetItem *parent, const char *name, Tab page) {
        auto *item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(m_tree);
        item->setText(0, QString::fromLatin1(name));
        item->setData(0, Qt::UserRole, int(page));
        return item;
    };
    addPage(local, "All tracks", Tracks);
    addPage(local, "Artists", Artists);
    addPage(local, "Albums", Albums);
    addPage(local, "Genres", Genres);
    addPage(local, "Folders", Folders);
    addPage(nullptr, "Playlists", Playlists);
    m_devicesRow = addPage(nullptr, "Devices", Devices);
    m_devicesRow->setExpanded(true);
    addPage(nullptr, "Internet Radio", Radio);
    local->setExpanded(true);
    m_libraryButton = new SkinButton("Library", m_treePane);
    m_libraryButton->setToolTip("Choose the music folders, or look for new songs");
    auto *treeLayout = new QVBoxLayout(m_treePane);
    treeLayout->setContentsMargins(0, 0, 0, 0);
    treeLayout->setSpacing(4);
    treeLayout->addWidget(m_tree, 1);
    treeLayout->addWidget(m_libraryButton);
    m_treePane->setMinimumWidth(90);

    m_shuffleAll = new SkinButton("Shuffle all", this);
    m_shuffle = new SkinButton(this);
    m_play = new SkinButton("Play", this);
    m_enqueue = new SkinButton("Enqueue", this);
    m_rip = new QPushButton("Stream Ripper", this);
    m_rip->setObjectName("ripButton");
    m_rip->setToolTip("Record a station");
    m_playAll = new SkinButton("Play all", this);
    m_playAll->setToolTip("Play every song in the list, whatever is selected");
    m_folders = new SkinButton("Folders...", this);
    m_folders->setToolTip("Choose which folders are in the library");
    m_rescan = new SkinButton("Rescan", this);
    m_rescan->setToolTip("Look for new and changed files. Shift+click reads every file again.");
    m_more = new SkinButton("More", this);
    m_back = new QPushButton(this);
    m_back->setObjectName("back");
    m_more->hide();
    m_back->hide();
    m_status = new QLabel(this);
    // In a narrow window the count gives way before the buttons do.
    m_status->setMinimumWidth(1);
    for (QPushButton *button : findChildren<QPushButton *>())
        button->setFocusPolicy(Qt::NoFocus);

    m_top = new QHBoxLayout;
    m_top->addWidget(m_tabs, 1);
    m_top->addWidget(m_search);
    updateSearchWidth();
    auto *bottom = new QHBoxLayout;
    bottom->addWidget(m_status);
    bottom->addWidget(m_shuffleAll);
    bottom->addWidget(m_shuffle);
    bottom->addStretch(1);
    bottom->addWidget(m_rip);
    bottom->addWidget(m_play);
    bottom->addWidget(m_enqueue);
    bottom->addWidget(m_playAll);
    bottom->addWidget(m_folders);
    bottom->addWidget(m_rescan);
    bottom->addWidget(m_more);
    auto *right = new QWidget;
    auto *layout = new QVBoxLayout(right);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addLayout(m_top);
    layout->addWidget(m_back);
    layout->addWidget(m_pages, 1);
    layout->addLayout(bottom);
    m_body = new QSplitter;
    m_body->addWidget(m_treePane);
    m_body->addWidget(right);
    m_body->setStretchFactor(0, 0);
    m_body->setStretchFactor(1, 1);
    m_body->setChildrenCollapsible(false);
    setTreeWidth(120);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(2, 2, 2, 2);
    outer->addWidget(m_body);

    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        if (!item || !item->data(0, Qt::UserRole).isValid()) return;
        const int page = item->data(0, Qt::UserRole).toInt();
        if (page == Devices) {
            // With one phone, the Devices row shows it too.
            QWidget *top = m_devicePages.size() == 1 ? *m_devicePages.cbegin() : m_devices->widget(0);
            m_devices->setCurrentWidget(m_devicePages.value(item->data(0, deviceIdRole).toString(), top));
        }
        m_tabs->setCurrentIndex(page);
    });
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        if (!item->data(0, Qt::UserRole).isValid()) m_tabs->setCurrentIndex(Tracks); // Local Media itself
    });
    connect(m_libraryButton, &QPushButton::clicked, this, &LibraryView::showLibraryMenu);
    connect(m_playAll, &QPushButton::clicked, this, [this] { act(PlayAll); });
    connect(m_playlistView, &QListWidget::itemSelectionChanged, this, [this] { updateButtons(); });
    connect(m_playlistView, &QListWidget::itemDoubleClicked, this, [this] { act(Play); });
    connect(m_radio, &RadioView::playRequested, this, [this] { act(Play); });
    RipperPanel *ripper = m_radio->ripper();
    connect(m_rip, &QPushButton::clicked, ripper, [ripper] { ripper->setVisible(ripper->isHidden()); });
    connect(ripper, &RipperPanel::changed, this, &LibraryView::updateRipButton);
    connect(ripper, &RipperPanel::listenRequested, this, [this](const QString &url, const QString &name) {
        LibraryTrack station;
        station.path = url;
        station.title = name;
        emit listenRequested(station);
    });
    connect(ripper, &RipperPanel::playRequested, this, [this](const QStringList &files) {
        QVector<LibraryTrack> tracks;
        for (const QString &file : files) {
            const MediaFacts facts = TagMetadata::readFacts(file);
            LibraryTrack track;
            track.path = file;
            track.title = facts.tags.title;
            track.artist = facts.tags.artist;
            track.lengthMs = facts.lengthMs;
            tracks.append(track);
        }
        emit playRequested(tracks, 0, false);
    });
    // New recordings show up in the library when they are in one of its folders.
    connect(ripper->ripper(), &StreamRipper::finished, this, [this, ripper] {
        const QString folder = ripper->ripper()->folder();
        for (const QString &root : m_index->folders()) {
            if (folder.isEmpty() || !folder.startsWith(QDir(root).absolutePath() + '/')) continue;
            if (!m_index->isScanning()) m_index->rescan();
            break;
        }
    });
    connect(m_radio, &RadioView::changed, this, [this] {
        if (tab() != Radio) return;
        updateButtons();
        updateStatus();
    });
    connect(m_tabs, &QTabBar::currentChanged, this, [this] {
        m_opened = false;
        const bool radio = tab() == Radio;
        if (radio != m_searchesRadio) {
            m_searchesRadio = radio;
            const QSignalBlocker quiet(m_search);
            const QString text = m_search->text();
            m_search->setText(m_otherSearch);
            m_otherSearch = text;
        }
        const auto pageOf = [](const QTreeWidgetItem *item) {
            const QVariant page = item ? item->data(0, Qt::UserRole) : QVariant();
            return page.isValid() ? page.toInt() : -1;
        };
        for (QTreeWidgetItemIterator it(m_tree); *it && pageOf(m_tree->currentItem()) != tab(); ++it) {
            if (pageOf(*it) != tab()) continue;
            // The tab brings back the phone that it showed last.
            QTreeWidgetItem *phone = tab() == Devices ? deviceRow(m_devicePages.key(m_devices->currentWidget())) : nullptr;
            m_tree->setCurrentItem(phone ? phone : *it);
        }
        if (radio) m_radio->open();
        if (tab() == Playlists) findPlaylists();
        rebuild();
    });
    connect(m_back, &QPushButton::clicked, this, [this] { openGroup(false); });
    connect(m_more, &QPushButton::clicked, this, &LibraryView::showMore);
    connect(m_groupList, &QListWidget::itemClicked, this, [this] { openGroup(true); });
    connect(m_allGroups, &QPushButton::clicked, this, [this] { openGroup(true); });
    connect(m_search, &QLineEdit::textChanged, this, [this] { rebuild(); });
    connect(m_groupList, &QListWidget::itemSelectionChanged, this, [this] { showSelection(); });
    connect(m_allGroups, &QPushButton::clicked, this, [this] {
        m_groupList->clearSelection();
        m_albumPane->clearSelection();
        updateGroupHeader(); // a second click must not switch it off
    });
    connect(m_coverToggle, &QPushButton::clicked, this, [this] { setAlbumCovers(!m_albumCovers); });
    connect(m_groupList, &QListWidget::itemDoubleClicked, this, [this] { act(Play); });
    // An artist or genre that is already chosen brings back the songs of every album.
    connect(m_groupList, &QListWidget::itemClicked, m_albumPane, &QListWidget::clearSelection);
    connect(m_albumPane, &QListWidget::itemSelectionChanged, this, [this] { showTracks(); });
    connect(m_albumPane, &QListWidget::itemDoubleClicked, this, [this] { act(Play); });
    connect(m_trackView, &QTreeView::doubleClicked, this, [this](const QModelIndex &row) {
        emit playRequested(m_model->tracks(), row.row(), false);
    });
    connect(m_folderView, &QTreeView::doubleClicked, this, [this] { act(Enqueue); });
    connect(m_trackView->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this] { updateButtons(); });
    connect(m_model, &QAbstractItemModel::modelReset, this, [this] { updateButtons(); });
    connect(m_folderView->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this] { updateButtons(); });
    for (QAbstractItemView *view : {static_cast<QAbstractItemView *>(m_groupList),
                                    static_cast<QAbstractItemView *>(m_albumPane),
                                    static_cast<QAbstractItemView *>(m_trackView),
                                    static_cast<QAbstractItemView *>(m_folderView),
                                    static_cast<QAbstractItemView *>(m_playlistView),
                                    static_cast<QAbstractItemView *>(m_radio->stationList())}) {
        view->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(view, &QWidget::customContextMenuRequested, this,
                [this, view](const QPoint &pos) { showContextMenu(view->viewport(), pos); });
    }
    connect(m_shuffleAll, &QPushButton::clicked, this, &LibraryView::shuffleAll);
    connect(m_shuffle, &QPushButton::clicked, this, [this] { act(Shuffle); });
    connect(m_play, &QPushButton::clicked, this, [this] { act(Play); });
    connect(m_enqueue, &QPushButton::clicked, this, [this] { act(Enqueue); });
    connect(m_folders, &QPushButton::clicked, this, &LibraryView::chooseFolders);
    connect(m_rescan, &QPushButton::clicked, this, [this] {
        m_covers->clear();
        m_index->rescan(QGuiApplication::keyboardModifiers() & Qt::ShiftModifier);
        updateStatus();
    });

    connect(m_index, &MediaIndex::foldersChanged, this, &LibraryView::setFolderRoot);
    connect(m_index, &MediaIndex::tracksChanged, this, [this] { rebuild(); });
    connect(m_index, &MediaIndex::scanProgress, this, [this](int done, int total) {
        // Keep the buttons still while the count grows.
        const QString widest = QLocale().toString(total);
        m_status->setMinimumWidth(qMin(width() / 4, m_status->fontMetrics().horizontalAdvance(
            QStringLiteral("Scanning %1 of %1").arg(widest))));
        if (ownPage()) return;
        showStatus(QStringLiteral("Scanning %1 of %2")
                              .arg(QLocale().toString(done), QLocale().toString(total)));
    });
    connect(m_index, &MediaIndex::scanFinished, this, [this] { updateStatus(); });
    setFolderRoot();
    setTree(true);
    m_tree->setCurrentItem(local->child(0));
    rebuild();
}

LibraryView::~LibraryView() {
    if (!m_playlistSearch) return;
    m_playlistSearch->requestInterruption();
    m_playlistSearch->wait();
    delete m_playlistSearch;
}

void LibraryView::setTree(bool on) {
    m_showTree = on;
    m_treePane->setVisible(on);
    m_tabs->setVisible(!on);
    updateSearchWidth();
    updatePanes();
}

void LibraryView::setDevicesPage(QWidget *page) {
    QWidget *old = m_devices->widget(0);
    const bool shown = m_devices->currentWidget() == old;
    m_devices->insertWidget(0, page);
    if (shown) m_devices->setCurrentWidget(page);
    m_devices->removeWidget(old);
    delete old;
    m_ownDevicesPage = true;
    updateTabs();
}

QTreeWidgetItem *LibraryView::deviceRow(const QString &id) const {
    for (int i = 0; !id.isEmpty() && i < m_devicesRow->childCount(); ++i) {
        if (m_devicesRow->child(i)->data(0, deviceIdRole).toString() == id) return m_devicesRow->child(i);
    }
    return nullptr;
}

void LibraryView::addDevice(const QString &id, const QString &name, QWidget *page) {
    QTreeWidgetItem *row = deviceRow(id);
    if (!row) {
        row = new QTreeWidgetItem(m_devicesRow);
        row->setData(0, Qt::UserRole, int(Devices));
        row->setData(0, deviceIdRole, id);
    }
    row->setText(0, name);
    row->setToolTip(0, name);
    QWidget *old = m_devicePages.value(id);
    if (old != page) {
        m_devices->addWidget(page);
        // The first phone comes up by itself for someone who is waiting on the Devices
        // page, and without the pane, where there is no row to click.
        const bool waiting = !m_showTree || m_tree->currentItem() == m_devicesRow;
        const bool show = old ? m_devices->currentWidget() == old : m_devicePages.isEmpty() && waiting;
        if (show) m_devices->setCurrentWidget(page);
        m_devicePages.insert(id, page);
        delete old;
    }
    updateTabs();
}

void LibraryView::removeDevice(const QString &id) {
    QTreeWidgetItem *row = deviceRow(id);
    if (!row) return;
    if (m_tree->currentItem() == row) m_tree->setCurrentItem(m_devicesRow);
    delete row;
    delete m_devicePages.take(id);
    if (!m_devicePages.values().contains(m_devices->currentWidget())) m_devices->setCurrentIndex(0);
    updateTabs();
}

// The pane always has every row. A Devices tab with nothing to show would only
// take room. In a phone-sized window the tabs fit without Playlists, and with
// Devices only while a phone is there.
void LibraryView::updateTabs() {
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    m_tabs->setTabVisible(Devices, (m_ownDevicesPage && !m_compact) || !m_devicePages.isEmpty());
    m_tabs->setTabVisible(Playlists, !m_compact);
#endif
}

int LibraryView::treeWidth() const {
    return m_body->sizes().value(0);
}

void LibraryView::setTreeWidth(int width) {
    const int total = qMax(m_body->width(), width + 1);
    m_body->setSizes({width, total - width});
}

void LibraryView::updateSearchWidth() {
    const bool wide = m_compact || m_showTree;
    m_search->setMinimumWidth(wide ? 0 : 130);
    m_search->setMaximumWidth(wide ? QWIDGETSIZE_MAX : 130);
}

void LibraryView::findPlaylists() {
    if (m_playlistSearch) return;
    const QStringList folders = m_index->folders();
    const QString last = QSettings(configPath(), QSettings::IniFormat).value(kPlaylistDirKey).toString();
    auto found = std::make_shared<QStringList>();
    QThread *thread = QThread::create([folders, last, found] { *found = playlistFiles(folders, last); });
    m_playlistSearch = thread;
    connect(thread, &QThread::finished, this, [this, thread, found] {
        m_playlistSearch = nullptr;
        thread->deleteLater();
        showPlaylists(*found);
    });
    thread->start();
}

void LibraryView::showPlaylists(const QStringList &files) {
    const QListWidgetItem *current = m_playlistView->currentItem();
    const QString chosen = current ? current->data(Qt::UserRole).toString() : QString();
    m_playlistView->clear();
    for (const QString &file : files) {
        auto *item = new QListWidgetItem(QFileInfo(file).completeBaseName(), m_playlistView);
        item->setData(Qt::UserRole, file);
        item->setToolTip(file);
        if (file == chosen) m_playlistView->setCurrentItem(item);
    }
    rebuild();
}

void LibraryView::setColors(const LibraryColors &colors) {
    for (QPushButton *button : {m_coverToggle, m_shuffleAll, m_shuffle, m_play, m_playAll, m_enqueue,
                                m_rescan, m_folders, m_more, m_libraryButton})
        static_cast<SkinButton *>(button)->setLook(colors.button);
    m_radio->ripper()->setButtonLook(colors.button);
    m_groupList->setColors(colors.list, colors.listText);
    m_albumPane->setColors(colors.list, colors.listText);
    // Halfway between a button and its text, for buttons that are off
    const QColor faded((colors.header.red() + colors.headerText.red()) / 2,
                       (colors.header.green() + colors.headerText.green()) / 2,
                       (colors.header.blue() + colors.headerText.blue()) / 2);
    QString style = QStringLiteral(
        "* { color: @windowText; font-size: 11px; }"
        "QListView, QTreeView, QLineEdit { background: @list; color: @text; border: 1px solid @line; }"
        "QListView::item:selected, QTreeView::item:selected { background: @selection; color: @picked; }"
        "#libraryTree { show-decoration-selected: 0; outline: 0; }"
        "#libraryTree::item { padding: 1px 3px; }"
        "#libraryTree::item:selected { background: @text; color: @list; }"
        "QSplitter::handle { background: transparent; }"
        "QHeaderView { background: @header; }"
        "QHeaderView::section { background: @header; color: @headText; border: none;"
        " border-right: 1px solid @line; padding: 2px 4px; }"
        "QPushButton { background: @header; color: @headText; border: 1px solid @line; padding: 3px 8px; }"
        "QPushButton:hover { background: @line; }"
        "QPushButton:pressed { background: @list; }"
        "QPushButton:disabled { color: @faded; }"
        "#allGroups { background: @list; color: @text; text-align: left; }"
        "#allGroups:checked { background: @text; color: @list; }"
        "QTabBar { background: transparent; }"
        "QTabBar::tab { background: @window; border: 1px solid @line; padding: 3px 7px; margin-right: 1px; }"
        "QTabBar::tab:selected { background: @line; }"
        "QScrollBar { background: @window; }"
        "QScrollBar:vertical { width: 12px; } QScrollBar:horizontal { height: 12px; }"
        "QScrollBar::handle { background: @header; border: 1px solid @line; }"
        "QScrollBar::handle:vertical { min-height: 20px; }"
        "QScrollBar::handle:horizontal { min-width: 20px; }"
        "QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }"
        "QScrollBar::add-page, QScrollBar::sub-page { background: none; }"
        "QAbstractScrollArea::corner { background: @window; }");
    style += RipperPanel::styleSheet();
    // Classic skins have no button in these colors, so it is the same in all of them.
    if (colors.button.isValid())
        style += QStringLiteral("#ripButton { background: #06303c; color: #ff8a78; border: 1px solid #2f7f92; font-weight: bold; }"
                                "#ripButton:hover { background: #0a4454; } #ripButton:pressed { background: #03181e; }");
    const QPair<const char *, QColor> names[] = {
        {"@windowText", colors.windowText}, {"@window", colors.window},
        {"@headText", colors.headerText},   {"@header", colors.header},
        {"@list", colors.list},             {"@text", colors.listText},
        {"@selection", colors.selection},   {"@line", colors.line},
        {"@faded", faded},
        {"@faint", QColor((colors.list.red() + colors.listText.red()) / 2,
                          (colors.list.green() + colors.listText.green()) / 2,
                          (colors.list.blue() + colors.listText.blue()) / 2)},
        {"@picked", colors.selectionText.isValid() ? colors.selectionText : colors.listText},
    };
    for (const auto &name : names)
        style.replace(QLatin1String(name.first), name.second.name());
    setStyleSheet(style);
    m_colors = colors;
    updateRipButton();
    emit colorsChanged(colors);
}

void LibraryView::setAlbumCovers(bool on) {
    m_albumCovers = on;
    updateGroupHeader();
}

void LibraryView::setRadioNotice(const QString &text) {
    m_radio->setNotice(text);
}

void LibraryView::setPaneCoverSize(int side) {
    for (const auto &size : paneCoverSizes) {
        if (size.side == side)
            m_albumPane->setTileSide(side);
    }
}

int LibraryView::paneCoverSize() const {
    return m_albumPane->tileSide();
}

void LibraryView::updateGroupHeader() {
    const Tab current = tab();
    const bool albums = current == Albums;
    const bool groups = albums || current == Artists || current == Genres;
    m_allGroups->setVisible(groups);
    m_coverToggle->setVisible(albums);
    m_groupList->setCoverMode(albums && m_albumCovers);
    m_coverToggle->setText(m_albumCovers ? "Names" : "Covers");
    if (!groups)
        return;
    const int count = m_groups.size();
    const QString kind = QStringLiteral("%1%2").arg(
        QLatin1String(albums ? "album" : current == Artists ? "artist" : "genre"),
        QLatin1String(count == 1 ? "" : "s"));
    m_allGroups->setText(QStringLiteral("All (%1 %2)").arg(QLocale().toString(count), kind));
    m_allGroups->setChecked(!m_groupList->selectionModel()->hasSelection()
                            && !m_albumPane->selectionModel()->hasSelection());
}

void LibraryView::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    // The saved library is on screen at once. Look for changes behind it.
    if (!m_checkedFolders) {
        m_checkedFolders = true;
        if (!m_index->isScanning()) m_index->rescan(); // the welcome setup may have started it
        updateStatus();
    }
}

LibraryView::Tab LibraryView::tab() const {
    return static_cast<Tab>(m_tabs->currentIndex());
}

void LibraryView::rebuild() {
    const Tab current = tab();
    const QVector<LibraryTrack> &all = m_index->tracks();
    const QStringList words =
        m_search->text().split(QLatin1Char(' '), Qt::SkipEmptyParts);

    m_matches.clear();
    m_matches.reserve(all.size());
    for (int i = 0; i < all.size(); ++i) {
        const LibraryTrack &t = all.at(i);
        const bool match = std::all_of(words.cbegin(), words.cend(), [&t](const QString &word) {
            return t.displayTitle().contains(word, Qt::CaseInsensitive)
                || t.artist.contains(word, Qt::CaseInsensitive)
                || t.albumArtist.contains(word, Qt::CaseInsensitive)
                || t.album.contains(word, Qt::CaseInsensitive)
                || t.genre.contains(word, Qt::CaseInsensitive);
        });
        if (match)
            m_matches.append(i);
    }

    m_pages->setCurrentIndex(current == Folders ? 1 : current == Playlists ? 2 : current == Radio ? 3 : current == Devices ? 4 : 0);
    if (current == Radio) m_radio->search(m_search->text());
    for (int i = 0; current == Playlists && i < m_playlistView->count(); ++i) {
        QListWidgetItem *item = m_playlistView->item(i);
        const bool match = std::all_of(words.cbegin(), words.cend(), [item](const QString &word) {
            return item->text().contains(word, Qt::CaseInsensitive);
        });
        item->setHidden(!match);
        if (!match) item->setSelected(false);
    }
    m_search->setEnabled(current != Folders && current != Devices);

    const QSignalBlocker blocker(m_groupList);
    m_groupList->clear();
    m_groups.clear();
    if (current == Artists || current == Albums || current == Genres) {
        m_groups = makeGroups(m_matches, current);
        fillList(m_groupList, m_groups, current == Albums);
    }
    showSelection();
    updateStatus();
}

QVector<LibraryView::Group> LibraryView::makeGroups(const QVector<int> &tracks, Tab kind) const {
    const QVector<LibraryTrack> &all = m_index->tracks();
    QVector<Group> groups;
    QHash<QString, int> byKey;
    for (int i : tracks) {
        const LibraryTrack &t = all.at(i);
        const QString name = kind == Artists ? t.artist : kind == Albums ? t.album : t.genre;
        const QString key = kind == Albums ? t.albumKey() : name.toLower();
        auto it = byKey.find(key);
        if (it == byKey.end()) {
            it = byKey.insert(key, groups.size());
            groups.append({name, {}});
        }
        groups[it.value()].tracks.append(i);
    }
    if (kind == Albums) {
        for (Group &group : groups) {
            if (group.name.isEmpty())
                continue;
            const LibraryTrack &first = all.at(group.tracks.first());
            QString artist = first.albumArtist;
            if (artist.isEmpty()) {
                const bool same = std::all_of(
                    group.tracks.cbegin(), group.tracks.cend(), [&](int i) {
                        return all.at(i).artist.compare(first.artist, Qt::CaseInsensitive) == 0;
                    });
                artist = same ? first.artist : QStringLiteral("Various artists");
            }
            if (!artist.isEmpty())
                group.name += QStringLiteral(" - ") + artist;
        }
    }
    // Files without the tag go last.
    std::sort(groups.begin(), groups.end(), [](const Group &a, const Group &b) {
        if (a.name.isEmpty() != b.name.isEmpty())
            return b.name.isEmpty();
        return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
    });
    const QString unknown = kind == Artists ? "Unknown artist"
        : kind == Albums ? "Unknown album" : "No genre";
    for (Group &group : groups) {
        if (group.name.isEmpty())
            group.name = unknown;
    }
    return groups;
}

void LibraryView::fillList(AlbumGrid *list, const QVector<Group> &groups, bool albums) const {
    const QVector<LibraryTrack> &all = m_index->tracks();
    for (const Group &group : groups) {
        list->addItem(QStringLiteral("%1 (%2)").arg(group.name).arg(group.tracks.size()));
        if (!albums)
            continue;
        const LibraryTrack &first = all.at(group.tracks.first());
        QStringList files;
        for (int i : group.tracks) {
            files << all.at(i).path;
            if (files.size() == 3)
                break;
        }
        // Songs without an album tag don't share a cover.
        if (first.albumKey().isEmpty())
            files.clear();
        AlbumGrid::setAlbum(list->item(list->count() - 1), group.name,
                            first.path + QLatin1Char('|') + QString::number(first.modifiedMs),
                            files);
    }
}

QVector<LibraryView::Group> LibraryView::selectedGroups(const AlbumGrid *list,
                                                        const QVector<Group> &groups) {
    QVector<int> rows;
    for (const QModelIndex &row : list->selectionModel()->selectedIndexes())
        rows.append(row.row());
    std::sort(rows.begin(), rows.end());
    QVector<Group> chosen;
    for (int row : std::as_const(rows))
        chosen.append(groups.at(row));
    return chosen;
}

void LibraryView::showSelection() {
    QVector<int> rows;
    if (tab() == Artists || tab() == Genres) {
        const QVector<Group> groups = selectedGroups(m_groupList, m_groups);
        if (groups.isEmpty())
            rows = m_matches;
        for (const Group &group : groups)
            rows += group.tracks;
    }
    {
        const QSignalBlocker blocker(m_albumPane);
        m_albumPane->clear();
        m_albumGroups = makeGroups(rows, Albums);
        fillList(m_albumPane, m_albumGroups, true);
        m_albumPane->scrollToTop();
    }
    m_albumPane->setVisible(!rows.isEmpty());
    showTracks();
}

void LibraryView::showTracks() {
    QVector<Group> groups = selectedGroups(m_albumPane, m_albumGroups);
    if (groups.isEmpty())
        groups = selectedGroups(m_groupList, m_groups);
    QVector<int> rows;
    if (groups.isEmpty())
        rows = m_matches;
    for (const Group &group : std::as_const(groups))
        rows += group.tracks;
    QVector<LibraryTrack> tracks;
    tracks.reserve(rows.size());
    for (int row : std::as_const(rows))
        tracks.append(m_index->tracks().at(row));
    m_model->setTracks(tracks);
    updateGroupHeader();
    updatePanes();
    updateButtons();
}

void LibraryView::updatePanes() {
    const Tab current = tab();
    const bool groups = current == Artists || current == Albums || current == Genres;
    m_groupPane->setVisible(groups && !(m_compact && m_opened));
    m_trackPane->setVisible(!groups || !m_compact || m_opened);
    m_back->setVisible(m_compact && groups && m_opened);
    const auto chosen = m_groupList->selectedItems();
    m_back->setText(QChar(0x2039) + QStringLiteral("  ")
                    + (chosen.size() == 1 ? QString(m_groups.at(m_groupList->row(chosen.first())).name).replace('&', "&&")
                                          : m_tabs->tabText(current)));
    // The list on the left already says this, so leave the room to the titles.
    // In the compact view the title's second line has the artist and album.
    using M = LibraryTrackModel;
    m_trackView->setColumnHidden(M::Artist, m_compact || current == Artists);
    m_trackView->setColumnHidden(M::Album, m_compact || current == Albums);
    m_trackView->setColumnHidden(M::Genre, m_compact || current == Genres);
    m_trackView->setColumnHidden(M::Number, m_compact);
    // Without a folder there is nothing to shuffle yet.
    const bool empty = m_index->folders().isEmpty();
    // Stations and playlist files are not shuffled, and need no music folder.
    // With the pane on the left, its Library button has the folders and Rescan.
    const bool own = ownPage();
    const bool lists = current != Devices;
    m_status->setVisible(!m_compact && lists);
    m_search->setVisible(lists);
    m_play->setVisible(lists);
    m_enqueue->setVisible(lists);
    m_rip->setVisible(current == Radio);
    m_shuffle->setVisible(!m_compact && !own && !(m_showTree && empty));
    m_rescan->setVisible(!m_compact && !m_showTree && !own);
    m_folders->setVisible(!own && (empty || (!m_compact && !m_showTree)));
    m_shuffleAll->setVisible(!own && (!m_compact || !empty));
    m_playAll->setVisible(m_showTree && !own && current != Folders);
    m_more->setVisible(m_compact && lists);
}

void LibraryView::openGroup(bool open) {
    if (!m_compact || open == m_opened) return;
    m_opened = open;
    if (open) updatePanes();
    else m_groupList->clearSelection();
    showSelection();
    if (open) m_trackView->scrollToTop(); // not where the last songs were left
}

void LibraryView::setCompact(bool on) {
    if (on == m_compact) return;
    m_compact = on;
    m_opened = on && m_groupList->selectionModel()->hasSelection();
    m_top->setDirection(on ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    updateSearchWidth();
    m_radio->setCompact(on);
    updateRipButton();
    updateTabs();
    m_tabs->setExpanding(on);
    m_tabs->setTabText(Tracks, on ? "Songs" : "All tracks");
    m_tabs->setTabText(Devices, on ? "Phone" : "Devices");
    m_tabs->setUsesScrollButtons(!on);
    if (on && !m_twoLines) m_twoLines = new TwoLineDelegate(m_model, this);
    m_trackView->setColumnWidth(LibraryTrackModel::Length, on ? 64 : 52);
    m_trackView->setItemDelegateForColumn(LibraryTrackModel::Title, on ? m_twoLines : nullptr);
    m_groupList->setRoomyRows(on);
    for (QAbstractItemView *view : {static_cast<QAbstractItemView *>(m_groupList),
                                    static_cast<QAbstractItemView *>(m_albumPane),
                                    static_cast<QAbstractItemView *>(m_trackView),
                                    static_cast<QAbstractItemView *>(m_folderView),
                                    static_cast<QAbstractItemView *>(m_playlistView)}) {
        setFingerScroll(view, on);
    }
    if (!on) m_trackView->setVerticalScrollMode(QAbstractItemView::ScrollPerItem);
    for (int column = 1; column < m_folderModel->columnCount(); ++column)
        m_folderView->setColumnHidden(column, on); // size, type and date
    m_folderView->header()->setStretchLastSection(true);
    m_folderView->setVerticalScrollMode(m_trackView->verticalScrollMode());
    updatePanes();
    updateStatus();
    m_trackView->doItemsLayout();
}

void LibraryView::showMore() {
    QMenu menu(this);
    menu.setStyleSheet(waMenuStyle());
    QAction *shuffle = ownPage() ? nullptr : menu.addAction(m_shuffle->text());
    if (shuffle) shuffle->setEnabled(m_shuffle->isEnabled());
    menu.addSeparator();
    QAction *folders = menu.addAction(m_folders->text());
    QAction *rescan = menu.addAction(m_rescan->text());
    const QSize size = menu.sizeHint();
    const QAction *chosen = menu.exec(m_more->mapToGlobal(QPoint(m_more->width() - size.width(), -size.height() - 2)));
    if (!chosen) return;
    if (chosen == shuffle) act(Shuffle);
    else if (chosen == folders) chooseFolders();
    else if (chosen == rescan) m_rescan->click();
}

void LibraryView::updateButtons() {
    const Tab current = tab();
    if (ownPage()) {
        const bool any = current == Radio ? !m_radio->stationList()->selectedItems().isEmpty()
                                          : !m_playlistView->selectedItems().isEmpty();
        m_shuffle->setEnabled(false);
        m_play->setEnabled(any);
        m_enqueue->setEnabled(any);
        return;
    }
    const bool filtered = !m_search->text().trimmed().isEmpty();
    m_shuffleAll->setText(filtered && current != Folders ? "Shuffle results" : "Shuffle all");
    m_shuffleAll->setEnabled(current == Folders ? !m_index->tracks().isEmpty()
                                                : !m_matches.isEmpty());

    // The pane is empty on the tabs that don't show it.
    const int chosenAlbums = m_albumPane->selectionModel()->selectedIndexes().size();
    static const char *const names[] = {"selected", "artist", "album", "genre", "folder"};
    const int chosen = chosenAlbums > 0 ? chosenAlbums
        : current == Tracks ? m_trackView->selectionModel()->selectedRows().size()
        : current == Folders ? m_folderView->selectionModel()->selectedRows().size()
                             : m_groupList->selectionModel()->selectedIndexes().size();
    const QString kind = QString::fromLatin1(names[chosenAlbums > 0 ? Albums : current]);
    QString label = QStringLiteral("Shuffle ") + kind;
    if (chosen > 1 && current != Tracks)
        label = QStringLiteral("Shuffle %1 %2s").arg(chosen).arg(kind);
    m_shuffle->setText(label);
    m_shuffle->setEnabled(chosen > 0);
    const bool canPlay = current == Folders ? chosen > 0 : !m_model->tracks().isEmpty();
    m_play->setEnabled(canPlay);
    m_enqueue->setEnabled(canPlay);
    m_playAll->setEnabled(canPlay);
}

void LibraryView::updateRipButton() {
    const RipperPanel *panel = m_radio->ripper();
    const StreamRipper *ripper = panel->ripper();
    m_rip->setIcon(panel->lamp(10));
    m_rip->setIconSize({10, 10});
    m_rip->setText(ripper->isLive() ? "REC " + RipperPanel::clockText(ripper->seconds())
                   : m_compact ? QStringLiteral("Rip") : QStringLiteral("Stream Ripper"));
}

void LibraryView::showStatus(const QString &text) {
    m_status->setText(text);
    if (tab() == Radio) {
        m_search->setPlaceholderText(m_compact ? text : QStringLiteral("Search stations"));
        return;
    }
    // The compact view has no line for it. A hint in the search field says it there.
    const bool count = !m_index->isScanning() && !m_index->folders().isEmpty();
    m_search->setPlaceholderText(!m_compact ? "Search" : count ? "Search " + trackCountText(m_index->tracks().size()) : text);
}

void LibraryView::updateStatus() {
    updatePanes();
    if (tab() == Devices) return;
    if (tab() == Radio) {
        showStatus(m_radio->status());
        return;
    }
    if (tab() == Playlists) {
        const int count = m_playlistView->count();
        showStatus(m_playlistSearch ? QStringLiteral("Looking for playlists...")
                   : count == 0 ? QStringLiteral("No playlists in the music folders")
                   : count == 1 ? QStringLiteral("1 playlist") : QStringLiteral("%1 playlists").arg(count));
        return;
    }
    if (m_index->isScanning()) {
        showStatus("Scanning...");
        return;
    }
    m_status->setMinimumWidth(1);
    const int total = m_index->tracks().size();
    if (m_index->folders().isEmpty())
        showStatus("Choose a music folder to start");
    else if (m_matches.size() != total)
        showStatus(QStringLiteral("%1 of %2").arg(QLocale().toString(int(m_matches.size())),
                                                         trackCountText(total)));
    else
        showStatus(trackCountText(total));
}

void LibraryView::act(Action action) {
    if (tab() == Radio) {
        const QVector<RadioStation> stations = m_radio->chosen();
        if (stations.isEmpty()) return;
        QVector<LibraryTrack> rows;
        for (const RadioStation &station : stations) {
            LibraryTrack row;
            row.path = station.url;
            row.title = station.name;
            rows.append(row);
        }
        if (action != Enqueue) m_radio->countPlay(stations.first());
        emit stationsRequested(rows, action != Enqueue);
        return;
    }
    if (tab() == Devices) return;
    if (tab() == Playlists) {
        const auto chosen = m_playlistView->selectedItems();
        if (!chosen.isEmpty())
            emit playlistRequested(chosen.first()->data(Qt::UserRole).toString(), action != Enqueue);
        return;
    }
    const auto send = [this, action](const QVector<LibraryTrack> &tracks) {
        if (tracks.isEmpty())
            return;
        if (action == Enqueue)
            emit enqueueRequested(tracks);
        else
            emit playRequested(tracks, 0, action == Shuffle);
    };

    if (tab() == Folders) {
        QStringList paths;
        for (const QModelIndex &row : m_folderView->selectionModel()->selectedRows())
            paths << m_folderModel->filePath(row);
        if (!paths.isEmpty())
            m_index->collect(paths, send);
        return;
    }
    QVector<int> rows;
    for (const QModelIndex &row : m_trackView->selectionModel()->selectedRows())
        rows.append(row.row());
    // The group button names the group, so songs picked on the right don't narrow it.
    if (rows.isEmpty() || action == PlayAll || (action == Shuffle && tab() != Tracks)) {
        send(m_model->tracks());
        return;
    }
    std::sort(rows.begin(), rows.end());
    QVector<LibraryTrack> tracks;
    for (int row : std::as_const(rows))
        tracks.append(m_model->tracks().at(row));
    send(tracks);
}

void LibraryView::shuffleAll() {
    QVector<LibraryTrack> tracks;
    if (tab() == Folders) {
        tracks = m_index->tracks();
    } else {
        tracks.reserve(m_matches.size());
        for (int row : std::as_const(m_matches))
            tracks.append(m_index->tracks().at(row));
    }
    if (!tracks.isEmpty())
        emit playRequested(tracks, 0, true);
}

void LibraryView::showContextMenu(QWidget *view, const QPoint &pos) {
    QMenu menu(this);
    menu.setStyleSheet(waMenuStyle());
    QAction *play = menu.addAction(m_play->text());
    play->setEnabled(m_play->isEnabled());
    QAction *shuffle = ownPage() ? nullptr : menu.addAction(m_shuffle->text());
    if (shuffle) shuffle->setEnabled(m_shuffle->isEnabled());
    QAction *enqueue = menu.addAction(m_enqueue->text());
    enqueue->setEnabled(m_enqueue->isEnabled());
    QHash<const QAction *, int> sizes;
    if (view == m_albumPane->viewport()) {
        menu.addSeparator();
        QMenu *covers = menu.addMenu("Cover size");
        for (const auto &size : paneCoverSizes) {
            QAction *action = covers->addAction(QString::fromLatin1(size.name));
            action->setCheckable(true);
            action->setChecked(size.side == paneCoverSize());
            sizes.insert(action, size.side);
        }
    }
    const QAction *chosen = menu.exec(view->mapToGlobal(pos));
    if (!chosen) return;
    if (chosen == play) act(Play);
    else if (chosen == shuffle) act(Shuffle);
    else if (chosen == enqueue) act(Enqueue);
    else if (sizes.contains(chosen)) setPaneCoverSize(sizes.value(chosen));
}

void LibraryView::chooseFolders() {
    QMenu menu(this);
    menu.setStyleSheet(waMenuStyle());
    addFolderActions(&menu);
    menu.exec(QCursor::pos());
}

void LibraryView::showLibraryMenu() {
    QMenu menu(this);
    menu.setStyleSheet(waMenuStyle());
    addFolderActions(&menu);
    menu.addSeparator();
    connect(menu.addAction("Rescan"), &QAction::triggered, m_rescan, &QPushButton::click);
    connect(menu.addAction("Read every file again"), &QAction::triggered, this, [this] {
        m_covers->clear();
        m_index->rescan(true);
        updateStatus();
    });
    menu.exec(m_libraryButton->mapToGlobal(QPoint(0, -menu.sizeHint().height())));
}

void LibraryView::addFolderActions(QMenu *menu) {
    const auto change = [this](const QStringList &folders) {
        m_index->setFolders(folders);
        updateStatus();
    };
    connect(menu->addAction("Add folder..."), &QAction::triggered, this, [this, change] {
        const QStringList folders = m_index->folders();
        const QString folder = QFileDialog::getExistingDirectory(
            this, "Add a music folder", folders.value(0, QDir::homePath()));
        if (!folder.isEmpty()) change(folders + QStringList(folder));
    });
    if (!m_index->folders().isEmpty()) menu->addSeparator();
    for (const QString &folder : m_index->folders()) {
        connect(menu->addAction("Remove " + folder), &QAction::triggered, this, [this, change, folder] {
            QStringList folders = m_index->folders();
            folders.removeAll(folder);
            change(folders);
        });
    }
}

void LibraryView::setFolderRoot() {
    QString root = m_index->folders().value(0);
    if (root.isEmpty() || !QDir(root).exists())
        root = QDir::homePath();
    m_folderView->setRootIndex(m_folderModel->setRootPath(root));
}
