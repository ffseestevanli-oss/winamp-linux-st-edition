#pragma once

#include <QColor>
#include <QMap>
#include <QRect>
#include <QStringList>
#include <QVector>
#include <QXmlStreamReader>
#include "skin_element.h"
#include "bento_rules.h"

struct SkinControl : SkinElement {
    QRect rect;
    QString action;
    QString drawer;
    QString tab;      // page this control belongs to; empty when always shown
    QString offTab;   // hidden while this page is shown
    QRect bounds;     // whole split pane, for dividers
    QRect clip;       // visible part of the groups around it
    bool vertical() const { return get("orientation") == "vertical"; }
};

class ModernLayout {
    using Definition = SkinGroup;
    QMap<QString, Definition> groups;
    QMap<QString, QString> customTags;   // <Name:Tag> -> group that draws it
    const SkinElement *customOwner = nullptr;
    QVector<Definition> layouts;
    int budget = 0;
    QRect clip;
    int current = -1;
    int shown = -1;   // the layout on screen: `current`, or its narrow version

    int find(const QString &id) const {
        for (int i = 0; i < layouts.size(); ++i)
            if (!id.isEmpty() && layouts[i].root.id() == id.toLower()) return i;
        return -1;
    }
    // Which pages this arrangement has. The narrow one can have more.
    void readTabs() {
        tabs.clear();
        playlistTab.clear();
        for (const auto &c : controls) {
            if (c.action == "TAB" && !c.get("param").startsWith("side:")) tabs << c.get("param").toLower();
            if (c.action == "PLAYLIST") playlistTab = c.tab;
        }
    }
    // when="small expanded": our own skins say with these words what belongs to
    // the big and small playlist and to the collapsed window. All must be true.
    bool fits(const QString &when) const {
        const bool collapsed = bentoState.collapsed, tall = bentoState.tallPlaylist && !collapsed;
        for (const QString &word : when.toLower().split(' ', Qt::SkipEmptyParts))
            if ((word == "tall" && !tall) || (word == "small" && tall) || (word == "collapsed" && !collapsed)
                    || (word == "expanded" && collapsed)) return false;
        return true;
    }
    // relatx="0.5" and the like: a share of the parent's width.
    static int share(const SkinElement &e, const char *key, int extent) {
        const QString value = e.get(QLatin1String(key));
        if (value == QLatin1String("1")) return extent;
        return value.startsWith(QLatin1String("0.")) ? qRound(value.toDouble() * extent) : 0;
    }

    void placeBentoPanes(SkinElement &e) {
        const QString id = e.id();
        const auto set = [&e](const char *key, int value) {
            e.attributes.insert(QLatin1String(key), QString::number(value));
        };
        if (id.startsWith("player.mainframe") && e.tag == "wasabi_frame") {
            bentoState.playerX = e.number("x");
            bentoState.playerWidth = splits.value(id, e.number("width"));
            bentoState.playerShift = bentoState.playerWidth - e.number("width");
            if (!bentoState.tallPlaylist || bentoState.collapsed) return;
            set("strip", e.number("h"));
            set("relath", 1);
            set("h", -e.number("y") - 17);
        } else if (id == "player.mainframe.grabber") {
            set("x", bentoState.playerX + bentoState.playerWidth - 1);
        } else if (id == "player.dualwnd" && bentoState.tallPlaylist && !bentoState.collapsed) {
            set("relath", 1);
            set("h", 0);
        } else if (id == "sui.content" && bentoState.tallPlaylist && rightOpen) {
            set("w", e.number("w") - dividerWidth - splits.value("player.dualwnd", bentoState.playlistWidth));
        }
    }

