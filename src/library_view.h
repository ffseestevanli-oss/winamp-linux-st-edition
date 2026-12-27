// library_view.h — what the media library window shows inside its frame
#pragma once

#include <QAbstractTableModel>
#include <QColor>
#include <QVector>
#include <QWidget>
#include "media_index.h"
#include "skin_button.h"

class AlbumGrid;
class QAbstractItemDelegate;
class QBoxLayout;
class CoverLoader;
class QFileSystemModel;
class QLabel;
class QLineEdit;
class QMenu;
class QListWidget;
class QPushButton;
class QSplitter;
class QStackedWidget;
class QTabBar;
class QThread;
class QTreeView;
class QTreeWidget;
class QTreeWidgetItem;
class RadioView;

class LibraryTrackModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { Title, Artist, Album, Number, Genre, Length, ColumnCount };

    using QAbstractTableModel::QAbstractTableModel;
    void setTracks(const QVector<LibraryTrack> &tracks);
    const QVector<LibraryTrack> &tracks() const { return m_tracks; }

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    void sort(int column, Qt::SortOrder order) override;

private:
    void sortTracks();

    QVector<LibraryTrack> m_tracks;
    int m_sortColumn = -1; // library order
    Qt::SortOrder m_sortOrder = Qt::AscendingOrder;
};

// The skin's colors. Selected text is like other text unless it has its own color.
struct LibraryColors {
    QColor window, windowText;
    QColor list, listText;
    QColor header, headerText;
    QColor selection, selectionText;
    QColor line;
    QVector<QColor> meter; // for a phone's storage bar, from left to right
    SkinButtonLook button; // classic skins draw the buttons themselves
};

class LibraryView : public QWidget {
    Q_OBJECT
    friend class TestLibrary;
public:
    enum Tab { Tracks, Artists, Albums, Genres, Folders, Playlists, Devices, Radio };

    explicit LibraryView(MediaIndex *index, QWidget *parent = nullptr);
    ~LibraryView() override;
    // The pane on the left of the classic library, with everything there is to
    // show. Without it, tabs above the lists do the same.
    void setTree(bool on);
    // Devices: a row for each phone, with a page of its own that brings its own
    // buttons. The view owns the pages. An `id` that is there already gets the
    // new name and page. setDevicesPage() is for the Devices row itself.
    void setDevicesPage(QWidget *page);
    void addDevice(const QString &id, const QString &name, QWidget *page);
    void removeDevice(const QString &id);
    int treeWidth() const;
    void setTreeWidth(int width);
    void setColors(const LibraryColors &colors);
    const LibraryColors &colors() const { return m_colors; }
    // Whether the Albums tab shows covers or names.
    void setAlbumCovers(bool on);
    bool albumCovers() const { return m_albumCovers; }
    // How the chosen station is doing, shown in place of the number of stations
    void setRadioNotice(const QString &text);
    // Cover size in the album pane of the Artists and Genres tabs, in pixels.
    void setPaneCoverSize(int side);
    int paneCoverSize() const;
    // For a phone: big rows, and one list at a time. Choosing an artist opens
    // its songs, with a button to go back.
    void setCompact(bool on);

signals:
    // Replaces the playlist. `start` is the first track to play.
    void playRequested(const QVector<LibraryTrack> &tracks, int start, bool shuffle);
    void enqueueRequested(const QVector<LibraryTrack> &tracks);
    // Internet Radio: one or more stations, with their names as titles
    void stationsRequested(const QVector<LibraryTrack> &stations, bool play);
    // A playlist file, to play in place of the current playlist or to add to it
    void playlistRequested(const QString &file, bool play);
    // The station that is being recorded, to play it if it does not play yet
    void listenRequested(const LibraryTrack &station);
    // Another skin. Device pages get the style sheet by themselves, and need
    // this only for what they paint and for SkinButton::setLook().
    void colorsChanged(const LibraryColors &colors);

protected:
    void showEvent(QShowEvent *event) override;

private:
    enum Action { Play, PlayAll, Shuffle, Enqueue };
    struct Group {
        QString name;
        QVector<int> tracks; // positions in MediaIndex::tracks()
    };

    Tab tab() const;
    void rebuild();        // after the tab, the search or the library changed
    void showSelection();  // tracks of the chosen artists, albums or genres
    void showTracks();     // the same, less the albums not chosen above them
    // Sorts tracks, given by position, into artists, albums or genres.
    QVector<Group> makeGroups(const QVector<int> &tracks, Tab kind) const;
    void fillList(AlbumGrid *list, const QVector<Group> &groups, bool albums) const;
    void updateButtons();
    void updateRipButton();
    void updateStatus();
    void showStatus(const QString &text);
    void updateGroupHeader();
    void updatePanes();
    void openGroup(bool open);
    void showMore();
    static QVector<Group> selectedGroups(const AlbumGrid *list, const QVector<Group> &groups);
    void act(Action action);
    void shuffleAll();
    void showContextMenu(QWidget *view, const QPoint &pos);
    void chooseFolders();
    void showLibraryMenu();
    void addFolderActions(QMenu *menu);
    void updateSearchWidth();
    QTreeWidgetItem *deviceRow(const QString &id) const;
    void updateTabs();
    void showPlaylists(const QStringList &files);
    void findPlaylists();
    bool ownPage() const { return tab() == Playlists || tab() == Devices || tab() == Radio; }
    void setFolderRoot();

    MediaIndex *m_index;
    LibraryColors m_colors;
    QSplitter *m_body;
    QWidget *m_treePane;
    QTreeWidget *m_tree;
    QPushButton *m_libraryButton;
    QListWidget *m_playlistView;
    QThread *m_playlistSearch = nullptr;
    RadioView *m_radio;
    QString m_otherSearch;   // songs and stations keep their own search text
    bool m_searchesRadio = false;
    bool m_showTree = false;
    bool m_ownDevicesPage = false;
    QTabBar *m_tabs;
    QLineEdit *m_search;
    QStackedWidget *m_pages;
    QStackedWidget *m_devices;      // the page of the Devices row, then one for each phone
    QTreeWidgetItem *m_devicesRow;
    QHash<QString, QWidget *> m_devicePages;
    QWidget *m_groupPane;
    QPushButton *m_allGroups;
    QPushButton *m_coverToggle;
    AlbumGrid *m_groupList;
    AlbumGrid *m_albumPane; // above the tracks on the Artists and Genres tabs
    CoverLoader *m_covers;
    QTreeView *m_trackView;
    LibraryTrackModel *m_model;
    QTreeView *m_folderView;
    QFileSystemModel *m_folderModel;
    QPushButton *m_shuffleAll;
    QPushButton *m_shuffle;
    QPushButton *m_play;
    QPushButton *m_playAll;
    QPushButton *m_enqueue;
    QPushButton *m_rip;      // shows and hides the Stream Ripper on the Radio page
    QPushButton *m_rescan;
    QPushButton *m_folders;
    QPushButton *m_more;     // what has no room of its own in the compact view
    QPushButton *m_back;
    QWidget *m_trackPane;
    QBoxLayout *m_top;
    QAbstractItemDelegate *m_twoLines = nullptr;
    bool m_compact = false;
    bool m_opened = false;   // compact: the songs of a group are showing
    QLabel *m_status;
    QVector<Group> m_groups;
    QVector<Group> m_albumGroups; // rows of m_albumPane
    QVector<int> m_matches; // tracks that match the search
    bool m_albumCovers = true;
    bool m_checkedFolders = false;
};
