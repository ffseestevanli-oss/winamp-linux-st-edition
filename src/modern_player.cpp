#include "winamp_window.h"
#include "cover_art.h"
#include "welcome.h"
#include "app_theme.h"
#include <QActionGroup>
#include <QBitmap>

namespace {
QColor skinColor(const QString &rgb) {
    const auto parts = rgb.split(',');
    if (parts.size() != 3) return Qt::white;
    return QColor(parts[0].toInt(), parts[1].toInt(), parts[2].toInt());
}

constexpr int rowHeight = 14;
}

bool WinampWindow::modernVisible(const SkinControl &c) const {
    const auto &layout = modernSkin.layout;
    if (!layout.pageShown(c.tab) || (!c.offTab.isEmpty() && layout.pageShown(c.offTab))) return false;
    if (c.drawer.isEmpty()) {
        if (c.action == "PLAYLIST" && !layout.rightOpen && layout.playlistTab.isEmpty()) return false;
        if ((c.action == "EQ_BAND" || c.action == "EQ_PREAMP") && !layout.leftOpen) return false;
    }
    if (c.drawer == "leftdrawer" && !layout.leftOpen) return false;
    if (c.drawer == "rightdrawer" && !layout.rightOpen) return false;
    // Some scripts swap two buttons that occupy the same space.
    if (c.action == "PLAY" || c.action == "PAUSE") {
        const bool playing = player->playbackState() == QMediaPlayer::PlayingState;
        if ((c.action == "PLAY") == playing) {
            for (const auto &other : layout.controls)
                if (other.action == (playing ? "PAUSE" : "PLAY") &&
                    other.rect.topLeft() == c.rect.topLeft()) return false;
        }
    }
    if (c.id() == "mono") return mediaChannels == 1;
    if (c.id() == "stereo") return mediaChannels > 1;
    return true;
}

// eqBtnOn and plBtnOn retain the user's standalone window preferences even
// while a skin supplies its own controls.
void WinampWindow::syncStandalonePanels() {
    eqWindow->setVisible(isVisible() && eqBtnOn && !modernSkin.layout.hasEq);
    playlistWindow->setVisible(isVisible() && plBtnOn && !modernSkin.layout.hasPlaylist);
}

void WinampWindow::togglePanel(bool eq) {
    auto &layout = modernSkin.layout;
    if (eq && layout.hasEq && !layout.eqTab.isEmpty()) {
        QString other = layout.eqTab.startsWith("side:") ? "side:info" : "";
        for (const auto &c : layout.controls)
            if (other.isEmpty() && c.action == "TAB" && c.get("param").toLower() != layout.eqTab)
                other = c.get("param").toLower();
        showModernTab(eqPanelOpen() ? other : layout.eqTab);
        return;
    }
    if (!eq && !layout.playlistTab.isEmpty()) {
        showModernTab(playlistOpen() ? layout.tabs.value(0) : layout.playlistTab);
        return;
    }
    if (eq ? layout.hasEq : layout.hasPlaylist) {
        bool &open = eq ? layout.leftOpen : layout.rightOpen;
        const QString target = eq ? (open ? layout.eqClosedLayout : layout.eqOpenLayout) : QString();
        if (!target.isEmpty()) {
            if (!modernSkin.selectLayout(target)) return;
        } else {
            open = !open;
        }
        refreshModernLayout();
        return;
    }
    bool &visible = eq ? eqBtnOn : plBtnOn;
    visible = !visible;
    syncStandalonePanels();
    if (visible && eq && !eqWindow->isSnapped()) eqWindow->dockBelowMain();
    if (visible && !eq && !playlistWindow->isSnapped()) playlistWindow->dockRightOfMain();
    update();
}

bool WinampWindow::eqPanelOpen() const {
    const auto &layout = modernSkin.layout;
    return layout.leftOpen && layout.pageShown(layout.eqTab);
}

bool WinampWindow::playlistOpen() const {
    const auto &layout = modernSkin.layout;
    if (!layout.hasPlaylist) return plBtnOn;
    return layout.playlistTab.isEmpty() ? layout.rightOpen : layout.pageShown(layout.playlistTab);
}

bool WinampWindow::libraryOpen() const {
    const auto &layout = modernSkin.layout;
    if (layout.hasLibrary) return layout.pageShown(layout.libraryTab);
    return mediaLibraryWindow && mediaLibraryWindow->isVisible();
}

void WinampWindow::toggleLibrary() {
    if (modernSkin.layout.hasLibrary) {
        if (!modernSkin.layout.libraryTab.isEmpty()) showModernTab(modernSkin.layout.libraryTab);
        return;
    }
    const bool open = !mediaLibraryWindow->isVisible();
    if (open && !dock->hasPlace(mediaLibraryWindow))
        dock->placeByStack(mediaLibraryWindow);
    mediaLibraryWindow->setVisible(open);
}

void WinampWindow::showModernTab(const QString &tab) {
    if (tab.startsWith("side:")) {
        modernSkin.layout.activeSide = tab;
        if (isModernSkin) arrangeModern();
        return;
    }
    // Before the window has its size, the saved page can be one of the narrow layout.
    if (!modernSkin.layout.hasTab(tab)) return;
    modernSkin.layout.activeTab = savedTab = tab;
    if (isModernSkin) arrangeModern();
}