    // <Wasabi:Frame> shows two groups side by side with a divider between
    // them. "width" measures the pane on the "from" side.
    template<class Lookup>
    void expandFrame(const SkinElement &e, QRect r, const QString &drawer, const QString &tab,
                     const Lookup &bitmap, int depth) {
        const auto left = groups.constFind(e.get("left").toLower());
        const auto right = groups.constFind(e.get("right").toLower());
        if (left == groups.constEnd() || right == groups.constEnd()) return;
        if (!rightOpen && (!bento || e.id() == "player.dualwnd")) {
            expand(*left, r, drawer, tab, bitmap, depth + 1);
            return;
        }
        const bool fromRight = e.get("from").toLower().startsWith('r');
        const int least = qMax(20, e.number("minwidth", 80));
        const int largest = e.number("maxwidth");
        const int most = largest < 0 ? r.width() + largest : r.width() - dividerWidth - least;
        if (most < least) return;
        const int pane = qBound(least, splits.value(e.id(), e.number("width", r.width() / 2)), most);
        const int leftWidth = fromRight ? r.width() - dividerWidth - pane : pane;
        expand(*left, QRect(r.x(), r.y(), leftWidth, r.height()), drawer, tab, bitmap, depth + 1);
        const int x = r.x() + leftWidth + dividerWidth;
        expand(*right, QRect(x, r.y(), r.right() + 1 - x, r.height()), drawer, tab, bitmap, depth + 1);
        if (e.get("resizable") == "0") return;
        SkinControl divider;
        static_cast<SkinElement &>(divider) = e;
        divider.action = "SPLIT";
        divider.drawer = drawer;
        divider.tab = tab;
        divider.rect = QRect(r.x() + leftWidth, r.y(), dividerWidth, r.height());
        divider.bounds = r;
        divider.clip = clip;
        // An enlarged Bento playlist stretches this frame past the player.
        if (bento && e.id().startsWith("player.mainframe") && e.number("strip"))
            divider.rect.setHeight(e.number("strip"));
        controls.append(divider);
    }

