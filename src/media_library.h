// media_library.h — Winamp Media Library
#pragma once

#include <QWidget>
#include <QPainter>
#include <QMouseEvent>
#include <QMenu>
#include <QCoreApplication>
#include <QImage>
#include <QSettings>
#include <QVector>
#include "constants.h"
#include "compat.h"
#include "translator.h"
#include "winamp_bitmaps.h"
#include "library_view.h"
#include "panel_dock.h"

// gen.bmp regions. The sheet is a set of separate pieces with a delimiter colour
// between them, not a ready-made frame, so nothing may be sampled across pieces.
struct GenBmpLayout {
    static constexpr int titleH = 20;
    static constexpr int leftW = 11;
    static constexpr int rightW = 8;
    static constexpr int bottomH = 14;
    static constexpr int cornerW = 125;
    static constexpr int glyphH = 7;
    static int titleRow(bool active) { return active ? 0 : 21; }
    static int glyphRow(bool active) { return active ? 88 : 96; }
    static QRect titleLeft(bool active) { return QRect(0, titleRow(active), 25, titleH); }
    static QRect textLeftEnd(bool active) { return QRect(26, titleRow(active), 25, titleH); }
    static QRect textFill(bool active) { return QRect(52, titleRow(active), 25, titleH); }
    static QRect textRightEnd(bool active) { return QRect(78, titleRow(active), 25, titleH); }
    static QRect titleFill(bool active) { return QRect(104, titleRow(active), 25, titleH); }
    static QRect titleRight(bool active) { return QRect(130, titleRow(active), 25, titleH); }
    static QRect bottomLeft() { return QRect(0, 42, cornerW, bottomH); }
    static QRect bottomRight() { return QRect(0, 57, cornerW, bottomH); }
    static QRect bottomFill() { return QRect(127, 72, 25, bottomH); }
    static QRect sideLeft() { return QRect(127, 42, leftW, 29); }
    static QRect sideRight() { return QRect(139, 42, rightW, 29); }
    static QRect sideLeftEnd() { return QRect(158, 42, leftW, 24); }
    static QRect sideRightEnd() { return QRect(170, 42, rightW, 24); }
    static QRect closePressed() { return QRect(148, 42, 9, 9); }

    static bool fits(const QSize &sheet) {
        return QRect(QPoint(0, 0), sheet).contains(QRect(0, 0, 178, glyphRow(false) + glyphH));
    }

    // The A-Z glyphs vary in width. The pixel left of 'A' holds the delimiter
    // colour, and every glyph runs up to the next column of that colour.
    // Returns (x, width) for each letter, or an empty list for a malformed sheet.
    static QVector<QPair<int, int>> letters(const QImage &sheet) {
        QVector<QPair<int, int>> out;
        if (!fits(sheet.size()))
            return out;
        const int row = glyphRow(true);
        const QRgb delimiter = sheet.pixel(0, row);
        int x = 1;
        while (out.size() < 26 && x < sheet.width()) {
            const int start = x;
            while (x < sheet.width() && sheet.pixel(x, row) != delimiter)
                ++x;
            if (x == start)
                return {};
            out.append(qMakePair(start, x - start));
            ++x;
        }
        return out.size() == 26 ? out : QVector<QPair<int, int>>();
    }
};

class MediaLibraryWindow : public QWidget {
    Q_OBJECT
    
public:
    MediaLibraryWindow(QWidget *parent = nullptr) : QWidget(parent) {
        setWindowTitle(TR("win.library.title", "Winamp Library"));
        waSetPanelFlags(this);
        setAttribute(Qt::WA_DeleteOnClose, false);  // Don't delete on close, just hide
        resize(620, 400);
        setMinimumSize(560, 232);  // the bottom row needs this width; as tall as the player with its equalizer
        
        index = new MediaIndex(MediaIndex::defaultCacheFile(), this);
        index->load();
        view = new LibraryView(index, this);
        view->setCursor(Qt::ArrowCursor);  // do not inherit the frame's resize cursor
        connect(view, &LibraryView::playRequested, this, &MediaLibraryWindow::playRequested);
        connect(view, &LibraryView::enqueueRequested, this, &MediaLibraryWindow::enqueueRequested);
        
        setMouseTracking(true);  // resize cursors on hover
        refreshSkin();
        updateLayout();
        
        isDragging = false;
        isResizing = false;
        resizeEdge = NoEdge;
    }
    
