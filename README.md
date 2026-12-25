<p align="center">
  <img src="docs/images/winamp-banner.svg" alt="Winamp for Linux — green LCD, spectrum bars, lightning bolt" width="100%">
</p>

<p align="center">
  <a href="https://github.com/ffseestevanli-oss/winamp-linux-st-edition/releases/latest"><img src="https://img.shields.io/github/v/release/ffseestevanli-oss/winamp-linux-st-edition?style=flat-square&color=39ff14&labelColor=14171b&label=release" alt="Release"></a>
  <a href="LICENSE.md"><img src="https://img.shields.io/badge/license-GPL--2.0-39ff14?style=flat-square&labelColor=14171b" alt="GPL-2.0"></a>
  <img src="https://img.shields.io/badge/platform-Linux-39ff14?style=flat-square&labelColor=14171b&logo=linux&logoColor=39ff14" alt="Linux">
</p>

<p align="center"><strong>It really whips the llama's ass... on Linux.</strong></p>

<p align="center">
  <strong>Winamp - Linux (Steventechno Edition)</strong><br>
  Built by Steventechno with <a href="https://claude.com/claude-code">Claude</a>, on top of <a href="https://github.com/lord3nd3r/winamp-linux">Winamp for Linux</a> by lord3nd3r.
</p>

<p align="center">
  A native Linux player with classic Winamp skins, experimental Winamp 5 layouts, a 10-band EQ and a playlist editor.<br>
  <a href="https://github.com/ffseestevanli-oss/winamp-linux-st-edition/releases/latest">Latest release (build 21)</a>
  ·
  <a href="#-download--install">Download</a>
  ·
  <a href="#-keyboard">Keys</a>
  ·
  <a href="CHANGELOG.md">Changelog</a>
</p>

<p align="center">
  <img src="docs/images/steventechno-party.png" alt="Steventechno Party: a frosted glass player with cover art, spectrum, media library and playlist" width="100%"><br>
  <sub>The Steventechno Party skin on KDE Plasma (Wayland)</sub>
</p>

## ⚡ Now playing

**Build 21** is the first release of the Steventechno Edition, based on version 1.5.2 of the original port. See [the changelog](CHANGELOG.md) for everything that is new.

Drop files, load a `.wsz`, and hit play. Qt 6 (Qt 5 still builds) talks to GStreamer or FFmpeg. The next song is preloaded so the gap stays short. On Qt 6.8+ the spectrum, EQ, Milkdrop, and balance ride a PCM tap. The AppImage bundles a Qt that has it. Older Qt still plays; those four stay dark and the balance readout says ` (NO TAP)`.

## 🎉 What this edition adds

- **Three new skins.** Steventechno Party has a frosted glass panel and colorful buttons, as in the picture above. Steventechno Sober, which new users start with, is the same layout in greys with a color you choose. Steventechno Glossy Retro has solid panels and glossy title buttons. Each holds the library, playlist, equalizer and visualizer in one window.
- **A faster media library.** Browse by track, artist, album, genre or folder, with search and album covers. It opens at once, and a rescan reads only new and changed files.
- **Shuffle buttons.** Shuffle everything, or only the chosen artist, album, genre or folder.
- **AVS.** Winamp's Advanced Visualization Studio, with 34 of its own presets and 100 new ones.
- **Winamp's Bento and Big Bento skins,** loaded from your own copy of Winamp.
- **A working EQ, balance and visualizer in the AppImage,** which bundles a newer Qt.
- **A layout for narrow screens** in Party and Sober, and less power use on every device.

The frosted glass needs a desktop that can blur behind windows, such as KDE Plasma. Elsewhere the skins draw solid panels.

## 🎧 Features