    template<class Lookup>
    void expand(const Definition &def, QRect parent, const QString &drawer,
                const QString &tab, const Lookup &bitmap, int depth) {
        if (depth > 12) return;
        for (SkinElement e : def.children) {
            if (--budget < 0) return;
            // The group that draws a custom tag was already adapted as that tag.
            const bool drawn = customOwner && e.tag == "group" && e.id() == customTags.value(customOwner->tag);
            if (bento && !drawn) {
                if (!BentoRules::adapt(e, customOwner, groups, bentoState, bitmap)) continue;
                placeBentoPanes(e);
            }
            const QString custom = customTags.value(e.tag);
            if (!custom.isEmpty() && groups.contains(custom)) {
                const SkinElement owner = e;
                const auto *outer = customOwner;
                Definition wrapper;
                e.tag = "group";
                e.attributes.insert("id", custom);
                wrapper.children.append(e);
                customOwner = &owner;
                expand(wrapper, parent, drawer, tab, bitmap, depth + 1);
                customOwner = outer;
                continue;
            }
            if (e.get("visible") == "0" || !fits(e.get("when"))) continue;
            const QString id = e.id();
            int x = parent.x() + e.number("x") + share(e, "relatx", parent.width());
            int y = parent.y() + e.number("y") + share(e, "relaty", parent.height());
            const auto group = groups.constFind(id);
            const bool isGroup = e.tag == "group";
            if (isGroup && group == groups.constEnd()) continue;
            const auto image = bitmap(e.get("image") + (e.tag == "nstatesbutton" ? "0" : ""));
            int w = e.number("w", isGroup ? group->root.number("w", parent.width()) : image.width());
            int h = e.number("h", isGroup ? group->root.number("h", parent.height()) : image.height());
            w += share(e, "relatw", parent.width());
            h += share(e, "relath", parent.height());
            if (const int fit = e.number("fitparent")) {
                const int inset = qMax(0, -fit);
                if (!e.attributes.contains("y") || fit < 0) y = parent.y() + inset;
                if (!e.attributes.contains("h") || fit < 0) h = parent.height() - 2 * inset;
                x = parent.x() + inset;
                w = parent.width() - 2 * inset;
            }
            if (w <= 0 || h <= 0 || w > 8192 || h > 8192) continue;
            const QString page = e.get("tab").isEmpty() ? tab : e.get("tab").toLower();
            if (e.tag == "wasabi_frame") {
                expandFrame(e, QRect(x, y, w, h), drawer, page, bitmap, depth);
                continue;
            }
            if (isGroup) {
                // Scripted drawer skins store their expanded X in a marker layer.
                QString side = drawer;
                if (id == "leftdrawer" || id == "rightdrawer") {
                    side = id;
                    for (const auto &marker : group->children)
                        if (marker.id() == id + "coords") x = marker.number("x", x);
                }
                const QRect outerClip = clip;
                clip = clip.intersected(QRect(x, y, w, h));
                expand(*group, QRect(x, y, w, h), side, page, bitmap, depth + 1);
                clip = outerClip;
                continue;
            }
            SkinControl c;
            static_cast<SkinElement &>(c) = e;
            c.drawer = drawer;
            c.tab = page;
            c.offTab = e.get("offtab");
            c.rect = QRect(x, y, w, h);
            c.clip = clip;
            c.action = e.get("action").toUpper();
            if (id == "shuffle" || id == "repeat") c.action = id.toUpper();
            // Winamp names its own windows by GUID as well as by short name.
            const QString hold = (e.get("param").isEmpty() ? e.get("hold") : e.get("param")).toLower();
            if (hold == "guid:{45f3f7c1-a6f3-4ee6-a15e-125e92fc3f8d}") c.attributes["param"] = "guid:pl";
            if (hold == "guid:{6b0edf80-c9a5-11d3-9f26-00c04f39ffc6}") c.attributes["param"] = "guid:ml";
            if (bento && hold == "guid:{0000000a-000c-0010-ff7b-01014263450c}" && e.tag != "button") {
                if (const auto *vis = BentoRules::child(groups, "player.display", "main.vis"))
                    c.attributes = vis->attributes;
                c.tag = "vis";
            }
            if (id == "pltoggle" || c.get("param").toLower() == "guid:pl")
                c.action = e.tag == "component" ? "PLAYLIST" : "PL";
            if ((e.tag == "component" || e.tag == "windowholder") && c.get("param").toLower() == "guid:ml")
                c.action = "LIBRARY";
            if (e.tag == "windowholder" && c.get("param").toLower() == "guid:pl") c.action = "PLAYLIST";
            if (id == "eqtoggle") c.action = "EQ";
            if (e.tag == "component" && e.get("param").toLower() == "guid:avs") c.action = "AVS";
            // Not one of Winamp's: the buttons that go with AVS in our own skins.
            if (e.tag == "component" && e.get("param").toLower() == "avs:buttons") c.action = "AVSBAR";
            if (id == "avstoggle") c.action = "VIS";
            if (id == "reseteq") c.action = "RESET";
            if (!drawer.isEmpty() && id.startsWith(drawer + "close")) c.action = "HIDE";
            if (!drawer.isEmpty() && id == drawer + "open") continue;
            controls.append(c);
        }
    }

public:
    QSize size;
    QString background;
    QVector<SkinControl> controls;
    bool leftOpen = true, rightOpen = true;
    bool hasEq = false, hasPlaylist = false, hasAvs = false, hasLibrary = false;
    // Single-window layouts such as Bento's have no fixed artwork behind them
    // and give a minimum size instead.
    int dividerWidth = 6;
    bool bento = false;
    BentoState bentoState;
    bool resizable = false;
    QSize minimumSize;
    QString activeTab, activeSide = "side:info", eqTab, libraryTab;
    QString playlistTab;   // set when the playlist is a page of its own
    QStringList tabs;
    QMap<QString, int> splits;
    QMap<QString, QString> colors;
    QMap<QString, QString> fontFiles;
    QString eqOpenLayout, eqClosedLayout;

    // Standalone PLEdit uses a separate container from an embedded guid:pl.
    SkinElement playlistContainer, playlistLayout;
    QVector<SkinElement> playlistButtons;
    QMap<QString, QColor> listColors;
    QVector<SkinElement> frameElements() const {
        return groups.value("wasabi.frame.layout").children;
    }