// Colors and style sheet for the library and the AVS buttons inside a skin.
QString WinampWindow::panelStyle(LibraryColors &look) const {
    const auto &layout = modernSkin.layout;
    const auto &colors = layout.listColors;
    const auto part = [&](const char *id, QColor fallback) {
        return colors.value(QStringLiteral("wasabi.list.") + id, fallback);
    };
    look.window = look.list = part("background", Qt::black);
    look.windowText = look.listText = part("text", Qt::lightGray);
    look.header = part("column.background", Qt::black);
    look.headerText = look.windowText;
    look.selection = look.line = part("text.selected.background", Qt::darkGray);
    for (int i = 1; layout.colors.contains(QStringLiteral("library.meter.%1").arg(i)); ++i)
        look.meter << modernSkin.color(QStringLiteral("library.meter.%1").arg(i), look.selection);
    QString style = QString(
        "* {font-size:12px;} QPushButton, QLineEdit, QTabBar::tab {border-radius:3px;}"
        "QListView, QTreeView {border:none; outline:0;}"
        "QHeaderView::section {border-color:%1;}"
        "QListView::item:selected, QTreeView::item:selected, QTabBar::tab:selected,"
        "QPushButton:hover, QMenu::item:selected {background:%2; color:%3;}"
        "QTabBar::tab, QTabBar QToolButton {background:%4; border:1px solid %2;}"
        "QScrollBar:vertical {width:10px;} QScrollBar:horizontal {height:10px;}"
        "QScrollBar::handle {background:%2; border-radius:4px; margin:1px;}")
        .arg(look.window.name(), look.selection.name(),
             part("text.selected", Qt::white).name(), look.header.name());
    const auto button = [&](const char *id) {
        return modernSkin.color(QStringLiteral("library.button.") + id, QColor()).name();
    };
    if (layout.colors.contains("library.button.top"))
        style += QString(
            "QPushButton, QTabBar::tab, QTabBar QToolButton {border:1px solid %5;"
            "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 %1,stop:0.49 %2,stop:0.5 %3,stop:1 %4);}"
            "QPushButton:hover, QTabBar::tab:selected, #allGroups:checked {color:%6;"
            "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 %1,stop:0.49 %7,stop:0.5 %4,stop:1 %7);}")
            .arg(button("top"), button("middle"), button("bottom"), button("glow"), button("edge"),
                 part("text.selected", Qt::white).name(),
                 button(layout.colors.contains("library.button.lit") ? "lit" : "edge"));
    else if (layout.colors.contains("library.button.flat"))
        style += QString(
            "QPushButton, QTabBar::tab, QTabBar QToolButton {border:none; padding:4px 6px; background:%1;}"
            "QPushButton:hover, QTabBar::tab:hover {background:%2;}"
            "QTabBar::tab:selected, #allGroups:checked, QPushButton:pressed {background:%3; color:%4;}"
            "QPushButton:disabled {background:%5;}")
            .arg(button("flat"), button("hover"), button("active"), part("text.selected", Qt::white).name(),
                 button("disabled"));
    if (layout.isNarrow()) // big enough for a finger
        style += "* {font-size:14px;} QHeaderView::section {padding:6px 4px;}"
                 "QPushButton {min-height:32px; padding:4px 10px;} QLineEdit {min-height:32px; padding:0 6px;}"
                 "QTabBar::tab {min-height:28px; padding:4px 3px;}"
                 "#folders::item {min-height:36px;} #allGroups, #back {text-align:left;}"
                 "QScrollBar:vertical {width:14px;}";
    return style;
}

// The accent of skins that have one: see SkinAccent::fromId for the ids.
void WinampWindow::setSkinColor(const QString &id) {
    const SkinAccent accent = SkinAccent::fromId(id);
    skinColorId = accent.isValid() ? id : QString();
    if (!isModernSkin || modernSkin.layout.defaultAccent().isEmpty()) return;
    modernSkin.applyAccent(accent);
    restylePanels();
    update();
}

// Give the widgets inside the skin its colors, and sizes that suit its layout.
void WinampWindow::restylePanels() {
    const bool narrow = g_roomyMenus = modernSkin.layout.isNarrow();
    LibraryColors look;
    const QString style = panelStyle(look);
    if (mediaLibraryWindow->isEmbedded()) {
        mediaLibraryWindow->restyle(look, style);
        mediaLibraryWindow->setCompact(narrow);
    }
    if (avsBar) {
        avsBar->setStyleSheet(avsBarStyle(look, style));
        avsBar->setCompact(narrow);
    }
    if (playlistWindow->trackList()->parentWidget() == this) {
        playlistWindow->setCompact(narrow);
        playlistWindow->embedList(this, &modernSkin);
    }
}

QString WinampWindow::avsBarStyle(const LibraryColors &look, const QString &style) {
    return style + QString("QPushButton, QLabel {color:%1;}").arg(look.windowText.name());
}

void WinampWindow::runWelcome() {
    WelcomeWindow welcome(mediaLibraryWindow->mediaIndex(), activeSkinPath, skinColorId);
    welcome.exec();
    if (welcome.lookChosen()) {
        if (welcome.skin() != activeSkinPath) onSkinChanged(welcome.skin());
        setSkinColor(welcome.color());
    }
    saveAllSettings();
}

// Adds "Color" to the Skins menu if the current skin can change its color.
void WinampWindow::addSkinColorMenu(QMenu *skins) {
    const QString standard = isModernSkin ? modernSkin.layout.defaultAccent() : QString();
    if (standard.isEmpty()) return;
    const QString current = skinColorId.isEmpty() ? standard : skinColorId;
    QMenu *menu = skins->addMenu("Color");
    menu->setStyleSheet("QMenu::icon {left:9px;}");
    auto *group = new QActionGroup(menu);
    const auto add = [&](QMenu *to, const SkinAccent::Choice &choice) {
        QAction *act = to->addAction(QIcon(SkinAccent::fromId(choice.id).sample(16, devicePixelRatioF(), choice.id == current)), choice.name);
        act->setIconVisibleInMenu(true);
        act->setCheckable(true);
        act->setChecked(choice.id == current);
        group->addAction(act);
        connect(act, &QAction::triggered, this, [this, id = choice.id] { setSkinColor(id); });
    };
    for (const auto &choice : SkinAccent::solids()) {
        add(menu, choice);
        if (choice.id == standard) menu->addSeparator();
    }
    menu->addSeparator();
    QMenu *soft = menu->addMenu("Pastel");
    soft->setStyleSheet(menu->styleSheet());
    for (const auto &choice : SkinAccent::pastels()) add(soft, choice);
    for (const auto &choice : SkinAccent::blends()) add(menu, choice);
    menu->addSeparator();
    const bool own = current.startsWith('#');
    add(menu, {own ? current : standard, "Custom..."});
    QAction *custom = menu->actions().constLast();
    if (!own) custom->setIcon(QIcon());
    custom->setChecked(own);
    custom->disconnect(this);
    connect(custom, &QAction::triggered, this, [this, current] {
        auto *dialog = new SkinColorDialog(current, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &SkinColorDialog::colorChosen, this, &WinampWindow::setSkinColor);
        dialog->open();
    });
}

