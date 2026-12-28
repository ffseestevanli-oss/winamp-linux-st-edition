<p align="center">
  <img src="docs/images/winamp-banner.svg" alt="Winamp for Linux, Steventechno Edition: green LCD, spectrum bars, lightning bolt" width="100%">
</p>

<p align="center">
  <a href="https://github.com/ffseestevanli-oss/winamp-linux-st-edition/releases/latest"><img src="https://img.shields.io/github/v/release/ffseestevanli-oss/winamp-linux-st-edition?style=flat-square&color=39ff14&labelColor=14171b&label=release" alt="Release"></a>
  <a href="LICENSE.md"><img src="https://img.shields.io/badge/license-GPL--2.0-39ff14?style=flat-square&labelColor=14171b" alt="GPL-2.0"></a>
  <img src="https://img.shields.io/badge/platform-Linux-39ff14?style=flat-square&labelColor=14171b&logo=linux&logoColor=39ff14" alt="Linux">
</p>

<h1 align="center">Winamp - Linux (Steventechno Edition)</h1>

<p align="center"><strong>It really whips the llama's ass... on Linux.</strong></p>

<p align="center">
  A native Linux music player in the style of Winamp, with new skins, a fast media library, AVS and a close fit with KDE Plasma.<br>
  <a href="#-download">Download</a>
  ·
  <a href="#-skins">Skins</a>
  ·
  <a href="#-kde-plasma">KDE Plasma</a>
  ·
  <a href="#-keyboard">Keys</a>
  ·
  <a href="CHANGELOG.md">Changelog</a>
</p>

<p align="center">
  <img src="docs/images/steventechno-retro-party.png" alt="Steventechno Retro Party: the player, song details and playlist in a strip on top, with Internet Radio and the Stream Ripper below" width="100%"><br>
  <sub>Internet Radio and the Stream Ripper in the Steventechno Retro Party skin on KDE Plasma</sub>
</p>

## 🎉 What this edition adds