    // Included fragments inherit a copy of the surrounding layout and group.
    struct Cursor {
        QString group;
        int layout = -1;
        bool main = true, playlist = false, inPlaylistLayout = false;
    };
    void read(QXmlStreamReader &xml, Cursor &cursor) {
        const QString tag = xml.name().toString().toLower();
        if (xml.isEndElement()) {
            if (tag == "container") {
                cursor.main = true;
                cursor.playlist = false;
            }
            if (tag == "groupdef") cursor.group.clear();
            if (tag == "layout") {
                cursor.layout = -1;
                cursor.inPlaylistLayout = false;
            }
            return;
        }
        SkinElement e;
        e.tag = tag;
        for (const auto &a : xml.attributes())
            e.attributes.insert(a.name().toString().toLower(), a.value().toString());
        if (tag == "container") {
            cursor.main = e.id() == "main" || e.id() == "player" || e.id().isEmpty();
            cursor.playlist = e.id() == "pledit";
            if (cursor.playlist) playlistContainer = e;
        } else if (tag == "layout" && cursor.playlist && playlistLayout.tag.isEmpty()) {
            cursor.inPlaylistLayout = true;
            playlistLayout = e;
        } else if (tag == "button" && cursor.inPlaylistLayout) {
            playlistButtons.append(e);
        } else if (tag == "truetypefont") {
            fontFiles.insert(e.id(), e.get("file"));
        } else if (tag == "color") {
            colors.insert(e.id(), e.get("value"));
            if (!e.id().startsWith("wasabi.list.")) return;
            const auto parts = e.get("value").split(',');
            if (parts.size() == 3) {
                const QColor color(parts[0].toInt(), parts[1].toInt(), parts[2].toInt());
                if (color.isValid()) listColors.insert(e.id(), color);
            }
        } else if (tag == "groupdef") {
            cursor.group = e.id();
            groups[cursor.group].root = e;
            const QString custom = e.get("xuitag").toLower().replace(':', '_');
            if (!custom.isEmpty()) customTags.insert(custom, cursor.group);
        } else if (tag == "layout" && cursor.main) {
            cursor.layout = layouts.size();
            layouts.append(Definition{e, {}});
        } else if (tag == "group" || tag == "button" || tag == "togglebutton" ||
                   tag == "layer" || tag == "slider" || tag == "text" ||
                   tag == "vis" || tag == "component" || tag == "windowholder" ||
                   tag == "rect" || tag == "gradient" || tag == "albumart" || tag == "wasabi_frame" ||
                   tag == "grid" || tag == "status" || tag == "songticker" || tag == "progressgrid" ||
                   tag == "nstatesbutton" || tag == "menu" || tag.startsWith("bento_")) {
            if (!cursor.group.isEmpty()) groups[cursor.group].children.append(e);
            else if (cursor.layout >= 0) layouts[cursor.layout].children.append(e);
        }
    }