- **Skins.** Classic bitmaps from a folder or `.wsz` / `.zip`, plus experimental Winamp 5 XML layouts from folders or `.wal` archives. The skin you pick is remembered. A missing file falls back to the built-in default.
- **Playlist.** `.m3u`, `.m3u8`, `.pls`, and `.cue`. A cue sheet becomes one row per track. A matching `.cue` next to an audio file is used the same way. Footer time is the sum of local lengths from TagLib.
- **Queue.** In Jump to File, select a song and click **Queue** to play it after the current song. Multiple selections play in the order you queue them. Clearing the playlist also clears the queue.
- **Saving CUE tracks.** M3U and M3U8 exports include a `#WINAMP-CUE` comment with the track boundaries and title. Winamp Linux restores those boundaries when reopening the playlist. Players that ignore the comment may play the entire album for each entry.
- **Discs.** Play Audio CD, Play DVD, and Play Blu-ray, when the matching libraries were found at build time. An audio CD becomes one playlist row per track (CD-Text when the disc has it) and plays through the normal player. DVD and Blu-ray open the main title in the video window. Encrypted discs need libdvdcss or AACS keys already on the system. The player does not include decryption software or keys. Without the libraries the menu items stay disabled.
- **Ticker.** Bitmap font for ASCII. A title the bitmap cannot draw (Cyrillic, for example) scrolls in a small system font.
- **EQ.** 10 bands plus preamp (George Yohng’s EQ10) when the PCM tap is on.
- **Shuffle / repeat.** Repeat cycles off → all → one. Previous follows the same wrap as Next.
- **Streams.** HTTP(S) with redirect and timeout limits.
- **MPRIS2.** Media keys on Qt 6 with D-Bus. Preferences can also bind system-wide shortcuts (off until you set one): the Wayland global-shortcuts portal, or X11 key grabs when xcb is available.
- **Plugins.** Python, out of process. Not a sandbox.
- **Desktop.** Tray, bookmarks, recent files, English / German / Spanish packs. Video files open in a skinned video window with a right-click menu (fullscreen, size, aspect, always on top).
- **Windows.** Every panel snaps to the others and attached panels move together, also with Super+drag, on X11 and XWayland. Native Wayland does not let the app place them.

### 📚 Media library in the classic skin

<p align="center">
  <img src="docs/images/steventechno-classic-library.png" alt="Classic Winamp player, equalizer and playlist with the media library attached, showing album covers and the songs of the chosen album" width="100%"><br>
  <sub>The new media library, attached to the classic player on KDE Plasma</sub>
</p>

The library now has a proper classic frame and takes its colors from the skin. In version 1.5.2 the window showed the skin's raw picture sheet around a plain folder list:

<p align="center">
  <img src="docs/images/library-before.png" alt="The media library in version 1.5.2, with letters, numbers and blue lines from the skin's picture sheet around a folder list" width="275"><br>
  <sub>Before, in version 1.5.2</sub>
</p>

## 📻 Download & install

The Steventechno Edition is one AppImage file for 64-bit PCs (x86_64) with Ubuntu 24.04 or another distribution of that age or newer (glibc 2.39):