// Rebuild a resizable layout and move the real list and library widgets into
// their panes. Fixed layouts keep painting their own small playlist.
void WinampWindow::arrangeModern() {
    auto &layout = modernSkin.layout;
    if (!layout.resizable) return;
    const bool glass = frostedGlass && layout.wantsGlass() && windowBlur && windowBlur->available();
    if (glass != modernSkin.glass) {
        modernSkin.glass = glass;
        update();
    }
    const bool wasNarrow = layout.isNarrow();
    modernSkin.arrange(size());
    modernHovered = -1;
    // A skin can cut the two top corners off its window.
    const int cut = isMaximized() || isFullScreen() ? 0 : layout.cornerCut();
    if (cut > 0)
        setMask(QRegion(QPolygon({{cut, 0}, {width() - cut, 0}, {width(), cut}, {width(), height()},
                                  {0, height()}, {0, cut}})));
    else
        clearMask();
    if (layout.hasPlaylist && playlistWindow->trackList()->parentWidget() != this)
        playlistWindow->embedList(this, &modernSkin);
    const bool addLibrary = layout.hasLibrary && !mediaLibraryWindow->isEmbedded();
    const bool addAvs = layout.hasAvs && AvsPlayer::installed() && !avsPane;
    if (addLibrary || addAvs) {
        LibraryColors look;
        const QString style = panelStyle(look);
        if (addLibrary) mediaLibraryWindow->embed(this, look, style);
        if (addAvs) {
            avsPane = new AvsDisplay(avs, this);
            avsBar = new AvsBar(avs, this);
            avsBar->setStyleSheet(avsBarStyle(look, style));
            connect(avsBar, &AvsBar::toggled, this, [this] {
                avsInPane = !avsInPane;
                updateAvs();
                QSettings(configPath(), QSettings::IniFormat).setValue("avs/pane", avsInPane);
                arrangeModern();
            });
            connect(avsPane, &AvsDisplay::fullScreenRequested, this, [this] { openAvs(true); });
            connect(avsBar, &AvsBar::fullScreenRequested, this, [this] { openAvs(true); });
        }
    }
    if (wasNarrow != layout.isNarrow() || ((addLibrary || addAvs) && layout.isNarrow())) restylePanels();
    QRect list, library, picture, buttons;
    for (const auto &c : layout.controls) {
        if (!modernVisible(c)) continue;
        if (c.action == "PLAYLIST") list = c.rect;
        if (c.action == "LIBRARY") library = c.rect;
        if (c.action == "AVS" && avsInPane) picture = c.rect;
        if (c.action == "AVSBAR") buttons = c.rect;
    }
    const auto place = [](QWidget *w, const QRect &r) {
        if (!r.isEmpty()) w->setGeometry(r);
        w->setVisible(!r.isEmpty());
    };
    if (layout.hasPlaylist) place(playlistWindow->trackList(), list);
    if (layout.hasLibrary) place(mediaLibraryWindow, library);
    if (avsPane) {
        place(avsPane, picture);
        place(avsBar, buttons);
    }
    if (windowBlur) {
        // The lists are solid, so nothing behind them needs blurring.
        QRegion frost;
        if (glass) frost = (mask().isEmpty() ? QRegion(rect()) : mask()).subtracted(list).subtracted(library);
        windowBlur->setRegion(frost);
    }
    update();
}

QRegion WinampWindow::movingRegion() const {
    QRegion region;
    if (!isModernSkin) {
        if (visMode != 0) region = classicRect(shadeMode ? QRect(79, 5, 38, 5) : QRect(24, 43, 75, 16));
        return region;
    }
    for (const auto &c : modernSkin.layout.controls)
        if ((c.tag == "vis" || (c.action == "AVS" && !modernSkin.layout.resizable)) && modernVisible(c))
            region += c.rect;
    return region;
}

// AVS runs for the skin's own display, for the separate window, or not at all.
void WinampWindow::updateAvs() {
    const auto &layout = modernSkin.layout;
    const bool inSkin = isModernSkin && layout.hasAvs;
    QSize display;
    if (inSkin && !layout.resizable)
        for (const auto &c : layout.controls)
            if (c.action == "AVS") display = c.rect.size();
    avs->setSkinDisplay(display, this);
    avs->setEnabled(avsWindow || (inSkin && (!layout.resizable || avsInPane)));
}

void WinampWindow::openAvs(bool fullScreen) {
    if (!avsWindow) {
        avsWindow = new AvsWindow(avs);
        // The pointer still names the window while it sends this signal.
        connect(avsWindow, &QObject::destroyed, this, [this] {
            avsWindow = nullptr;
            updateAvs();
        });
        updateAvs();
    }
    if (fullScreen) {
        avsWindow->openFullScreen();
        return;
    }
    avsWindow->show();
    avsWindow->raise();
    avsWindow->activateWindow();
}

