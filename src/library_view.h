// library_view.h — what the media library window shows inside its frame
#pragma once

#include <QAbstractTableModel>
#include <QColor>
#include <QVector>
#include <QWidget>
#include "media_index.h"

class AlbumGrid;
class QAbstractItemDelegate;
class QBoxLayout;
class CoverLoader;
class QFileSystemModel;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTabBar;
class QTreeView;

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
};

class LibraryView : public QWidget {
    Q_OBJECT
    friend class TestLibrary;
public:
    enum Tab { Tracks, Artists, Albums, Genres, Folders };

    explicit LibraryView(MediaIndex *index, QWidget *parent = nullptr);
    void setColors(const LibraryColors &colors);
    // Whether the Albums tab shows covers or names.
    void setAlbumCovers(bool on);
    bool albumCovers() const { return m_albumCovers; }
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

protected:
    void showEvent(QShowEvent *event) override;

private:
    enum Action { Play, Shuffle, Enqueue };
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
    void setFolderRoot();

    MediaIndex *m_index;
    QTabBar *m_tabs;
    QLineEdit *m_search;
    QStackedWidget *m_pages;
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
    QPushButton *m_enqueue;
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
