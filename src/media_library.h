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
#include "app_theme.h"
#include "constants.h"
#include "compat.h"
#include "translator.h"
#include "winamp_bitmaps.h"
#include "device_page.h"
#include "library_view.h"
#include "panel_dock.h"
#include "skin_cursors.h"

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

// The playlist's frame in pledit.bmp, used for the library of skins without gen.bmp.
// Its title says "Winamp Playlist" or something of the kind and its bottom holds the
// playlist's buttons, so only the pieces around those are taken.
struct PlaylistFrame {
    static constexpr int sideW = 12;
    static QRect titleLeft(bool active) { return QRect(0, active ? 0 : 21, 25, 20); }
    static QRect titleFill(bool active) { return QRect(127, active ? 0 : 21, 25, 20); }
    static QRect titleRight(bool active) { return QRect(153, active ? 0 : 21, 25, 20); }
    static QRect sideLeft() { return QRect(0, 42, sideW, 29); }
    // The right side has the scroll bar between these two.
    static QRect sideRightInner() { return QRect(31, 42, 5, 29); }
    static QRect sideRightOuter() { return QRect(44, 42, 7, 29); }
    static QRect bottomLeft() { return QRect(0, 96, sideW, 14); }
    static QRect bottomFill() { return QRect(179, 24, 25, 14); }
    static QRect bottomRight() { return QRect(256, 96, 20, 14); }
    static QRect closePressed() { return QRect(52, 42, 9, 9); }

    static bool fits(const QSize &sheet) { return sheet.width() >= 276 && sheet.height() >= 110; }

    // The average color of the bar below the list
    static QColor color(const QPixmap &sheet) {
        const QRect area(179, 6, 25, 26);
        const QImage image = sheet.copy(area).toImage();
        qint64 r = 0, g = 0, b = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QRgb pixel = image.pixel(x, y);
                r += qRed(pixel);
                g += qGreen(pixel);
                b += qBlue(pixel);
            }
        }
        const int count = image.width() * image.height();
        return QColor(int(r / count), int(g / count), int(b / count));
    }

    // The background of the skin's small letters, taken from the space
    static QColor plate(const QPixmap &text) {
        const QImage image = text.toImage();
        const QPoint space = getTextCharPos(' ') + QPoint(1, 2);
        return image.rect().contains(space) ? image.pixelColor(space) : QColor(Qt::black);
    }
};

class MediaLibraryWindow : public QWidget {
    Q_OBJECT
    
public:
    MediaLibraryWindow(QWidget *parent = nullptr) : QWidget(parent) {
        setWindowTitle(TR("win.library.title", "Winamp Library"));
        waSetPanelFlags(this);
        setAttribute(Qt::WA_DeleteOnClose, false);  // Don't delete on close, just hide
        resize(740, 400);
        setMinimumSize(560, 232);  // the bottom row needs this width; as tall as the player with its equalizer
        
        index = new MediaIndex(MediaIndex::defaultCacheFile(), this);
        index->load();
        view = new LibraryView(index, this);
        phones = new PhoneWatcher(view, index, QFileInfo(configPath()).path() + "/phones");
        SkinCursors::instance().set(view, "NORMAL");  // do not inherit the frame's resize cursor
        connect(view, &LibraryView::playRequested, this, &MediaLibraryWindow::playRequested);
        connect(view, &LibraryView::enqueueRequested, this, &MediaLibraryWindow::enqueueRequested);
        connect(view, &LibraryView::stationsRequested, this, &MediaLibraryWindow::stationsRequested);
        connect(view, &LibraryView::playlistRequested, this, &MediaLibraryWindow::playlistRequested);
        connect(view, &LibraryView::listenRequested, this, &MediaLibraryWindow::listenRequested);
        
        setMouseTracking(true);  // resize cursors on hover
        refreshSkin();
        updateLayout();
        
        isDragging = false;
        isResizing = false;
        resizeEdge = NoEdge;
    }
    
    ~MediaLibraryWindow() override { delete phones; }  // before the pages that it knows
    
