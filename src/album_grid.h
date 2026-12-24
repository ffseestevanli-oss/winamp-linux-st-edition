// album_grid.h — the library's group list, which can show albums as covers
#pragma once

#include <QListWidget>
#include "cover_art.h"

class AlbumGrid : public QListWidget {
    Q_OBJECT
public:
    // Lists that show the same albums can share the loader and its memory.
    explicit AlbumGrid(CoverLoader *covers, QWidget *parent = nullptr);

    // Tiles of cover art instead of rows of text, at least two in a row.
    void setCoverMode(bool on);
    bool coverMode() const { return m_coverMode; }
    // Tiles of one size, instead of tiles that share the width.
    void setTileSide(int side);
    int tileSide() const { return m_tileSide; }
    void setColors(const QColor &background, const QColor &text);

    // Names in rows that are easy to tap
    void setRoomyRows(bool on);

    // `key` changes when the album's files do. `files` are searched for a cover.
    static void setAlbum(QListWidgetItem *item, const QString &name, const QString &key,
                         const QStringList &files);

    QSize sizeHint() const override;

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    friend class AlbumTileDelegate;
    friend class NameRowDelegate;
    void updateTiles();

    CoverLoader *m_covers;
    QAbstractItemDelegate *m_rows;
    QAbstractItemDelegate *m_tiles;
    QColor m_background = Qt::black;
    QColor m_text = Qt::green;
    bool m_coverMode = false;
    bool m_roomyRows = false;
    int m_tileSide = 0; // 0 = share the width
};
