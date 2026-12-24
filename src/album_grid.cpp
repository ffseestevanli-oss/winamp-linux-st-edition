// album_grid.cpp — the library's group list, which can show albums as covers
#include "album_grid.h"

#include <QPainter>
#include <QScrollBar>
#include <QStyledItemDelegate>

namespace {

enum Role { NameRole = Qt::UserRole, KeyRole, FilesRole };
constexpr int MinimumColumns = 2;
constexpr int TileWidth = 110; // more columns once each can be this wide

QColor mix(const QColor &a, const QColor &b, qreal amount) {
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * amount,
                            a.greenF() + (b.greenF() - a.greenF()) * amount,
                            a.blueF() + (b.blueF() - a.blueF()) * amount);
}

} // namespace

class AlbumTileDelegate : public QStyledItemDelegate {
public:
    explicit AlbumTileDelegate(AlbumGrid *grid) : QStyledItemDelegate(grid), m_grid(grid) {}

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
        return m_grid->gridSize();
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        const QColor background = m_grid->m_background;
        const QColor text = m_grid->m_text;
        const QRect tile = option.rect.adjusted(2, 2, -2, -2);
        const QPixmap cover = m_grid->m_covers->cover(index.data(KeyRole).toString(),
                                                      index.data(FilesRole).toStringList());
        painter->save();
        if (cover.isNull()) {
            painter->fillRect(tile, mix(background, text, 0.12));
            painter->setPen(text);
            painter->setClipRect(tile);
            painter->drawText(tile.adjusted(4, 4, -4, -4),
                              Qt::AlignCenter | Qt::TextWordWrap,
                              index.data(NameRole).toString());
            painter->setClipping(false);
        } else {
            // Scaling by the painter looks jagged below half size.
            const qreal ratio = painter->device()->devicePixelRatioF();
            painter->drawPixmap(tile, cover.scaled(tile.size() * ratio, Qt::IgnoreAspectRatio,
                                                   Qt::SmoothTransformation));
        }
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;
        if (selected || hovered) {
            QPen pen(selected ? text : mix(background, text, 0.6), selected ? 2 : 1);
            pen.setJoinStyle(Qt::MiterJoin);
            painter->setPen(pen);
            painter->setBrush(Qt::NoBrush);
            painter->drawRect(selected ? tile : tile.adjusted(0, 0, -1, -1));
        }
        painter->restore();
    }

private:
    AlbumGrid *m_grid;
};

class NameRowDelegate : public QStyledItemDelegate {
public:
    explicit NameRowDelegate(AlbumGrid *grid) : QStyledItemDelegate(grid), m_grid(grid) {}
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        const QSize size = QStyledItemDelegate::sizeHint(option, index);
        return m_grid->m_roomyRows ? size.expandedTo(QSize(0, 44)) : size;
    }

private:
    AlbumGrid *m_grid;
};

AlbumGrid::AlbumGrid(CoverLoader *covers, QWidget *parent)
    : QListWidget(parent), m_covers(covers), m_rows(new NameRowDelegate(this)),
      m_tiles(new AlbumTileDelegate(this)) {
    setUniformItemSizes(true);
    setItemDelegate(m_rows);
    setMouseTracking(true);
    connect(m_covers, &CoverLoader::coverReady, viewport(), qOverload<>(&QWidget::update));
    connect(m_covers, &CoverLoader::cleared, viewport(), qOverload<>(&QWidget::update));
}

void AlbumGrid::setCoverMode(bool on) {
    if (on == m_coverMode)
        return;
    m_coverMode = on;
    setItemDelegate(on ? m_tiles : m_rows);
    setFlow(on ? QListView::LeftToRight : QListView::TopToBottom);
    setWrapping(on);
    setResizeMode(on ? QListView::Adjust : QListView::Fixed);
    setVerticalScrollMode(on || m_roomyRows ? QAbstractItemView::ScrollPerPixel
                             : QAbstractItemView::ScrollPerItem);
    // The tiles fill the width, so a scroll bar that comes and goes would
    // resize them each time.
    setVerticalScrollBarPolicy(on ? Qt::ScrollBarAlwaysOn : Qt::ScrollBarAsNeeded);
    setHorizontalScrollBarPolicy(on ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    if (on)
        updateTiles();
    else
        setGridSize(QSize());
}

void AlbumGrid::setRoomyRows(bool on) {
    m_roomyRows = on;
    setVerticalScrollMode(on || m_coverMode ? ScrollPerPixel : ScrollPerItem);
    scheduleDelayedItemsLayout();
}

void AlbumGrid::setTileSide(int side) {
    // Keep the album in the top corner there, or the list jumps to others.
    const QModelIndex corner = m_coverMode && verticalScrollBar()->value() > 0
        ? indexAt(QPoint(gridSize().width() / 2, gridSize().height() / 2)) : QModelIndex();
    m_tileSide = side;
    if (m_coverMode)
        updateTiles();
    updateGeometry();
    if (corner.isValid()) {
        doItemsLayout();
        scrollTo(corner, QAbstractItemView::PositionAtTop);
    }
}

QSize AlbumGrid::sizeHint() const {
    const QSize size = QListWidget::sizeHint();
    return m_tileSide > 0 ? QSize(size.width(), m_tileSide + 2 * frameWidth()) : size;
}

void AlbumGrid::setColors(const QColor &background, const QColor &text) {
    m_background = background;
    m_text = text;
    viewport()->update();
}

void AlbumGrid::setAlbum(QListWidgetItem *item, const QString &name, const QString &key,
                         const QStringList &files) {
    item->setData(NameRole, name);
    item->setData(KeyRole, key);
    item->setData(FilesRole, files);
    item->setToolTip(item->text());
}

void AlbumGrid::resizeEvent(QResizeEvent *event) {
    if (m_coverMode)
        updateTiles();
    QListWidget::resizeEvent(event);
}

void AlbumGrid::updateTiles() {
    int side = m_tileSide;
    if (side > 0) {
        setMinimumHeight(side + 2 * frameWidth());
        // A wheel click is three steps. Move one row, or a low list skips some.
        verticalScrollBar()->setSingleStep(qMax(1, side / 3));
    } else {
        const int width = viewport()->width() - 1;
        const int columns = qMax(MinimumColumns, width / TileWidth);
        side = qMax(24, width / columns);
    }
    if (gridSize() != QSize(side, side))
        setGridSize(QSize(side, side));
}