    MediaIndex *mediaIndex() const { return index; }
    LibraryView *libraryView() const { return view; }
    void setDock(PanelDock *panelDock) { dock = panelDock; }
    void saveSettings(QSettings &s) const {
        s.setValue("Library/albumCovers", view->albumCovers());
        s.setValue("Library/paneCoverSize", view->paneCoverSize());
        s.setValue("Library/treeWidth", treeWidth());
        s.setValue("Library/size", embedded ? floatingGeometry.size() : size());
    }
    void loadSettings(QSettings &s) {
        view->setAlbumCovers(s.value("Library/albumCovers", true).toBool());
        view->setPaneCoverSize(s.value("Library/paneCoverSize").toInt());
        if (!embedded) {
            QSize saved = s.value("Library/size", size()).toSize();
            // Saved before the pane on the left was there. Make room for it.
            if (s.contains("Library/size") && !s.contains("Library/treeWidth")) saved.rwidth() += savedTreeWidth;
            resize(saved.expandedTo(minimumSize()));
        }
        savedTreeWidth = qBound(90, s.value("Library/treeWidth", savedTreeWidth).toInt(), 300);
    }
    
    // Pick up gen.bmp / genex.bmp from the skin that is loaded now.
    void refreshSkin() {
        if (embedded) return;
        const WinampBitmaps &skin = WinampBitmaps::instance();
        // Skins older than Winamp 2.9 have no gen.bmp. They get a frame made of
        // their playlist's, not the default skin's.
        fromPlaylist = !skin.ownGen && skin.ownPledit && PlaylistFrame::fits(skin.pledit.size());
        hasFrame = fromPlaylist || (!skin.gen.isNull() && GenBmpLayout::fits(skin.gen.size()));
        letters = hasFrame && !fromPlaylist ? GenBmpLayout::letters(skin.gen.toImage()) : QVector<QPair<int, int>>();
        plate = fromPlaylist ? PlaylistFrame::plate(skin.text) : QColor();
        
        AppTheme theme = AppTheme::fromClassicSkin();
        if (fromPlaylist && !theme.divider.isValid()) {
            // Without a dialog palette, carry the frame on behind the buttons and tabs.
            theme.window = PlaylistFrame::color(skin.pledit);
            theme.text = AppTheme::readable(theme.text, theme.window);
            theme.button = AppTheme::mix(theme.window, theme.text, 0.12);
            theme.buttonText = AppTheme::readable(theme.text, theme.button);
        }
        LibraryColors colors;
        colors.list = theme.base;
        colors.listText = theme.baseText;
        colors.window = bgColor = theme.window;
        colors.windowText = fgColor = theme.text;
        colors.line = theme.line();
        colors.selection = theme.accent;
        colors.selectionText = theme.accentText;
        colors.header = theme.button;
        colors.headerText = theme.buttonText;
        colors.button = SkinButtonLook::fromClassicSkin(theme);
        view->setColors(colors);
        updateLayout();
        update();
    }

    // Show the library inside another window, without its own frame and in that
    // window's colors. A null host makes it a separate, hidden window again.
    void embed(QWidget *host, const LibraryColors &colors = {}, const QString &extraStyle = {}) {
        if (bool(host) == embedded) return;
        embedded = bool(host);
        if (host) {
            floatingGeometry = geometry();
            savedTreeWidth = treeWidth();
            view->setTree(false);
            floatingParent = parentWidget();
            floatingMinimum = minimumSize();
            setMinimumSize(0, 0);
            setParent(host, Qt::Widget);
            unsetCursor();
            restyle(colors, extraStyle);
        } else {
            setParent(floatingParent, Qt::Tool | Qt::FramelessWindowHint);
            setMinimumSize(floatingMinimum);
            setGeometry(floatingGeometry);
            view->setTree(true);
            placeTree = true;
            refreshSkin();
        }
        updateLayout();
    }
    void restyle(const LibraryColors &colors, const QString &extraStyle) {
        view->setColors(colors);
        view->setStyleSheet(view->styleSheet() + extraStyle);
    }
    bool isEmbedded() const { return embedded; }
    void setCompact(bool on) { view->setCompact(on); }
    
signals:
    void playRequested(const QVector<LibraryTrack> &tracks, int start, bool shuffle);
    void enqueueRequested(const QVector<LibraryTrack> &tracks);
    void stationsRequested(const QVector<LibraryTrack> &stations, bool play);
    void playlistRequested(const QString &file, bool play);
    void listenRequested(const LibraryTrack &station);
    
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
        const QPixmap &sheet = fromPlaylist ? WinampBitmaps::instance().pledit : WinampBitmaps::instance().gen;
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
        
