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
    // Tiles as tall as a low list, up to `side`, instead of filling the width.
    void setLargestTile(int side);
    void setColors(const QColor &background, const QColor &text);

    // `key` changes when the album's files do. `files` are searched for a cover.
    static void setAlbum(QListWidgetItem *item, const QString &name, const QString &key,
                         const QStringList &files);

    QSize sizeHint() const override;

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    friend class AlbumTileDelegate;
    void updateTiles();

    CoverLoader *m_covers;
    QAbstractItemDelegate *m_rows;
    QAbstractItemDelegate *m_tiles;
    QColor m_background = Qt::black;
    QColor m_text = Qt::green;
    bool m_coverMode = false;
    int m_largestTile = 0; // 0 = share the width
};