    MediaIndex *mediaIndex() const { return index; }
    void setDock(PanelDock *panelDock) { dock = panelDock; }
    void saveSettings(QSettings &s) const {
        s.setValue("Library/albumCovers", view->albumCovers());
        s.setValue("Library/paneCoverSize", view->paneCoverSize());
        s.setValue("Library/size", embedded ? floatingGeometry.size() : size());
    }
    void loadSettings(QSettings &s) {
        view->setAlbumCovers(s.value("Library/albumCovers", true).toBool());
        view->setPaneCoverSize(s.value("Library/paneCoverSize").toInt());
        if (!embedded)
            resize(s.value("Library/size", size()).toSize().expandedTo(minimumSize()));
    }
    
    // Pick up gen.bmp / genex.bmp from the skin that is loaded now.
    void refreshSkin() {
        if (embedded) return;
        const QPixmap &gen = WinampBitmaps::instance().gen;
        hasFrame = !gen.isNull() && GenBmpLayout::fits(gen.size());
        letters = hasFrame ? GenBmpLayout::letters(gen.toImage()) : QVector<QPair<int, int>>();
        
        // genex.bmp row 0 holds the dialog palette in every other pixel from x=48.
        const QImage genex = WinampBitmaps::instance().genex.toImage();
        const auto color = [&genex](int x, const QColor &fallback) {
            return x < genex.width() ? genex.pixelColor(x, 0) : fallback;
        };
        LibraryColors colors;
        colors.list = color(48, QColor(0, 0, 0));
        colors.listText = color(50, QColor(0, 255, 0));
        colors.window = bgColor = color(52, QColor(56, 55, 87));
        colors.windowText = fgColor = color(56, QColor(255, 255, 255));
        colors.line = color(58, QColor(117, 116, 139));
        colors.selection = color(60, QColor(0, 0, 198));
        colors.header = color(62, QColor(72, 72, 120));
        colors.headerText = color(64, QColor(255, 255, 255));
        view->setColors(colors);
        update();
    }

    // Show the library inside another window, without its own frame and in that
    // window's colors. A null host makes it a separate, hidden window again.
    void embed(QWidget *host, const LibraryColors &colors = {}, const QString &extraStyle = {}) {
        if (bool(host) == embedded) return;
        embedded = bool(host);
        if (host) {
            floatingGeometry = geometry();
            floatingParent = parentWidget();
            floatingMinimum = minimumSize();
            setMinimumSize(0, 0);
            setParent(host, Qt::Widget);
            unsetCursor();
            view->setColors(colors);
            view->setStyleSheet(view->styleSheet() + extraStyle);
        } else {
            setParent(floatingParent, Qt::Tool | Qt::FramelessWindowHint);
            setMinimumSize(floatingMinimum);
            setGeometry(floatingGeometry);
            refreshSkin();
        }
        updateLayout();
    }
    bool isEmbedded() const { return embedded; }
    
signals:
    void playRequested(const QVector<LibraryTrack> &tracks, int start, bool shuffle);
    void enqueueRequested(const QVector<LibraryTrack> &tracks);
    
protected:
    void paintEvent(QPaintEvent*) override {
        if (embedded) return;
        QPainter p(this);
        p.fillRect(rect(), bgColor);
        if (!hasFrame) {
            p.setPen(fgColor);
            p.drawText(QRect(0, 0, width(), GenBmpLayout::titleH), Qt::AlignCenter, windowTitle());
            return;
        }
        
        using L = GenBmpLayout;
        const QPixmap &sheet = WinampBitmaps::instance().gen;
        const bool active = isActiveWindow();
        const int w = width();
        const int h = height();
        
        // Repeat one piece over a span, cutting the last copy to fit.
        const auto tileX = [&](const QRect &src, int from, int to, int y) {
            for (int x = from; x < to; x += src.width())
                p.drawPixmap(x, y, sheet, src.x(), src.y(), qMin(src.width(), to - x), src.height());
        };
        const auto tileY = [&](const QRect &src, int x, int from, int to) {
            for (int y = from; y < to; y += src.height())
                p.drawPixmap(x, y, sheet, src.x(), src.y(), src.width(), qMin(src.height(), to - y));
        };
        
        // Titlebar: corner, bar, end cap, text, end cap, bar, corner.
        const QString title = windowTitle().toUpper();
        const int textW = qMin(titleWidth(title), w - 108);
        const int textX = (w - textW) / 2;
        const int capL = textX - 4 - 25;
        const int capR = textX + textW + 4;
        p.drawPixmap(QPoint(0, 0), sheet, L::titleLeft(active));
        tileX(L::titleFill(active), 25, capL, 0);
        p.drawPixmap(QPoint(capL, 0), sheet, L::textLeftEnd(active));
        tileX(L::textFill(active), capL + 25, capR, 0);
        p.drawPixmap(QPoint(capR, 0), sheet, L::textRightEnd(active));
        tileX(L::titleFill(active), capR + 25, w - 25, 0);
        p.drawPixmap(QPoint(w - 25, 0), sheet, L::titleRight(active));
        drawTitle(p, title, QRect(textX, 0, textW, L::titleH), active);
        if (closeHeld)
            p.drawPixmap(closeRect().topLeft(), sheet, L::closePressed());
        
        // Sides, with their own pieces just above the bottom corners.
        const int bottomY = h - L::bottomH;
        const int endY = bottomY - L::sideLeftEnd().height();
        tileY(L::sideLeft(), 0, L::titleH, endY);
        tileY(L::sideRight(), w - L::rightW, L::titleH, endY);
        p.drawPixmap(QPoint(0, endY), sheet, L::sideLeftEnd());
        p.drawPixmap(QPoint(w - L::rightW, endY), sheet, L::sideRightEnd());
        
        p.drawPixmap(QPoint(0, bottomY), sheet, L::bottomLeft());
        tileX(L::bottomFill(), L::cornerW, w - L::cornerW, bottomY);
        p.drawPixmap(QPoint(w - L::cornerW, bottomY), sheet, L::bottomRight());
    }
    