void WinampWindow::releasePanels() {
    delete avsPane;
    delete avsBar;
    avsPane = nullptr;
    avsBar = nullptr;
    g_roomyMenus = false;
    if (playlistWindow) playlistWindow->setCompact(false);
    if (mediaLibraryWindow) mediaLibraryWindow->setCompact(false);
    if (playlistWindow && playlistWindow->trackList()->parentWidget() == this)
        playlistWindow->embedList(nullptr, nullptr);
    if (mediaLibraryWindow && mediaLibraryWindow->isEmbedded())
        mediaLibraryWindow->embed(nullptr);
    if (modernSkin.layout.resizable) savedSplits = modernSkin.layout.splits;
    modernSkin.glass = false;
    if (windowBlur) windowBlur->setRegion({});
    unsetCursor();
}

Qt::Edges WinampWindow::modernEdges(QPoint pos) const {
    Qt::Edges edges;
    if (!modernSkin.layout.resizable || isMaximized()) return edges;
    const int margin = 5, corner = 16;
    if (pos.x() >= width() - corner && pos.y() >= height() - corner)
        return Qt::RightEdge | Qt::BottomEdge;
    if (pos.x() < margin) edges |= Qt::LeftEdge;
    if (pos.x() >= width() - margin) edges |= Qt::RightEdge;
    if (pos.y() < margin) edges |= Qt::TopEdge;
    if (pos.y() >= height() - margin) edges |= Qt::BottomEdge;
    return edges;
}

bool WinampWindow::modernDoubleClick(QPoint pos) {
    const int hit = modernHit(pos);
    if (hit >= 0) return false;
    for (const auto &c : modernSkin.layout.controls) {
        if (c.tag == "vis" && modernVisible(c) && c.rect.contains(pos)) {
            openMilkdrop();
            return true;
        }
    }
    if (pos.y() < modernSkin.layout.titleHeight()) {
        isMaximized() ? showNormal() : showMaximized();
        return true;
    }
    return false;
}

void WinampWindow::refreshNowPlaying() {
    if (nowFile == currentFile) return;
    nowFile = currentFile;
    nowTags = TagMetadata::readTags(currentFile);
    nowArt = nowArtScaled = QPixmap();
    if (!currentFile.isEmpty() && !isRemoteMediaLocation(currentFile))
        nowArt = QPixmap::fromImage(CoverArt::load({currentFile}, 600));
}

QString WinampWindow::modernText(const SkinControl &c) {
    const QString display = c.get("display").toLower();
    const auto clock = [](qint64 ms) {
        const qint64 s = qMax<qint64>(0, ms) / 1000;
        return QString("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'));
    };
    const QString name = metaTitle.isEmpty() ? QFileInfo(currentFile).completeBaseName() : metaTitle;
    if (display == "time") return clock(shownPosition());
    if (display == "songlength") return trackLengthMs() > 0 ? clock(trackLengthMs()) : QString();
    if (display == "songname") return name;
    if (display == "bitrate") return mediaBitrate > 0 ? QString::number(mediaBitrate) : QString();
    if (display == "songsamplerate") return mediaSampleRate > 0 ? QString::number(mediaSampleRate) : QString();
    if (display == "crossfade") return QString("%1").arg(crossfadeSeconds, 2, 10, QChar('0'));
    if (display == "songgenre" || display == "songyear") {
        refreshNowPlaying();
        return display == "songgenre" ? nowTags.genre : nowTags.year;
    }
    if (display == "songtitle" || display == "songartist" || display == "songalbum") {
        refreshNowPlaying();
        // A cue track or a station names itself; the file's own tags are then
        // the album's, not the song's.
        const bool own = !nowTags.title.isEmpty() && name.contains(nowTags.title);
        if (display == "songtitle") {
            const QString title = own ? nowTags.title : name;
            return title.isEmpty() ? c.get("text") : title;
        }
        if (display == "songalbum") return nowTags.album;
        return own ? nowTags.artist : QString();
    }
    if (display == "songinfo") {
        QStringList parts;
        if (mediaBitrate > 0) parts << QString("%1 kbps").arg(mediaBitrate);
        if (mediaSampleRate > 0) parts << QString("%1 kHz").arg(mediaSampleRate);
        if (mediaChannels > 0) parts << (mediaChannels == 1 ? tr("mono") : mediaChannels == 2 ? tr("stereo")
                                                             : tr("%1 channels").arg(mediaChannels));
        return parts.join(QString::fromUtf8("  \u00b7  "));
    }
    if (display == "pe_time" || (display == "pe_info" && modernSkin.hasBitmapFont(c.get("font")))) {
        // Selected time / total time. Winamp's own skin fonts only have digits.
        qint64 chosen = 0, total = 0;
        const auto *list = playlistWindow->trackList();
        for (int i = 0; i < playlistWindow->trackCount(); ++i) {
            total += playlistWindow->durationAt(i);
            if (list->item(i) && list->item(i)->isSelected()) chosen += playlistWindow->durationAt(i);
        }
        return clock(chosen) + "/" + clock(total);
    }
    if (display == "pe_info") return playlistWindow->totalTimeText();
    return c.get("text");
}

QString WinampWindow::modernTooltip(const SkinControl &c) const {
    if (c.action == "REPEAT" && modernSkin.layout.resizable)
        return !repeatOn ? tr("Repeat is off") : repeatTrack ? tr("Repeating this track") : tr("Repeating the playlist");
    return modernSkin.layout.resizable ? c.get("tooltip") : QString();
}

void WinampWindow::wheelEvent(QWheelEvent *event) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    const QPoint pos = event->position().toPoint();
#else
    const QPoint pos = event->pos();
#endif
    const int index = isModernSkin ? modernHit(pos) : -1;
    if (index >= 0 && modernSkin.layout.controls[index].action == "PLAYLIST") {
        const int rows = modernSkin.layout.controls[index].rect.height() / rowHeight;
        const int delta = event->angleDelta().y();
        if (delta) inlineFirst = qBound(0, inlineFirst + (delta > 0 ? -1 : 1),
                                       qMax(0, playlistWindow->trackCount() - rows));
        event->accept();
        update();
        return;
    }
    QWidget::wheelEvent(event);
}