**[Download build 21](https://github.com/ffseestevanli-oss/winamp-linux-st-edition/releases/download/build-21/Winamp-Steventechno-Edition-build21-x86_64.AppImage)**

```sh
chmod +x Winamp-Steventechno-Edition-build21-x86_64.AppImage
./Winamp-Steventechno-Edition-build21-x86_64.AppImage
```

It brings its own Qt 6.9 and codecs. If FUSE is missing, start it with `APPIMAGE_EXTRACT_AND_RUN=1` in front. For other systems, [build it from source](docs/BUILDING.md).

### The original port

These packages are [version 1.5.2](https://github.com/lord3nd3r/winamp-linux/releases/tag/v1.5.2) by lord3nd3r, without the changes of this edition. Each distro package uses that system’s Qt.

| Distro | Package | Install |
|--------|---------|---------|
| Ubuntu 22.04 | [deb](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-ubuntu-22.04.deb) | `sudo apt install ./winamp-1.5.2-ubuntu-22.04.deb` |
| Ubuntu 24.04 | [deb](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-ubuntu-24.04.deb) | `sudo apt install ./winamp-1.5.2-ubuntu-24.04.deb` |
| Ubuntu Resolute | [deb](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-ubuntu-resolute.deb) | `sudo apt install ./winamp-1.5.2-ubuntu-resolute.deb` |
| Ubuntu 26.10 | [deb](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-ubuntu-stonking.deb) | `sudo apt install ./winamp-1.5.2-ubuntu-stonking.deb` |
| Debian Bookworm | [deb](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-debian-bookworm.deb) | `sudo apt install ./winamp-1.5.2-debian-bookworm.deb` |
| Debian Trixie | [deb](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-debian-trixie.deb) | `sudo apt install ./winamp-1.5.2-debian-trixie.deb` |
| Fedora 43 | [rpm](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-fedora-43.rpm) | `sudo dnf install ./winamp-1.5.2-fedora-43.rpm` |
| Fedora 44 | [rpm](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-fedora-44.rpm) | `sudo dnf install ./winamp-1.5.2-fedora-44.rpm` |
| Fedora 45 | [rpm](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-fedora45.rpm) | `sudo dnf install ./winamp-1.5.2-fedora45.rpm` |
| openSUSE Tumbleweed | [rpm](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-opensuse-tumbleweed.rpm) | `sudo zypper install ./winamp-1.5.2-opensuse-tumbleweed.rpm` |
| Arch Linux | [pkg](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/winamp-1.5.2-arch.pkg.tar.zst) | `sudo pacman -U winamp-1.5.2-arch.pkg.tar.zst` |
| AppImage | [AppImage](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/Winamp-1.5.2-x86_64.AppImage) | `chmod +x Winamp-1.5.2-x86_64.AppImage && ./Winamp-1.5.2-x86_64.AppImage` |

Matching `.tar.gz` files (and the AppImage `.zsync`) sit on the same release. No FUSE: `APPIMAGE_EXTRACT_AND_RUN=1 ./Winamp-1.5.2-x86_64.AppImage`.

Arch needs Extra’s **`projectm` 3.1.12**, which the package depends on. Do not swap in `libprojectm` 4.x.

## Now Playing for IRC

[Download now_playing.py 2.1](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/now_playing.py) to share the current track and playback progress. The script reads Winamp over MPRIS on Linux. Load it in your IRC client and keep Winamp running in the same desktop session.

- **NUchat** — Choose **Scripts → Load Script** and select `now_playing.py`. For automatic loading, copy it to `~/.config/NUchat/scripts/`.
- **HexChat** — Enable the Python 3 plugin, copy the file to `~/.config/hexchat/addons/` and restart HexChat.

Use `/winamp preview` to check the result privately. Use `/winamp` to send it to the current channel or query. `/np list` shows detected players.

[Source, license and more commands](https://github.com/lord3nd3r/irc-now-playing/tree/43454964ca2f45ee76c734a0303751b2a9d9b061)

## 🦙 Skins

<p align="center">
  <img src="winamp.png" alt="Classic Winamp main window, equalizer and playlist" width="720">
</p>

Preferences saves the archive or folder you chose and loads it next time. Classic `.wsz` packs from [skins.webamp.org](https://skins.webamp.org/) are the usual source. The player reads them in-process (no `unzip` program). If that file is gone, you get the built-in default.

For Winamp 5 skins, place a `.wal` archive or a folder containing `skin.xml` in `~/.winamp/skins/`. Right-click the player and pick it under **Skins**, or use **Install skin...** there to add a `.wal`, `.wsz` or `.zip`. **Winamp Default** switches back.

<p align="center">
  <img src="docs/images/winamp-modern-diablo.png" alt="Winamp for Linux 1.5.1 playing Emberfall with the Diablo II: Resurrected skin, spectrum, equalizer and matching playlist" width="860"><br>
  <sub>Winamp 5 XML skin · Diablo II: Resurrected by <a href="https://winamp.spacecatsamba.com/">sambaneko</a> · Skin available separately</sub>
</p>

The XML renderer supports main layouts, groups, bitmap controls, text, spectrum bars and common playback and EQ actions. MAKI scripts do not run. Scripted animations, custom fonts and some controls may differ from Windows. Skins with built-in EQ and playlist panels hide their standalone counterparts. Use **Alt+G** and **Alt+E** to toggle the panels. Scroll the embedded playlist with the mouse wheel. Diablo II: Resurrected uses its own standalone playlist frame. The player remembers its size separately from the classic playlist. Switching back restores the classic windows.

### First start

A new user first sees a short setup: pick a skin and its color, then the library folders. Close it early and Winamp opens in Steventechno Sober. `winamp --welcome` shows the setup again and keeps your skin unless you choose another.

### Bento

Three skins ship with the player. The first two are in the "DD Party" style with rainbow edges and magenta accents. **Steventechno Glossy Retro** has solid panels and glossy title buttons. **Steventechno Party** has one frosted glass panel on top and flat, colorful buttons. **Steventechno Sober** is the same layout in greys with one color, which you choose under **Skins > Color**: Steventechno Blue, 12 more colors, their pastel versions, rainbow, pastel rainbow or a custom one. Each is one resizable window with the library, playlist, equalizer, visualizer and cover art. New users start with Sober. Pick one under **Skins** in the right-click menu, or in Preferences (`Alt+S`). Drag the gap between the library and the playlist to resize them. Below 900 pixels wide, Party and Sober switch to a layout for phones, where the playlist is a tab. `Alt+L` shows the library, `Alt+G` the equalizer and `Alt+E` hides or shows the playlist. `tools/make_bento_skin.py` redraws their artwork.

The frosted glass shows the desktop blurred behind the window, and the desktop has to do the blurring:

| Desktop | Frosted glass |
| --- | --- |
| KDE Plasma, X11 or Wayland | Yes, with **System Settings → Desktop Effects → Blur** on |
| GNOME 51 and newer, Hyprland, niri 26.04, COSMIC (Wayland) | Yes, through `ext-background-effect-v1` |
| Anything else | No. The skin draws solid panels instead |

**Options → Frosted glass** in the main menu turns it off. Building with Wayland blur needs `wayland-client`, `wayland-scanner` and Qt 6.9 or newer (`libwayland-dev` on Debian and Ubuntu, `wayland-devel` on Fedora).

Winamp's own **Bento** and **Big Bento** work too, but belong to Winamp and are not included. Copy them from any Winamp 5.5+ installer:

```bash
tools/get-winamp-bento.sh winamp-installer.exe
```

Keep both folders side by side, because Bento uses files from Big Bento. The player does not run their MAKI scripts; `src/bento_rules.h` does the parts that place and switch the panels. Color themes, the Video and Browser tabs, song ratings and the web buttons are left out.

## 🌀 AVS

Winamp's Advanced Visualization Studio is back, with the 34 presets that come with its source code and 100 new ones made for this edition. Both Steventechno skins show it on their Visualizer tab, and **Winamp windows → AVS visualization** opens it in a window of its own with any skin. HeadAMP shows it in its small display: the yellow star turns it on and off, and a click goes to the next preset.

The preset changes every 30 seconds in random order. Right-click the picture to change that, to pick a preset, or to set the detail. Double-click for full screen. In the AVS window, Space picks a random preset, `Y` and `U` step back and forward, `R` turns random order on and off, `L` stays on one preset, and Esc closes it.

**Presets... → Add folder** adds your own `.avs` files, such as a `Plugins/avs` folder from Windows. Presets in `~/.winamp/avs` are found without asking. Winamp 5 came with over a hundred more. Their authors keep the rights, so they are not included, but you can take them from your own installer:

```bash
tools/get-winamp-avs.sh winamp-installer.exe
```

The engine is [vis_avs](https://github.com/grandchild/vis_avs), the maintained version of the source that Nullsoft released, with the fixes in `packaging/avs/vis_avs.patch`. It runs as a separate program, and a preset that crashes it is skipped. Presets that write text or need a closed plug-in (`.ape`) draw only in part. AVS needs Qt 6.8+ and a 64-bit processor: ARM, or x86 with SSE4.1. [Building](docs/BUILDING.md) explains how to add it to your own build.

## 📊 Milkdrop

Visualization is projectM (`libprojectM` 3.x). Samples need the Qt 6.8 PCM tap, so the AppImage opens the window without live audio. Presets are loaded from `../share/projectM/presets` next to the binary, then `/usr/local` and `/usr`. On real Arch hardware, playback, the spectrum, the EQ, and Milkdrop all ran with Qt 6 and projectM 3.1.12.

## 🔧 Quick build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build
./build/winamp
```

Qt 6 is preferred. Qt 5: `-DCMAKE_DISABLE_FIND_PACKAGE_Qt6=ON`. Packages, tests, and the distro matrix are in [docs/BUILDING.md](docs/BUILDING.md) and [docs/CI.md](docs/CI.md).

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
| `Ctrl+P` `Alt+3` | Preferences, file info |
| Playlist `Enter` `Del` | Play selection, remove |
| `Ctrl+Del` | Crop to selection |
| `Ctrl+Shift+1/2/3` | Sort by title, filename, path |

Terminal UI: `winamp --tui`. Keys for that mode are in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md#terminal-mode---tui).

## 📚 More

| | |
|--|--|
| [CHANGELOG.md](CHANGELOG.md) | What changed |
| [CONFIGURATION.md](CONFIGURATION.md) | `winamp.conf` and paths |
| [docs/BUILDING.md](docs/BUILDING.md) | Dependencies, Qt 5 / Qt 6, packages, tests |
| [docs/CI.md](docs/CI.md) | CI and the release distro matrix |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Components, CLI, terminal UI, limits |
| [CONTRIBUTING.md](CONTRIBUTING.md) | How to send a change |
| [PLUGIN_DEVELOPMENT.md](PLUGIN_DEVELOPMENT.md) | Python plugin API |

Plugins live in `~/.config/winamp/plugins/*.py`. Settings live in `~/.config/winamp/winamp.conf`.

<p align="center">
  <a href="https://3nd3r.net/cashapp"><img src="https://img.shields.io/badge/Donate-Cash%20App-00d632?style=flat-square&logo=cashapp&logoColor=white&labelColor=14171b" alt="Cash App"></a>
  <a href="https://3nd3r.net/venmo"><img src="https://img.shields.io/badge/Donate-Venmo-008cff?style=flat-square&logo=venmo&logoColor=white&labelColor=14171b" alt="Venmo"></a>
  <a href="https://3nd3r.net/btc"><img src="https://img.shields.io/badge/Donate-BTC-f7931a?style=flat-square&logo=bitcoin&logoColor=white&labelColor=14171b" alt="BTC"></a>
</p>

## License

[GNU GPL v2.0](LICENSE.md).

Winamp and the llama line are trademarks of their owners. This is an independent Linux player in that style. It is not affiliated with or endorsed by Winamp or Llama Group.

EQ10 is George Yohng’s algorithm. Milkdrop visuals go through projectM. AVS is Copyright 2005 Nullsoft, Inc., under a BSD license. The UI toolkit is Qt.