    void showEvent(QShowEvent *event) override {
        refreshSkin();
        QWidget::showEvent(event);
    }
    
    void changeEvent(QEvent *event) override {
        if (event->type() == QEvent::ActivationChange)
            update();  // the titlebar has separate active and inactive rows
        QWidget::changeEvent(event);
    }
    
    void resizeEvent(QResizeEvent*) override {
        updateLayout();
    }
    
    void mousePressEvent(QMouseEvent *event) override {
        if (embedded) return;
        if (event->button() == Qt::LeftButton) {
            if (closeRect().contains(event->pos())) {
                closeHeld = true;
                update();
                return;
            }
            
            // Check for resize edges first
            ResizeEdge edge = hitTestResize(event->pos());
            if (edge != NoEdge) {
                isResizing = true;
                resizeEdge = edge;
                resizeStartPos = waMouseGlobalPos(event);
                resizeStartGeometry = geometry();
                return;
            }
            
            // Check if clicking in titlebar area (draggable)
            if (event->pos().y() < GenBmpLayout::titleH) {
                isDragging = dock && dock->beginDrag(this, waMouseGlobalPos(event));
            }
        }
    }
    
    void mouseMoveEvent(QMouseEvent *event) override {
        if (embedded) return;
        if (isResizing) {
            QPoint delta = waMouseGlobalPos(event) - resizeStartPos;
            QRect newGeom = resizeStartGeometry;
            
            if (resizeEdge & LeftEdge) {
                int newX = resizeStartGeometry.x() + delta.x();
                int newWidth = resizeStartGeometry.width() - delta.x();
                if (newWidth >= minimumWidth()) {
                    newGeom.setX(newX);
                    newGeom.setWidth(newWidth);
                }
            }
            if (resizeEdge & RightEdge) {
                newGeom.setWidth(qMax(minimumWidth(), resizeStartGeometry.width() + delta.x()));
            }
            if (resizeEdge & TopEdge) {
                int newY = resizeStartGeometry.y() + delta.y();
                int newHeight = resizeStartGeometry.height() - delta.y();
                if (newHeight >= minimumHeight()) {
                    newGeom.setY(newY);
                    newGeom.setHeight(newHeight);
                }
            }
            if (resizeEdge & BottomEdge) {
                newGeom.setHeight(qMax(minimumHeight(), resizeStartGeometry.height() + delta.y()));
            }
            
            // Line up with the other panels
            Qt::Edges edges;
            edges.setFlag(Qt::LeftEdge, resizeEdge & LeftEdge);
            edges.setFlag(Qt::RightEdge, resizeEdge & RightEdge);
            edges.setFlag(Qt::TopEdge, resizeEdge & TopEdge);
            edges.setFlag(Qt::BottomEdge, resizeEdge & BottomEdge);
            setGeometry(dock ? dock->snapResize(this, newGeom, edges) : newGeom);
            return;
        }
        
        if (isDragging) {
            dock->dragTo(waMouseGlobalPos(event));
            return;
        }
        
        // Update cursor for resize edges
        ResizeEdge edge = hitTestResize(event->pos());
        updateCursorForEdge(edge);
    }
    
    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            if (closeHeld) {
                closeHeld = false;
                update();
                if (closeRect().contains(event->pos()))
                    hide();
            }
            if (isDragging)
                dock->endDrag();
            isDragging = false;
            isResizing = false;
            resizeEdge = NoEdge;
        }
    }
    
    void mouseDoubleClickEvent(QMouseEvent *event) override {
        // Double-click titlebar to close
        if (!embedded && event->pos().y() < GenBmpLayout::titleH) {
            hide();
        }
    }
    
    void keyPressEvent(QKeyEvent *event) override {
        if (!embedded && event->key() == Qt::Key_Escape) {
            hide();
        } else {
            QWidget::keyPressEvent(event);
        }
    }
    