    template<class Lookup>
    bool select(const QString &id, const Lookup &bitmap) {
        for (int index = 0; index < layouts.size(); ++index) {
            const auto &layout = layouts[index];
            if (!id.isEmpty() && layout.root.id() != id.toLower()) continue;
            const QString bg = layout.root.get("background");
            const auto pix = bitmap(bg);
            QSize extent(layout.root.number("w", pix.width()), layout.root.number("h", pix.height()));
            const QSize least(layout.root.number("minimum_w"), layout.root.number("minimum_h"));
            bento = BentoRules::applies(groups);
            dividerWidth = bento ? 8 : 6;
            const bool flexible = bg.isEmpty() && !least.isEmpty();
            if (flexible)
                extent = QSize(layout.root.number("default_w", extent.width()),
                               layout.root.number("default_h", extent.height())).expandedTo(least);
            if (extent.isEmpty() || extent.width() > 4096 || extent.height() > 4096) continue;
            auto previous = std::move(controls);
            controls.clear();
            budget = 4096;
            const QRect canvas(QPoint(), extent);
            clip = canvas;
            expand(layout, canvas, QString(), QString(), bitmap, 0);
            for (const auto &c : controls) {
                if (budget >= 0 && c.action == "PLAY" && canvas.intersects(c.rect)
                        && !bitmap(c.get("image")).isNull()) {
                    hasEq = hasPlaylist = hasAvs = hasLibrary = false;
                    current = shown = index;
                    resizable = flexible;
                    if (const int strip = layout.root.number("collapsed_h")) bentoState.collapsedHeight = strip;
                    minimumSize = least;
                    if (const int slim = find(layout.root.get("narrow")); slim >= 0)
                        minimumSize = QSize(layouts[slim].root.number("minimum_w"), least.height());
                    activeTab.clear();
                    eqTab.clear();
                    libraryTab.clear();
                    eqOpenLayout.clear();
                    eqClosedLayout.clear();
                    for (const auto &item : controls) {
                        if (item.action == "AVS") hasAvs = true;
                        if (item.action == "PLAYLIST") hasPlaylist = true;
                        if (item.action == "EQ_BAND") {
                            hasEq = true;
                            eqTab = item.tab;
                        }
                        if (item.action == "LIBRARY") {
                            hasLibrary = true;
                            libraryTab = item.tab;
                        }
                        // The first tab button names the page shown at first.
                        if (item.action == "TAB" && activeTab.isEmpty())
                            activeTab = item.get("param").toLower();
                        if (item.action == "EQ") eqOpenLayout = item.get("param");
                        if (item.id() == "eqclose") eqClosedLayout = item.get("param");
                    }
                    if (!eqOpenLayout.isEmpty()) {
                        leftOpen = hasEq;
                        hasEq = true;
                    }
                    background = bg;
                    size = extent;
                    readTabs();
                    return true;
                }
            }
            controls = std::move(previous);
        }
        return false;
    }

    // Place the controls of the selected layout again, after a resize or a
    // change to a pane.
    template<class Lookup>
    void arrange(QSize extent, const Lookup &bitmap) {
        if (current < 0 || !resizable) return;
        size = extent;
        const auto &root = layouts[current].root;
        const int slim = size.width() < root.number("narrowbelow") ? find(root.get("narrow")) : -1;
        shown = slim < 0 ? current : slim;
        controls.clear();
        budget = 4096;
        clip = QRect(QPoint(), size);
        expand(layouts[shown], QRect(QPoint(), size), QString(), QString(), bitmap, 0);
        readTabs();
    }

    // Double-clicking above this line maximizes a resizable window.
    int cornerCut() const {
        return current < 0 ? 0 : qBound(0, layouts[current].root.number("cornercut", 0), 64);
    }
    // The accent a skin starts with, or empty if it has no use for one.
    QString defaultAccent() const {
        for (const auto &l : layouts)
            if (!l.root.get("accent").isEmpty()) return l.root.get("accent");
        return QString();
    }
    // The skin has see-through colors for when the desktop blurs behind it.
    bool wantsGlass() const {
        return current >= 0 && resizable && layouts[current].root.number("glass", 0) != 0;
    }
    int titleHeight() const {
        return current < 0 ? 0 : layouts[shown].root.number("titleheight", 24);
    }

    QString layoutId() const { return current < 0 ? QString() : layouts[current].root.id(); }

    // The layout for windows too narrow for the usual one, such as on a phone
    bool isNarrow() const { return shown != current; }

    // The chosen page. A page that only the other arrangement has is kept in
    // mind, and the first one stands in for it.
    QString page() const {
        return tabs.isEmpty() || tabs.contains(activeTab) ? activeTab : tabs.first();
    }

    // Whether this layout or its narrow version has a button for the page
    bool hasTab(const QString &tab) const {
        const auto has = [&](const QVector<SkinElement> &items) {
            for (const auto &e : items)
                if (e.get("action").toUpper() == "TAB" && e.get("param").toLower() == tab) return true;
            return false;
        };
        if (tabs.contains(tab)) return true;
        if (current < 0) return false;
        const int slim = find(layouts[current].root.get("narrow"));
        if (slim < 0) return false;
        for (const auto &e : layouts[slim].children)
            if (has(groups.value(e.id()).children)) return true;
        return has(layouts[slim].children);
    }

    // Pages named "side:..." share a second pane with a selection of its own.
    bool pageShown(const QString &tab) const {
        return tab.isEmpty() || tab == (tab.startsWith("side:") ? activeSide : page());
    }
};