- **[Four new skins](#-skins)**, each with the library, playlist, equalizer and visualizer in one window.
- **[A setup on the first start](#-first-start)** for your skin, its color and your music folders.
- **[Better support for KDE Plasma](#-kde-plasma)**, from frosted glass to your color scheme.
- **[A rebuilt media library](#-media-library)** with album covers, search and shuffle buttons.
- **[Internet Radio](#-media-library)** with a Stream Ripper that records stations.
- **[AVS](#-avs)**, Winamp's classic visualizer, with 134 presets.
- **A working equalizer, balance, spectrum and Milkdrop in the AppImage**, which brings its own newer Qt.
- **Less power use.** The player rests while nothing plays, and its visualizers pause while you can't see them.

[The changelog](CHANGELOG.md) has the full list.

## 📻 Download

**[Download build 26](https://github.com/ffseestevanli-oss/winamp-linux-st-edition/releases/download/build-26/Winamp-Steventechno-Edition-build26-x86_64.AppImage)** (AppImage). It runs on 64-bit PCs (x86_64) with Ubuntu 24.04 or another distribution of that age or newer (glibc 2.39).

```sh
chmod +x Winamp-Steventechno-Edition-build26-x86_64.AppImage
./Winamp-Steventechno-Edition-build26-x86_64.AppImage
```

It brings its own Qt 6.9 and codecs. If FUSE is missing, start it with `APPIMAGE_EXTRACT_AND_RUN=1` in front. To open music from your file manager, click **Register File Types** in Preferences. For other systems, [build it from source](#-build-from-source).

## 🧙 First start

<p align="center">
  <img src="docs/images/steventechno-welcome.png" alt="The welcome setup with Steventechno Sober in purple selected, its color choices, and Steventechno Party, Steventechno Retro Party, Steventechno Retro Sober and Winamp Classic below" width="640">
</p>

A short setup greets new users. Choose a skin and, for the two Sober skins, a color. Then add your music folders, and the library reads them while you finish. If you close it early, Winamp opens in Steventechno Sober. `winamp --welcome` shows the setup again and keeps your skin unless you choose another.

## 🎨 Skins

| Steventechno Party | Steventechno Sober |
| :---: | :---: |
| <img src="docs/images/steventechno-party.png" alt="Steventechno Party: dark glass with rainbow edges and flat colorful buttons"> | <img src="skins/Steventechno-Sober/screenshot.png" alt="Steventechno Sober: dark grey with blue accents"> |
| **Steventechno Retro Party** | **Steventechno Retro Sober** |
| <img src="skins/Steventechno-Retro-Party/screenshot.png" alt="Steventechno Retro Party: glossy magenta and rainbow buttons, laid out like Bento"> | <img src="docs/images/steventechno-retro-sober.png" alt="Steventechno Retro Sober: glossy grey buttons with blue accents, laid out like Bento"> |

- **Steventechno Party** has a frosted glass panel, rainbow edges and flat, colorful buttons.
- **Steventechno Sober** is the same layout in calm greys with one color. New users start with it.
- **Steventechno Retro Party** has solid panels and glossy buttons, in the layout of Winamp's Bento: player, song details and playlist in a strip on top, the library below. The small button in the song details switches to the equalizer or the spectrum, the arrow in the playlist makes it as tall as the window, and the one at the bottom hides everything but the strip.
- **Steventechno Retro Sober** is Retro Party in greys with one color.

For the two Sober skins, **Skins > Color** offers Steventechno Blue, 12 more colors, their pastel versions, two rainbows and a color of your own.

<p align="center">
  <img src="docs/images/steventechno-skin-colors.png" alt="The Skins menu in Steventechno Retro Sober, with the four Steventechno skins and the list of colors" width="640">
</p>

Each one is a single window that you can resize. Party and Sober also have a layout for windows narrower than 900 pixels, where the playlist is a tab. Right-click the player to change skins under **Skins**, or press `Alt+S` for previews.

### Classic and Winamp 5 skins

The classic Winamp look is built in, and other skins load too. Use **Skins > Install skin...** in the right-click menu:

- **Classic skins** (`.wsz` or `.zip`), such as those from [skins.webamp.org](https://skins.webamp.org/), with their own mouse cursors.
- **Winamp 5 skins** (`.wal`). Their layouts load, but their MAKI scripts do not run, so some controls and animations are missing.
- **Winamp's own Bento and Big Bento.** They belong to Winamp and are not included. Copy them from your own Winamp 5.5 or newer installer with the script in this repository:

  ```bash
  tools/get-winamp-bento.sh winamp-installer.exe
  ```

## 🖥 KDE Plasma

This edition is made and used on KDE Plasma, and much of the work went into fitting in there:

- **Frosted glass.** Party and Sober blur the desktop behind them, on X11 and Wayland. Turn on **System Settings → Desktop Effects → Blur**.
- **Your colors.** Preferences and the menus follow your KDE color scheme and font.
- **Your file dialog.** The AppImage opens files with the desktop's own dialog and remembers the last folder.
- **Dolphin.** A song you open plays in the Winamp that is already running, and the playlist shows its folder.
- **Windows that stay together.** Classic windows come to the front together and move as a group with Super+drag. The equalizer and playlist no longer disappear while another program is active.
- **Edge snapping and tiling.** Plasma can snap, tile and maximize the resizable skins like any other window.
- **Media keys** and the media controls in the panel, through MPRIS.

Other desktops work too. GNOME 51 or newer, Hyprland, niri 26.04 and COSMIC can also show the frosted glass on Wayland. Elsewhere the skins draw solid panels. **Options → Frosted glass** turns it off.

## 📚 Media library

<p align="center">
  <img src="docs/images/steventechno-classic-library.png" alt="Classic Winamp player, equalizer and playlist with the media library attached, showing Internet Radio stations and the Stream Ripper" width="100%"><br>
  <sub>The library in the classic skin, attached to the player on KDE Plasma</sub>
</p>

- **Browse** by track, artist, album, genre or folder, with search and album covers.
- **Shuffle** everything, or only the chosen artist, album, genre or folder.
- **Fast.** The library is saved, so it opens at once. **Rescan** reads only new and changed files.
- **Android phone preview.** Compares the music on a phone with your folders and shows what a sync would change. It does not change the phone yet.
- **Internet Radio.** The most played stations, by genre or by name, from the free [Radio Browser](https://www.radio-browser.info) directory. It also lists SHOUTcast stations. Winamp contacts it only when you open that page.
- **Stream Ripper.** Records a station from the Internet Radio page: its own MP3 or AAC data, one tagged file per song or one long file with a song list.
- **Fixed in classic skins.** The window has a proper frame and takes its colors from the skin. Before, it showed the skin's raw picture sheet around a plain folder list:

<p align="center">
  <img src="docs/images/library-before.png" alt="The old media library, with letters, numbers and blue lines from the skin's picture sheet around a folder list" width="275"><br>
  <sub>Before the fix</sub>
</p>

`Alt+L` shows and hides the library.

## 🌀 AVS

Winamp's Advanced Visualization Studio is back, with the 34 presets from its source code and 100 new ones made for this edition. The Steventechno skins show it on their **Visualizer** tab. **Winamp windows → AVS visualization** opens it in its own window with any skin.

Right-click the picture to choose a preset, and double-click it for full screen. **Presets... → Add folder** adds your own `.avs` files. Winamp 5 came with many more presets, which another script takes from your own installer:

```bash
tools/get-winamp-avs.sh winamp-installer.exe
```

The engine is [vis_avs](https://github.com/grandchild/vis_avs) with our fixes. Presets that write text or need a closed plug-in (`.ape`) draw only in part.

## 🎧 Everything else it does

- **Sound.** A 10-band equalizer with preamp, balance, gapless playback and an optional crossfade.
- **Playlists.** `.m3u`, `.m3u8`, `.pls` and `.cue`. A cue sheet becomes one row per track.
- **Queue.** Press `J` to jump to a song, or queue it after the current one.
- **Streams and discs.** Internet radio over HTTP(S), audio CDs, DVDs and Blu-rays. Encrypted discs need libdvdcss or AACS keys that you already have.
- **Video** in a skinned window, with full screen.
- **Milkdrop**, through projectM.
- **Shortcuts.** Optional system-wide keys, set in Preferences.
- **Desktop.** A tray icon, bookmarks, recent files, and English, German and Spanish.
- **Plugins** in Python. They run in a separate process, but not in a sandbox.
- **Terminal mode** with `winamp --tui`. Its keys are in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md#terminal-mode---tui).

## ⌨ Keyboard

| Key | Action |
|-----|--------|
| `Z` `X` `C` `V` `B` | Previous, play, pause, stop, next |
| `Space` | Play / pause |
| `←` `→` | Seek ±5 s |
| `↑` `↓` `+` `−` | Volume |
| `S` `R` | Shuffle, repeat cycle |
| `L` / `Ctrl+L` | Open file / play location |
| `J` / `Ctrl+J` | Jump to file / jump to time |
| `Ctrl+E` | EasyMove (drag a window from any non-control) |
| Preferences → Global Hotkeys | System-wide play/pause, stop, next, previous, volume, show/hide. Off until a binding is turned on |
| `Ctrl+D` `Ctrl+W` `Ctrl+T` | Double size, shade, always on top |
| `Alt+L` `Alt+G` `Alt+E` | Library, equalizer, playlist |
| `Alt+S` | Choose a skin |
| `Ctrl+P` `Alt+3` | Preferences, file info |
| Playlist `Enter` `Del` | Play selection, remove |
| `Ctrl+Del` | Crop to selection |
| `Ctrl+Shift+1/2/3` | Sort by title, filename, path |

## 🔧 Build from source

```bash
git clone https://github.com/ffseestevanli-oss/winamp-linux-st-edition
cd winamp-linux-st-edition
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build
./build/winamp
```

Use Qt 6.8 or newer, but not 6.8.3, which cannot play MP3s with cover art. With an older Qt the player works without the equalizer, balance, spectrum, AVS and live Milkdrop. AVS is a separate build step. [docs/BUILDING.md](docs/BUILDING.md) has the dependencies and details.

## 📖 More

| | |
|--|--|
| [CHANGELOG.md](CHANGELOG.md) | What changed |
| [CONFIGURATION.md](CONFIGURATION.md) | `winamp.conf` and paths |
| [docs/BUILDING.md](docs/BUILDING.md) | Dependencies, packages, tests |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Components, command line, terminal mode, limits |
| [PLUGIN_DEVELOPMENT.md](PLUGIN_DEVELOPMENT.md) | Python plugin API |
| [CONTRIBUTING.md](CONTRIBUTING.md) | How to send a change |

Settings live in `~/.config/winamp/winamp.conf`, and plugins in `~/.config/winamp/plugins/*.py`.

## 🙏 Credits and license

Built by Steventechno with [Claude](https://claude.com/claude-code), on top of [Winamp for Linux](https://github.com/lord3nd3r/winamp-linux) 1.5.2 by lord3nd3r. The original project has its own releases and ways to support its author.

[GNU GPL v2.0](LICENSE.md). The equalizer uses George Yohng’s EQ10 algorithm. Milkdrop visuals go through projectM. AVS is Copyright 2005 Nullsoft, Inc., under a BSD license. The UI toolkit is Qt.

Winamp and the llama line are trademarks of their owners. This is an independent Linux player in that style. It is not affiliated with or endorsed by Winamp or Llama Group.
