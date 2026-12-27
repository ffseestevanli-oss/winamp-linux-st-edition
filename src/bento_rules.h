#pragma once

#include <QFont>
#include <QFontMetrics>
#include "skin_element.h"

// Winamp's Bento and Big Bento leave much of their layout to MAKI scripts:
// which page is shown, where the menu and the song details go, and what the
// collapse and enlarge buttons do. The player does not run MAKI, so this file
// does the same work for the two skins, one element at a time.
struct BentoState {
    bool tallPlaylist = false;   // playlist reaches down beside the library
    bool collapsed = false;      // only the top strip is shown
    int collapsedHeight = 0;
    int playlistWidth = 0;
    int playerX = 0, playerWidth = 0, playerShift = 0;
};

namespace BentoRules {

inline bool applies(const QMap<QString, SkinGroup> &groups) {
    return groups.contains("sui.content") && groups.contains("bento.tabbutton");
}

inline const SkinElement *child(const QMap<QString, SkinGroup> &groups, const QString &group, const QString &id) {
    const auto it = groups.constFind(group);
    if (it == groups.constEnd()) return nullptr;
    for (const auto &e : it->children)
        if (e.id() == id) return &e;
    return nullptr;
}

// Changes one element in place. Returns false when it should not be shown.
// `owner` is the <Bento:...> tag being expanded, if any.
template<class Lookup>
bool adapt(SkinElement &e, const SkinElement *owner, const QMap<QString, SkinGroup> &groups,
           BentoState &state, const Lookup &bitmap) {
    const QString id = e.id();
    const auto set = [&e](const char *key, const QString &value) { e.attributes.insert(QLatin1String(key), value); };
    const auto show = [&](const QString &tab) { set("visible", "1"); set("tab", tab); };

    // Pages and buttons for features this player does not have.
    static const QStringList absent = {
        "switch.pl", "switch.video", "switch.browser", "wdh.pl", "wdh.video", "wdh.browser",
        "window.background.maximize", "player.titlebar.button.restore", "gopro.menu", "menu.text.pro",
        "main.vis.mirror", "player.display.beatvis", "info.component.vis", "info.component.config",
        "info.component.plsidecar", "infocomp.visbuttons", "infocomp.background.footer.over",
        "sendto", "search", "search.icon", "search.icon.bg",
        "nowplaying", "nowplaying.icon", "nowplaying.icon.bg", "vis.random", "vis.random.active",
        "vis.rnd", "vis.rnd.active", "scrossfade", "etum"
    };
    if (absent.contains(id) || e.get("alpha") == "0") return false;
    const QString action = e.get("action").toUpper();
    if (action.startsWith("VIS_") || action.startsWith("VID_")) return false;

    // ---- Tabs above the library ----
    if (owner && owner->id().startsWith("switch.")) {
        const QString page = owner->id().mid(7);
        if (id == "bento.tabbutton.mousetrap") {
            set("action", "TAB");
            set("param", page);
            return true;
        }
        if (id.contains(".hover")) return false;
        if (id.contains(".normal")) set("offtab", page);
        else show(page);
        if (e.tag == "text") set("text", owner->get("tabtext"));
        return true;
    }
    if (id == "switch.vis") {
        // Moves up into the place of the Video tab.
        if (const auto *video = child(groups, "sui.content", "switch.video")) set("x", video->get("x"));
        return true;
    }
    if (id == "wdh.ml") show("ml");
    if (id == "wdh.vis") show("vis");

    // ---- Song details, equalizer and visualization beside the player ----
    if (id == "info.component.cover") show("side:info");
    if (id == "info.component.eq") show("side:eq");
    if (id == "info.component.vis.full") show("side:vis");
    if (id == "comp.menu") set("action", "SIDE_MENU");
    if (id == "info.component.infodisplay") {
        const auto *cover = child(groups, "info.component.holder", "info.component.cover");
        const int x = cover ? cover->number("x") + cover->number("w") + 6 : 94;
        show("side:info");
        set("x", QString::number(x));
        set("w", QString::number(-x - 4));
    }
    if (id.startsWith("infodisplay.line.")) {
        static const QStringList lines = {"title", "artist", "album", "genre", "year"};
        const int row = lines.indexOf(id.mid(17));
        if (row < 0) return false;
        set("visible", "1");
        set("y", QString::number(row * e.number("h", 15)));
        return true;
    }
    if (owner && owner->id().startsWith("infodisplay.line.")) {
        const QString display = "song" + owner->id().mid(17);
        if (id == "label") {
            set("text", owner->get("label"));
            set("needs", display);
        } else if (id == "text") {
            QFont font;
            font.setPixelSize(qMax(1, qMin(e.number("fontsize", 12), e.number("h", 12))));
            font.setBold(true);
            const int x = QFontMetrics(font).horizontalAdvance(owner->get("label")) + 5;
            set("display", display);
            set("x", QString::number(x));
            set("w", QString::number(-x));
        } else return false;
        return true;
    }

    // ---- Equalizer ----
    if (action == "EQ_BAND" && e.get("param") == "preamp") set("action", "EQ_PREAMP");
    if (id == "eq_p12" || id == "eq_0" || id == "eq_m12") {
        set("action", "EQ_ALL");
        set("param", id == "eq_p12" ? "63" : id == "eq_0" ? "31" : "0");
    }
    if (id == "crossfade") set("action", "CROSSFADE");
    if (id == "crossfadeactive") {
        e.tag = "togglebutton";
        set("visible", "1");
        set("action", "CROSSFADE");
        set("activeimage", e.get("image"));
        set("image", QString());
    }
    if (id == "crossfadedecrease") set("action", "CROSSFADE_LESS");
    if (id == "crossfadeincrease") set("action", "CROSSFADE_MORE");
    if (id == "cfdisplay") set("display", "crossfade");

    // ---- Player ----
    if (id == "mute") set("action", "MUTE");
    if (id == "bolt") {
        set("action", "VIS");
        set("x", QString::number(e.number("x") + state.playerShift));
    }
    if (id == "frequency") set("display", "songsamplerate");
    if (id == "bitrate") set("display", "bitrate");
    if (id == "player.volume.fill") set("progress", "volume");
    if (e.tag == "progressgrid") {
        e.tag = "grid";
        set("progress", "seek");
    }
    if (e.tag == "songticker") {
        e.tag = "text";
        set("display", "songname");
        // In the windowshade the title starts after the time.
        if (e.number("x") == 0) {
            set("x", "40");
            set("w", QString::number(e.number("w") - 40));
        }
    }
    if (id == "shuffle.active") set("action", "SHUFFLE");
    if (id == "repeat.active") set("action", "REPEAT");

    // ---- Title bar ----
    if (id == "player.titlebar.button.maximize") set("action", "MAXIMIZE");
    static const QStringList menus = {"file", "play", "options", "view", "help"};
    int menusWidth = 0;
    for (const QString &name : menus) {
        const int w = bitmap("window.titlebar.menu.text." + name).width();
        if (id == "menu.text." + name || id == "menu.layer." + name + ".normal" || id == name + ".menu") {
            set("x", QString::number(menusWidth));
            set("w", QString::number(w));
            if (e.tag == "menu") {
                set("action", "SYSMENU");
                set("param", name);
            }
            return true;
        }
        menusWidth += w;
    }
    if (id == "titlebar.grid.right") {
        const auto *menu = child(groups, "player.titlebar", "player.mainmenu");
        const int x = (menu ? menu->number("x") : 75) + menusWidth;
        set("x", QString::number(x));
        set("w", QString::number(-x));
    }

    // ---- Windowshade: volume, song and seek bar in one row ----
    if (id == "shade.button.restore") return false;
    if (id == "shade.button.maximize") set("action", "MAXIMIZE");
    if (id == "shade.volume" || id == "shade.seek") set("visible", "1");
    if (id == "shade.display") {
        const auto *volume = child(groups, "", "shade.volume");
        const int x = volume ? volume->number("x") + volume->number("w") + 4 : 232;
        set("visible", "1");
        set("x", QString::number(x));
        set("w", QString::number(-x - 148));
        set("relatw", "1");
    }

    // ---- Panes ----
    if (id == "playlist.dualwnd") {
        // The cover below the playlist starts closed in Winamp too.
        e.tag = "group";
        set("id", "player.component.playlist");
        return true;
    }
    if (id == "player.dualwnd") state.playlistWidth = e.number("width", 200);
    if (id == "player.playlist.small" || id == "player.playlist.enlarge") {
        if ((id == "player.playlist.small") != state.tallPlaylist) return false;
        set("action", "PL_SIZE");
    }
    if (id == "sui.content") {
        state.collapsedHeight = e.number("y") + 11;
        return !state.collapsed;
    }
    if (id == "sui.show" || id == "sui.hide") {
        if ((id == "sui.show") != state.collapsed) return false;
        set("action", "COLLAPSE");
    }
    return true;
}

} // namespace BentoRules