void WinampWindow::paintInlinePlaylist(QPainter &p, QRect r) {
    const int rows = r.height() / rowHeight;
    const int count = playlistWindow->trackCount();
    const int playing = playlistWindow->playingTrackIndex();
    if (!rows) return;
    if (inlinePlaying != playing) {
        inlinePlaying = playing;
        if (playing >= 0 && (playing < inlineFirst || playing >= inlineFirst + rows))
            inlineFirst = playing - rows / 2;
    }
    inlineFirst = qBound(0, inlineFirst, qMax(0, count - rows));
    p.save();
    p.setClipRect(r);
    QFont font;
    font.setPixelSize(11);
    p.setFont(font);
    if (count > rows) {
        const int h = qMax(5, r.height() * rows / count);
        const int y = r.y() + (r.height() - h) * inlineFirst / (count - rows);
        p.fillRect(r.right() - 2, r.y(), 3, r.height(), Qt::black);
        p.fillRect(r.right() - 2, y, 3, h, Qt::white);
        r.adjust(0, 0, -6, 0);
    }
    for (int j = 0; j < rows && inlineFirst + j < count; ++j) {
        const int row = inlineFirst + j;
        QRect line(r.x(), r.y() + j * rowHeight, r.width(), rowHeight);
        p.setPen(row == playing ? Qt::green : Qt::white);
        const qint64 seconds = playlistWindow->durationAt(row) / 1000;
        if (seconds > 0) {
            QString time = QString("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
            p.drawText(line, Qt::AlignVCenter | Qt::AlignRight, time);
            line.setRight(line.right() - p.fontMetrics().boundingRect(time).width() - 5);
        }
        QString label = playlistWindow->spanAt(row).title;
        if (label.isEmpty()) label = QFileInfo(playlistWindow->trackAt(row)).completeBaseName();
        label = QString("%1. %2").arg(row + 1).arg(label);
        p.drawText(line, Qt::AlignVCenter, p.fontMetrics().elidedText(label, Qt::ElideRight, line.width()));
    }
    p.restore();
}

void WinampWindow::refreshModernLayout() {
    syncStandalonePanels();
    modernPressed = modernHovered = -1;
    applyWindowSize();
    if (modernSkin.layout.resizable) {
        clearMask();
        arrangeModern();
        return;
    }
    // Use the actual artwork to shape a non-rectangular player. Recompute
    // only when switching layouts or opening/closing a drawer.
    QPixmap shape(size());
    shape.fill(Qt::transparent);
    QPainter painter(&shape);
    painter.drawPixmap(rect(), modernSkin.getBitmap(modernSkin.layout.background));
    for (const auto &c : modernSkin.layout.controls) {
        if (!modernVisible(c)) continue;
        if (c.tag == "layer") painter.drawPixmap(c.rect, modernSkin.getBitmap(c.get("image")));
        else if (!c.action.isEmpty()) painter.fillRect(c.rect, Qt::black);
    }
    painter.end();
    const auto mask = shape.mask();
    if (mask.isNull()) clearMask();
    else setMask(mask);
    update();
}

int WinampWindow::modernHit(QPoint pos) const {
    const auto &items = modernSkin.layout.controls;
    for (int i = items.size() - 1; i >= 0; --i) {
        const auto &c = items[i];
        if (modernSkin.layout.resizable && c.get("ghost") == "1") continue;
        if (c.rect.contains(pos) && (!modernSkin.layout.resizable || c.clip.contains(pos)) && !c.action.isEmpty() && modernVisible(c)) return i;
    }
    return -1;
}

void WinampWindow::modernSlide(const SkinControl &c, QPoint pos) {
    if (c.action == "SPLIT") {
        const bool fromRight = c.get("from").toLower().startsWith('r');
        const int half = modernSkin.layout.dividerWidth / 2;
        const int least = qMax(20, c.number("minwidth", 80));
        const int pane = fromRight ? c.bounds.right() - pos.x() - half : pos.x() - half - c.bounds.x();
        modernSkin.layout.splits[c.id()] =
            qBound(least, pane, qMax(least, c.bounds.width() - modernSkin.layout.dividerWidth - least));
        arrangeModern();
        return;
    }
    const auto thumb = modernSkin.getBitmap(c.get("thumb"));
    const bool vertical = c.vertical();
    const int length = vertical ? c.rect.height() : c.rect.width();
    const int handle = vertical ? thumb.height() : thumb.width();
    const int offset = vertical ? c.rect.bottom() - pos.y() : pos.x() - c.rect.left();
    const double f = qBound(0., (offset - handle / 2.) / qMax(1, length - handle), 1.);
    if (c.action == "SEEK" && trackLengthMs() > 0) seekDragPos = qRound64(f * trackLengthMs());
    else if (c.action == "VOLUME") setPluginVolume(qRound(f * 255));
    else if (c.action == "PAN") {
        balance = qRound(f * 254) - 127;
        if (qAbs(balance) < 10) balance = 0;
    } else if (c.action == "EQ_BAND" || c.action == "EQ_PREAMP") {
        const int band = c.action == "EQ_PREAMP" ? 0 : c.number("param");
        eqWindow->setSliderValue(band, qRound(f * 63));
    }
    update();
}

void WinampWindow::modernAction(SkinControl c, QPoint pos) {
    const auto &a = c.action;
    auto &layout = modernSkin.layout;
    if (a == "PLAY") playOrResume();
    else if (a == "PAUSE") player->pause();
    else if (a == "STOP") stopPlayback();
    else if (a == "PREV") playPrevious();
    else if (a == "NEXT") playNext();
    else if (a == "EJECT") openFile();
    else if (a == "CLOSE") close();
    else if (a == "MINIMIZE") showMinimized();
    else if (a == "MAXIMIZE") isMaximized() ? showNormal() : showMaximized();
    else if (a == "TAB") showModernTab(c.get("param").toLower());
    else if (a.startsWith("PE_"))
        playlistWindow->showPanelMenu(a, mapToGlobal(QPoint(c.rect.left(), c.rect.bottom() + 1)));
    else if (a == "SIDE_MENU") {
        QMenu menu(this);
        menu.setStyleSheet(waMenuStyle());
        const auto add = [&](const QString &text, const QString &tab) {
            QAction *item = menu.addAction(text, this, [this, tab] { showModernTab(tab); });
            item->setCheckable(true);
            item->setChecked(layout.activeSide == tab);
        };
        add(tr("Song details"), "side:info");
        add(tr("Equalizer"), "side:eq");
        add(tr("Visualization"), "side:vis");
        menu.exec(mapToGlobal(QPoint(c.rect.left(), c.rect.bottom() + 1)));
    } else if (a == "PL_SIZE") {
        layout.bentoState.tallPlaylist = tallPlaylist = !layout.bentoState.tallPlaylist;
        arrangeModern();
    } else if (a == "COLLAPSE") {
        layout.bentoState.collapsed = !layout.bentoState.collapsed;
        if (isMaximized()) showNormal();
        applyWindowSize();
        arrangeModern();
    } else if (a == "EQ_ALL") {
        for (int i = 1; i <= 10; ++i) eqWindow->setSliderValue(i, c.number("param", 31));
    } else if (a == "CROSSFADE") crossfadeOn = !crossfadeOn;
    else if (a == "CROSSFADE_LESS") crossfadeSeconds = qMax(1, crossfadeSeconds - 1);
    else if (a == "CROSSFADE_MORE") crossfadeSeconds = qMin(10, crossfadeSeconds + 1);
    else if (a == "SYSMENU") showContextMenu(mapToGlobal(QPoint(c.rect.left(), c.rect.bottom() + 1)), c.get("param"));
    else if (a == "REPEAT") cycleRepeat();
    else if (a == "SHUFFLE") shuffleOn = !shuffleOn;
    else if (a == "VIS" && layout.hasAvs && !layout.resizable) {
        avs->setEnabled(!avs->enabled());
    } else if (a == "AVS" && avs->enabled()) {
        avs->nextPreset();
    } else if (a == "VIS") openMilkdrop();
    else if (a == "EQ_TOGGLE") eqWindow->tryToggleEnabled();
    else if (a == "EQ_AUTO") eqWindow->toggleAuto();
    else if (a == "MENU" && c.get("param") == "presets") eqWindow->showPresetsMenu(mapToGlobal(pos));
    else if (a == "RESET") {
        for (int i = 0; i <= 10; ++i) eqWindow->setSliderValue(i, 31);
    } else if (a == "SWITCH") {
        if (modernSkin.selectLayout(c.get("param"))) refreshModernLayout();
    } else if (a == "HIDE") {
        (c.drawer == "leftdrawer" ? layout.leftOpen : layout.rightOpen) = false;
        refreshModernLayout();
    } else if (a == "PL" || a == "EQ") {
        togglePanel(a == "EQ");
    } else if (a == "PLAYLIST") {
        const int offset = (pos.y() - c.rect.y()) / rowHeight;
        if (offset >= c.rect.height() / rowHeight) return;
        const int row = inlineFirst + offset;
        if (row < playlistWindow->trackCount()) {
            playlistWindow->setCurrentTrackIndex(row);
            playTrack(playlistWindow->trackAt(row));
        }
    } else if (a == "MUTE") {
        if (volume) { savedMuteVolume = volume; setPluginVolume(0); }
        else setPluginVolume(savedMuteVolume);
    }
}

// Nine pieces: the corners keep their size and the rest stretches.
void WinampWindow::paintGrid(QPainter &p, const QRect &r, const SkinControl &c) {
    static const char *names[3][3] = {{"topleft", "top", "topright"},
                                      {"left", "middle", "right"},
                                      {"bottomleft", "bottom", "bottomright"}};
    QPixmap pix[3][3];
    int w[3] = {}, h[3] = {};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            pix[i][j] = modernSkin.getBitmap(c.get(names[i][j]));
            if (i != 1) h[i] = qMax(h[i], pix[i][j].height());
            if (j != 1) w[j] = qMax(w[j], pix[i][j].width());
        }
    w[0] = qMin(w[0], r.width());
    w[2] = qMin(w[2], r.width() - w[0]);
    h[0] = qMin(h[0], r.height());
    h[2] = qMin(h[2], r.height() - h[0]);
    w[1] = r.width() - w[0] - w[2];
    h[1] = r.height() - h[0] - h[2];
    for (int i = 0, y = r.y(); i < 3; y += h[i++])
        for (int j = 0, x = r.x(); j < 3; x += w[j++])
            if (w[j] > 0 && h[i] > 0 && !pix[i][j].isNull()) p.drawPixmap(QRect(x, y, w[j], h[i]), pix[i][j]);
}