private:
    enum ResizeEdge {
        NoEdge = 0,
        LeftEdge = 1,
        RightEdge = 2,
        TopEdge = 4,
        BottomEdge = 8
    };
    
    QRect closeRect() const { return QRect(width() - 11, 3, 9, 9); }
    
    // True when the skin's A-Z glyphs can spell the title.
    bool canUseGlyphs(const QString &title) const {
        if (letters.isEmpty())
            return false;
        for (const QChar &ch : title) {
            if (ch != QLatin1Char(' ') && (ch < QLatin1Char('A') || ch > QLatin1Char('Z')))
                return false;
        }
        return true;
    }
    
    int titleWidth(const QString &title) const {
        if (!canUseGlyphs(title))
            return QFontMetrics(titleFont()).boundingRect(title).width() + 2;
        int total = 0;
        for (const QChar &ch : title)
            total += ch == QLatin1Char(' ') ? 5 : letters[ch.unicode() - 'A'].second;
        return total;
    }
    
    QFont titleFont() const {
        QFont f = font();
        f.setPixelSize(10);
        f.setBold(true);
        return f;
    }
    
    void drawTitle(QPainter &p, const QString &title, const QRect &area, bool active) {
        p.save();
        p.setClipRect(area);
        if (canUseGlyphs(title)) {
            int x = area.x();
            for (const QChar &ch : title) {
                if (ch == QLatin1Char(' ')) {
                    x += 5;
                    continue;
                }
                const QPair<int, int> glyph = letters[ch.unicode() - 'A'];
                p.drawPixmap(x, 4, WinampBitmaps::instance().gen, glyph.first,
                             GenBmpLayout::glyphRow(active), glyph.second, GenBmpLayout::glyphH);
                x += glyph.second;
            }
        } else {
            // Translated titles can need letters the sheet does not have.
            p.setFont(titleFont());
            p.setPen(active ? fgColor : fgColor.darker(160));
            p.drawText(area.adjusted(0, 0, 0, -4), Qt::AlignCenter, title);
        }
        p.restore();
    }
    
    ResizeEdge hitTestResize(QPoint pos) {
        const int edgeSize = 8;
        int w = width();
        int h = height();
        ResizeEdge edge = NoEdge;
        
        // The grip drawn in the bottom-right corner is larger than the edge.
        if (pos.x() >= w - 20 && pos.y() >= h - GenBmpLayout::bottomH)
            return (ResizeEdge)(RightEdge | BottomEdge);
        if (closeRect().contains(pos))
            return NoEdge;
        
        if (pos.x() < edgeSize) edge = (ResizeEdge)(edge | LeftEdge);
        else if (pos.x() > w - edgeSize) edge = (ResizeEdge)(edge | RightEdge);
        
        if (pos.y() < edgeSize) edge = (ResizeEdge)(edge | TopEdge);
        else if (pos.y() > h - edgeSize) edge = (ResizeEdge)(edge | BottomEdge);
        
        return edge;
    }
    
    void updateCursorForEdge(ResizeEdge edge) {
        if (edge == NoEdge) {
            setCursor(Qt::ArrowCursor);
        } else if (edge == (LeftEdge | TopEdge) || edge == (RightEdge | BottomEdge)) {
            setCursor(Qt::SizeFDiagCursor);
        } else if (edge == (RightEdge | TopEdge) || edge == (LeftEdge | BottomEdge)) {
            setCursor(Qt::SizeBDiagCursor);
        } else if (edge & (LeftEdge | RightEdge)) {
            setCursor(Qt::SizeHorCursor);
        } else if (edge & (TopEdge | BottomEdge)) {
            setCursor(Qt::SizeVerCursor);
        }
    }
    
    void updateLayout() {
        if (embedded) {
            view->setGeometry(rect());
            return;
        }
        using L = GenBmpLayout;
        if (view) {
            view->setGeometry(L::leftW, L::titleH, width() - L::leftW - L::rightW,
                                  height() - L::titleH - L::bottomH);
        }
    }
    
    LibraryView *view = nullptr;
    MediaIndex *index = nullptr;
    bool hasFrame = false;
    bool closeHeld = false;
    QVector<QPair<int, int>> letters;
    QColor bgColor;
    QColor fgColor;
    
    bool embedded = false;
    QRect floatingGeometry;
    QSize floatingMinimum;
    QWidget *floatingParent = nullptr;

    bool isDragging;
    bool isResizing;
    ResizeEdge resizeEdge;
    PanelDock *dock = nullptr;
    QPoint resizeStartPos;
    QRect resizeStartGeometry;
};