        if (fromPlaylist) {
            using F = PlaylistFrame;
            tileX(F::titleFill(active), 25, w - 25, 0);
            p.drawPixmap(QPoint(0, 0), sheet, F::titleLeft(active));
            p.drawPixmap(QPoint(w - 25, 0), sheet, F::titleRight(active));
            if (closeHeld)
                p.drawPixmap(closeRect().topLeft(), sheet, F::closePressed());
            const QString title = windowTitle();
            const int textW = qMin(titleWidth(title), w - 80);
            const QRect area((w - textW) / 2, 6, textW, 8);
            p.fillRect(area.adjusted(-5, -1, 5, 1), plate);
            drawTitle(p, title, area, active);
            
            const int bottomY = h - L::bottomH;
            tileY(F::sideLeft(), 0, L::titleH, bottomY);
            tileY(F::sideRightInner(), w - F::sideW, L::titleH, bottomY);
            tileY(F::sideRightOuter(), w - F::sideRightOuter().width(), L::titleH, bottomY);
            tileX(F::bottomFill(), F::sideW, w - 20, bottomY);
            p.drawPixmap(QPoint(0, bottomY), sheet, F::bottomLeft());
            p.drawPixmap(QPoint(w - 20, bottomY), sheet, F::bottomRight());
            return;
        }
        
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
        if (placeTree && !embedded) {
            placeTree = false;
            view->setTreeWidth(savedTreeWidth);
        }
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
        if (fromPlaylist && bitmapFontCanRender(title)) return int(title.size()) * 5;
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
        if (fromPlaylist && bitmapFontCanRender(title)) {
            // The small letters of the main window's display
            int x = area.x();
            for (const QChar &ch : title) {
                p.drawPixmap(QPoint(x, area.y() + 1), WinampBitmaps::instance().text,
                             QRect(getTextCharPos(ch), QSize(5, 6)));
                x += 5;
            }
        } else if (canUseGlyphs(title)) {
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
            const QColor pen = fromPlaylist ? AppTheme::readable(fgColor, plate) : fgColor;
            p.setPen(active ? pen : pen.darker(160));
            p.drawText(area.adjusted(0, 0, 0, fromPlaylist ? 0 : -4), Qt::AlignCenter | Qt::TextDontClip, title);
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
        SkinCursors &cursors = SkinCursors::instance();
        if (edge == NoEdge) {
            cursors.set(this, "NORMAL");
        } else if (edge == (LeftEdge | TopEdge) || edge == (RightEdge | BottomEdge)) {
            cursors.set(this, "", Qt::SizeFDiagCursor);
        } else if (edge == (RightEdge | TopEdge) || edge == (LeftEdge | BottomEdge)) {
            cursors.set(this, "", Qt::SizeBDiagCursor);
        } else if (edge & (LeftEdge | RightEdge)) {
            cursors.set(this, "", Qt::SizeHorCursor);
        } else if (edge & (TopEdge | BottomEdge)) {
            cursors.set(this, "", Qt::SizeVerCursor);
        }
    }
    
    void updateLayout() {
        if (embedded) {
            view->setGeometry(rect());
            return;
        }
        using L = GenBmpLayout;
        if (view) {
            const int left = fromPlaylist ? PlaylistFrame::sideW : L::leftW;
            const int right = fromPlaylist ? PlaylistFrame::sideW : L::rightW;
            view->setGeometry(left, L::titleH, width() - left - right,
                                  height() - L::titleH - L::bottomH);
        }
    }
    
    // The pane has its real width only after the window was shown.
    int treeWidth() const { return embedded || placeTree ? savedTreeWidth : view->treeWidth(); }

    LibraryView *view = nullptr;
    int savedTreeWidth = 120;
    bool placeTree = true;
    MediaIndex *index = nullptr;
    PhoneWatcher *phones = nullptr;
    bool hasFrame = false;
    bool fromPlaylist = false;  // the frame is made of the playlist's
    QColor plate;               // behind the title in that case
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