void WinampWindow::paintModern(QPainter &p) {
    const auto &layout = modernSkin.layout;
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(rect(), modernSkin.glass ? Qt::transparent : Qt::black);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.drawPixmap(rect(), modernSkin.getBitmap(layout.background));
    const bool showAvs = !layout.resizable && avs->enabled() && !avs->frame().isNull() &&
                         player->playbackState() != QMediaPlayer::StoppedState;
    const qreal scale = devicePixelRatioF();
    const double progress = trackLengthMs() > 0 ? double(shownPosition()) / trackLengthMs() : 0.;
    for (int i = 0; i < layout.controls.size(); ++i) {
        const auto &c = layout.controls[i];
        if (!modernVisible(c)) continue;
        const QRect r = c.rect;
        const auto &a = c.action;
        if (layout.resizable) {
            if (!c.clip.intersects(r)) continue;
            p.setClipRect(c.clip);
        }
        if (c.tag == "rect") {
            const QColor color = modernSkin.color(c.get("color"), Qt::transparent);
            if (c.get("filled") == "0") {
                p.setPen(color);
                p.setBrush(Qt::NoBrush);
                p.drawRect(r.adjusted(0, 0, -1, -1));
            } else {
                p.fillRect(r, color);
            }
        } else if (c.tag == "gradient") {
            QLinearGradient g(r.topLeft(), c.vertical() ? r.bottomLeft() : r.topRight());
            const auto stops = c.get("points").split(';');
            for (const auto &stop : stops)
                g.setColorAt(qBound(0., stop.section('=', 0, 0).toDouble(), 1.),
                             modernSkin.color(stop.section('=', 1), Qt::transparent));
            p.fillRect(r, g);
        } else if (c.tag == "albumart") {
            refreshNowPlaying();
            if (nowArt.isNull()) {
                p.drawPixmap(r, modernSkin.getSharpBitmap(c.get("notfoundimage"), scale));
                continue;
            }
            const QSize wanted = (QSizeF(r.size()) * scale).toSize();
            if (nowArtScaled.size() != wanted) {
                const QPixmap full = nowArt.scaled(wanted, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
                nowArtScaled = full.copy((full.width() - wanted.width()) / 2, (full.height() - wanted.height()) / 2,
                                         wanted.width(), wanted.height());
            }
            p.drawPixmap(r, nowArtScaled);
        } else if (c.tag == "grid") {
            QRect box = r;
            const QString kind = c.get("progress");
            if (!kind.isEmpty()) box.setWidth(qRound(r.width() * (kind == "seek" ? progress : volume / 255.)));
            if (!box.isEmpty()) paintGrid(p, box, c);
        } else if (c.tag == "status") {
            const auto now = player->playbackState();
            p.drawPixmap(r, modernSkin.getBitmap(c.get(now == QMediaPlayer::PlayingState ? "playbitmap"
                : now == QMediaPlayer::PausedState ? "pausebitmap" : "stopbitmap")));
        } else if (a == "SPLIT") {
            if (c.get("vbitmap").isEmpty())
                p.drawPixmap(r, modernSkin.getBitmap("wasabi.framewnd.verticaldivider"));
        } else if (c.tag == "nstatesbutton") {
            const int state = a == "SHUFFLE" ? int(shuffleOn) : !repeatOn ? 0 : repeatTrack ? 2 : 1;
            const QString key = i == modernPressed ? "downimage" : i == modernHovered ? "hoverimage" : "image";
            const auto pix = modernSkin.getBitmap(c.get(key) + QString::number(state));
            if (!pix.isNull()) p.drawPixmap(r.topLeft(), pix);
        } else if (a == "LIBRARY" || a == "AVSBAR" || ((a == "PLAYLIST" || a == "AVS") && layout.resizable)) {
            continue; // real widgets sit here
        } else if (c.tag == "slider") {
            double f = 0;
            if (a == "VOLUME") f = volume / 255.;
            else if (a == "PAN") f = (balance + 127) / 254.;
            else if (a == "SEEK") f = progress;
            else if (a == "EQ_BAND") f = eqWindow->getBandValue(c.number("param") - 1) / 63.;
            else if (a == "EQ_PREAMP") f = eqWindow->getPreampValue() / 63.;
            QString thumbId = c.get(i == modernPressed ? "downthumb" : i == modernHovered ? "hoverthumb" : "thumb");
            if (modernSkin.getBitmap(thumbId).isNull()) thumbId = c.get("thumb");
            const auto thumb = modernSkin.getBitmap(thumbId);
            const int dx = r.width() - thumb.width(), dy = r.height() - thumb.height();
            const auto fill = modernSkin.getBitmap(c.get("fillimage"));
            if (!fill.isNull()) {
                QRect bar = r;
                if (c.vertical()) bar.setTop(r.y() + qRound(dy * (1. - f)) + thumb.height() / 2);
                else bar.setWidth(qRound(dx * f) + thumb.width() / 2);
                if (const int size = c.number("fillsize")) {
                    // Thinner than the thumb, along the middle of the track.
                    if (c.vertical()) bar = QRect(r.x() + (r.width() - size) / 2, bar.y(), size, bar.height());
                    else bar = QRect(bar.x(), r.y() + (r.height() - size) / 2, bar.width(), size);
                }
                // The fill keeps its colors in place while the bar grows.
                const QRectF part = c.vertical()
                    ? QRectF(0, double(bar.y() - r.y()) * fill.height() / r.height(), fill.width(),
                             double(bar.height()) * fill.height() / r.height())
                    : QRectF(0, 0, double(bar.width()) * fill.width() / r.width(), fill.height());
                if (!bar.isEmpty()) p.drawPixmap(QRectF(bar), fill, part);
            }
            p.drawPixmap(r.x() + qRound(dx * (c.vertical() ? .5 : f)),
                         r.y() + qRound(dy * (c.vertical() ? 1. - f : .5)), modernSkin.getSharpBitmap(thumbId, scale));
        } else if (c.tag == "text") {
            const QString label = modernText(c);
            if (!c.get("needs").isEmpty()) {
                SkinControl value = c;
                value.attributes["display"] = c.get("needs");
                if (modernText(value).isEmpty()) continue;
            }
            const QString bitmapFont = c.get("font");
            if (layout.resizable && modernSkin.hasBitmapFont(bitmapFont)) {
                const int tw = modernSkin.measureText(bitmapFont, label);
                const QString side = c.get("align").toLower();
                const int x = side == "right" ? r.right() + 1 - tw : side == "center" ? r.center().x() - tw / 2 : r.x();
                p.save();
                p.setClipRect(r, Qt::IntersectClip);
                modernSkin.drawBitmapText(p, bitmapFont, label, qMax(r.x(), x),
                    r.y() + qMax(0, (r.height() - modernSkin.fontHeight(bitmapFont)) / 2), -1, c.number("timecolonwidth"));
                p.restore();
                continue;
            }
            QFont font;
            QString family = modernSkin.fontFamily(c.get("font"));
            if (family.isEmpty() && layout.bento) family = c.get("font");
            if (!family.isEmpty()) font.setFamily(family);
            font.setBold(c.number("bold") > 0);
            font.setPixelSize(qBound(1, c.number("fontsize", 12), r.height()));
            p.setFont(font);
            p.setPen(modernSkin.color(c.get("color")));
            // Older layouts keep their centered text.
            const QString align = layout.resizable ? c.get("align").toLower() : QStringLiteral("center");
            // Shrink a caption made for a narrower font before cutting it off.
            while (layout.bento && c.get("display").isEmpty() && font.pixelSize() > 9
                   && p.fontMetrics().horizontalAdvance(label) > r.width()) {
                font.setPixelSize(font.pixelSize() - 1);
                p.setFont(font);
            }
            const auto side = align == "center" ? Qt::AlignHCenter : align == "right" ? Qt::AlignRight : Qt::AlignLeft;
            p.drawText(r, side | (layout.bento && c.get("valign") == "top" ? Qt::AlignTop : Qt::AlignVCenter), p.fontMetrics().elidedText(label, Qt::ElideRight, r.width()));
        } else if (a == "PLAYLIST") {
            paintInlinePlaylist(p, r);
        } else if (a == "AVS") {
            if (showAvs) p.drawImage(r, avs->frame());
        } else if (c.tag == "vis") {
            if (layout.hasAvs && showAvs) continue;
            const bool stopped = player->playbackState() == QMediaPlayer::StoppedState;
            if (r.height() >= 80 && (stopped || !mediaChannels)) {
                QString title = metaTitle.isEmpty() ? QFileInfo(currentFile).completeBaseName() : metaTitle;
                if (title.isEmpty()) {
                    const int row = playlistWindow->currentTrackIndex();
                    title = QFileInfo(playlistWindow->trackAt(qMax(0, row))).completeBaseName();
                }
                p.save();
                QFont font;
                font.setPixelSize(13);
                p.setFont(font);
                p.setPen(skinColor(c.get("colorband1")));
                p.drawText(r.adjusted(8, 8, -8, -8), Qt::AlignCenter | Qt::TextWrapAnywhere,
                           title.isEmpty() ? QString::fromUtf8(kWinampWindowTitle) : title);
                p.restore();
                continue;
            }
            if (stopped) continue;
            if (layout.resizable) {
                // colorband1 is the bottom of the bar and colorband16 the top.
                QLinearGradient bands(r.bottomLeft(), r.topLeft());
                for (int k = 1; k <= 16; ++k)
                    bands.setColorAt((k - 1) / 15., modernSkin.color(c.get(QString("colorband%1").arg(k)), Qt::green));
                const double step = double(r.width()) / spectrumBands;
                for (int b = 0; b < spectrumBands; ++b) {
                    const int h = qRound(spectrumData[b] * r.height());
                    p.fillRect(QRectF(r.x() + b * step, r.bottom() + 1 - h, qMax(1., step - (step > 12 ? 3 : 1)), h), bands);
                }
                continue;
            }
            for (int b = 0; b < 19; ++b) {
                const int h = qRound(spectrumData[b] * r.height());
                p.fillRect(r.x() + b * r.width() / 19, r.bottom() + 1 - h,
                           qMax(1, r.width() / 19 - 1), h, skinColor(c.get("colorband1")));
            }
        } else {
            const bool active = (a == "SHUFFLE" && shuffleOn) || (a == "REPEAT" && repeatOn) ||
                (a == "EQ_TOGGLE" && eqWindow->isEnabled()) || (a == "EQ_AUTO" && eqWindow->isAutoEnabled()) ||
                (a == "EQ" && (layout.hasEq ? eqPanelOpen() : eqBtnOn)) ||
                (a == "CROSSFADE" && crossfadeOn) || (a == "TAB" && c.get("param").toLower() == layout.page()) ||
                (a == "PL" && playlistOpen());
            QString key = i == modernPressed ? "downimage" : i == modernHovered ? "hoverimage" : "";
            // A lit toggle keeps its lit artwork under the pointer.
            if (layout.resizable && active && key == "hoverimage") key.clear();
            auto pix = modernSkin.getSharpBitmap(c.get(key), scale);
            if (pix.isNull() && a == "REPEAT" && repeatOn && repeatTrack)
                pix = modernSkin.getSharpBitmap(c.get("activeoneimage"), scale);
            if (pix.isNull() && active) pix = modernSkin.getSharpBitmap(c.get("activeimage"), scale);
            // Diablo II normally swaps the panel artwork from a skin script.
            if (pix.isNull() && active && a == "EQ" && c.get("image").toLower() == "eq.off")
                pix = modernSkin.getBitmap("eq.on");
            if (pix.isNull()) pix = modernSkin.getSharpBitmap(c.get("image"), scale);
            if (c.id() == "monster" && mediaChannels > 0)
                pix = modernSkin.getBitmap(mediaChannels == 1 ? "player.songinfo.mono"
                    : mediaChannels == 2 ? "player.songinfo.stereo" : "player.songinfo.multi");
            if (pix.isNull()) continue;
            if (c.id() == "seekbar" || c.id() == "volbar") {
                int w = c.id() == "seekbar" ? qRound(pix.width() * progress) : qRound(r.width() * volume / 255.);
                if (w > 0) p.drawPixmap(QRect(r.x(), r.y(), w, r.height()), pix, QRect(0, 0, qMin(w, pix.width()), pix.height()));
            } else p.drawPixmap(r, pix);
        }
    }
}
