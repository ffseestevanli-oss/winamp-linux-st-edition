# Changelog

All notable changes to Winamp for Linux are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Entries come from the published GitHub release notes and the commits between tags.
Release package text that only repeats the distro matrix is summarized, not copied in full.

## [Steventechno Edition, build 26] - 2026-12-27

### Added

- **Stream Ripper** on the Internet Radio page records a station. It saves the MP3 or AAC data exactly as the station sends it, so your equalizer and volume do not change the file. You get one file per song, tagged with the title, artist and genre from the station, or one long file with a song list (`.cue`). Recordings go to `Music/StreamRipper/<station>/<date>_<time>/`, or to a folder that you choose. A recording can stop by itself, continues after a lost connection, and leaves out songs that were cut off unless you keep them.
- Steventechno Retro Sober: the glossy buttons and Bento layout of Retro Party in greys, with the same choice of colors as Steventechno Sober.
- The library of classic skins has its pane on the left again: Local Media, Playlists, Devices and Internet Radio. Drag its edge to change the width. The **Library** button under it has the music folders and Rescan.
- Internet Radio: the most played stations, 32 genres and a search. The stations come from the free [Radio Browser](https://www.radio-browser.info) directory, which also lists SHOUTcast and Icecast stations. Party and Sober have it as the library's **Radio** tab. Stations keep their names in the playlist and in saved playlists.
- Devices, a preview of the phone sync: plug in an Android phone in File transfer mode, and the library compares its Music folder with the folders you tick. It shows what a sync would add, update, rename, delete and keep. **This build never writes to the phone**, and the Sync button is off. Songs that are only on the phone are kept unless you tick them, and a folder that is missing on the PC is left alone on the phone.
- Playlists: the `.m3u`, `.m3u8` and `.pls` files in the music folders and in the folder last used for a playlist.
- **Play all** in the library of classic skins plays the whole list, whatever is selected.

### Changed

- Steventechno Glossy Retro is now called Steventechno Retro Party. A saved choice of the old name still works. The Skins menu lists the four Steventechno skins first, and Winamp Default is called Winamp Classic.
- Steventechno Retro Party follows the layout of Winamp's Bento: a strip with the player, song details and playlist, and the library or visualization below. The equalizer moved from a tab to the song details panel. The playlist can grow to the height of the window, and the window can shrink to the strip.
- File, Play, Options, View and Help in Bento's title bar each open their own menu instead of the whole one. The size of Bento's playlist is remembered.
- The library's buttons are drawn from the classic skin (`genex.bmp`). For older skins without that picture they are drawn in the skin's colors.

### Fixed

- The windows of a classic skin share the player's taskbar entry. KDE used to list the equalizer and playlist separately.
- A web stream no longer shows the title of the song before it.
- Gear Lever and similar tools no longer offer to replace a test build with the last release, which is older. Only released AppImages say where updates are.
- An Internet Radio station clicked while another one plays now plays. It used to stay silent until you clicked again.
- Stations that allow one connection for each listener, and stations that answer with a link file, now play.
- Winamp shows when it is connecting to a station. When a station does not play, the title and the library say why: it is not answering, it is off the air, or it cannot be played.

## [Steventechno Edition, build 21] - 2026-12-24

This is now Winamp - Linux (Steventechno Edition). It is based on Winamp for Linux 1.5.2 by lord3nd3r.

### Added

- A welcome setup on the first start: choose a skin and, for Steventechno Sober, its color, then the library folders. Your music is read while you finish it. `winamp --welcome` shows it again.
- A **Skins** submenu in the right-click menu, with every installed skin. **Install skin...** adds a `.wsz`, `.wal` or a `.zip` that may hold several skins. `Alt+S` opens the Skins page of Preferences, which shows a preview of each skin.
- Classic skins show their own mouse cursors, still or animated: one each for the title bars, buttons, sliders, song title, playlist scrollbar and playlist corner. An area without its own cursor uses the skin's normal one.
- The logo at the left end of the classic title bar opens the menu, as in Winamp.
- Advanced Visualization Studio (AVS), Winamp's classic visualizer, with 34 of its presets and 100 new ones made for this edition. It fills the Visualizer tab of both Steventechno skins and opens in its own window or full screen from the menu. Add folders with your own `.avs` presets, or unpack those of a Winamp installer with `tools/get-winamp-avs.sh`.
- The media library lists tracks, artists, albums, genres and folders, with search. Shuffle all, or shuffle the chosen artist, album, genre or folder. The track count and all the buttons share one row at the bottom.
- The library is saved in `~/.cache/winamp/library.cache` and opens at once. Rescan reads only new and changed files. Shift+click Rescan reads every file again.
- The Albums tab shows cover art, from the songs' tags or a picture such as `cover.jpg` in the album folder. **Names** switches back to a list.
- The Artists and Genres tabs have a pane of album covers above the songs. It shows every album, or those of the chosen artist or genre. Click a cover to see only that album. Right-click the pane to change the cover size.
- File dialogs reopen in the last folder used, starting from Music. Media and playlists are remembered separately.
- Alt+L shows and hides the media library, as the menu already said.
- Two resizable single-window skins in the "DD Party" style, with rainbow edges and magenta accents. Steventechno Glossy Retro has solid panels and glossy title buttons. Steventechno Party has one frosted glass panel on top and flat, colorful buttons. Both hold library, playlist, equalizer, visualizer and cover art.
- Steventechno Sober, the Party layout in greys with a color you choose under Skins > Color. New users start with it, and existing settings keep their skin.
- Steventechno Party and Sober rearrange themselves in a window narrower than 900 pixels, such as on an upright phone. The playlist gets a tab, and buttons, lists and menus are bigger. Preferences and the other windows fit such a screen too.
- Frosted glass: skins can show the desktop blurred behind the window where the desktop offers it (KDE Plasma, GNOME 51, Hyprland, niri and COSMIC). **Options → Frosted glass** turns it off.
- Super+drag moves every attached panel together, whichever one you grab. Drag a panel by its titlebar to take it out.
- All windows of a classic skin come to the front together, whichever one you click.
- The library opens attached to the other panels, without a taskbar entry of its own.
- The player snaps to the edges of the screen. In classic skins the outer edge of all attached panels counts, and every other panel snaps too. Skins that can be resized, such as Steventechno Party, are dragged by the desktop itself, so its own edge snapping, tiling and maximizing work as with other windows.
- Resizing the library or playlist snaps its edges into line with the other panels.
- The library and video windows snap like the equalizer and playlist, and every panel snaps to every other one, not only to the main window. The arrangement and the library's size are kept for the next start, and the library reopens if it was open.
- Classic skins keep their layout while you use a modern skin such as Steventechno Party, also after a restart: which windows are open, their sizes and where they are. The player returns to its place in each kind of skin.
- Winamp's Bento and Big Bento skins, loaded from your own copy. `tools/get-winamp-bento.sh` unpacks them from a Winamp installer.
- Modern skins can resize, split panes, use tabs, nine-piece grids, gradients, bitmap fonts and their own TrueType fonts.

### Changed

- The player uses less power. With nothing playing it no longer wakes the processor at all, and one second after a pause or stop it lets the sound device rest. The spectrum, AVS and Milkdrop pause while their window is hidden or minimized, and only the parts of the player that move are drawn again. Music keeps more sound ready, so the processor wakes less often. The song title scrolls only while music plays.
- Preferences and all menus use the colors and font of the KDE color scheme. On other desktops they have a dark or light Winamp look. **Preferences → General Preferences** can force one of these.
- Preferences follows the page order of Winamp 5 on Windows, and its display shows the page name and the live spectrum.
- File Info, Jump to File, Play Location and the playlist generator use the same colors with a modern skin. With a classic skin they use the skin's own, from its `genex.bmp` or `pledit.txt`. Preferences and the menus can do so too, with **Same as the classic skin**.
- Opening a song from a file manager plays it in the Winamp that is already running. The playlist then shows that song's folder. **List → Back to my playlist** brings the earlier playlist back. Several files opened together play by themselves, and `--enqueue` still adds to the end.
- The window title and the taskbar show the song, as in "Artist - Title - Winamp SE".
- Adding a folder to the playlist reads tags on several threads and no longer freezes the window. Sorting by title no longer opens every file repeatedly.
- The AppImage bundles Qt 6.9 with its FFmpeg backend, so the equalizer, spectrum, Milkdrop, and balance work in it.
- The AppImage uses the desktop's own file dialog through the desktop portal.
- AVS is a 64-bit program and also runs on ARM processors. Presets draw the same on both. Many run faster than before.

### Fixed

- **Register File Types** no longer adds a second Winamp without an icon to the application menu. An entry left by an earlier build is repaired, or removed where it is not needed.
- The Z, X, C, V and B keys (previous, play, pause, stop, next) work while a song list has the focus, as it always does in the Steventechno skins. The list used to search for the letter instead.
- AVS: Blur no longer leaves a faint diagonal seam, Interferences reacts to the beat, presets always start the same way, and several memory errors that could crash the engine are gone.
- The media library wears older classic skins. Those have no library frame of their own (`gen.bmp`), so it is built from their playlist's frame and colors. Before, the library kept the default skin's look.
- Skin files are found whatever their upper and lower case, such as `Pledit.txt` or `Main.bmp`.
- A classic skin's playlist colors are no longer lost when the player restarts.
- About half of Winamp 5's AVS presets crashed the engine. Beats changed by a preset now reach its other effects.
- On KDE, the equalizer and playlist no longer disappear while the library or another program is active.
- The equalizer and playlist stay open for the next start after quitting from the main window or the tray.
- Attached panels keep their places when the group is dragged past the screen edge on KDE, and when the equalizer or playlist is shaded.
- Skipping past damaged songs no longer waits 8 seconds for each one.
- The media library draws its frame from the individual `gen.bmp` pieces instead of showing the raw sprite sheet, follows the selected skin, and has a working close button.

## [1.5.2] - 2026-12-22

### Added

- Optional [Now Playing 2.1](https://github.com/lord3nd3r/winamp-linux/releases/download/v1.5.2/now_playing.py) download for NUchat and HexChat. Use `/winamp preview` to see the current track privately or `/winamp` to share it.

### Fixed

- The Diablo II EQ button now opens and closes the panel and lights up when it is visible. Closing the standalone equalizer clears the player's EQ indicator.
- Classic equalizer sliders and the frequency graph now move up for a boost and down for a cut. Modern ON and AUTO tooltips show their current state.

## [1.5.1] - 2026-12-22

### Added

- Experimental Winamp 5 XML skins. Open **Preferences → Skins → Modern Skins** to select a `.wal` archive or a folder containing `skin.xml`. HeadAMP supports embedded panels, and Diablo II: Resurrected uses its own standalone playlist frame and buttons.
- Optional inline AVS for HeadAMP on Qt 6.8+ with the separately built x86 helper. The yellow star toggles the visualization. Click the display to cycle through presets.
- Queue songs from Jump to File (J) without interrupting playback. Songs play in the order you queue them.

### Fixed

- CUE tracks start at the selected index even during rapid switches and after Stop → Play. Resume restores the correct row without duplicating the album. Stop After Current respects track boundaries.
- MPRIS, terminal and Python controls use the selected track’s time range. Opening another file clears the previous CUE range.
- An unused preload player now releases its pending state on destruction so later gapless playback can load normally.
- Cancelling a crossfade resets the next song. A delayed fade can no longer stop a newly selected song. Classic meters clear on pause and stop.
- Meters and audio processing handle 8-bit and 32-bit integer PCM, including 24-bit FLAC decoded to 32-bit samples. The audio sink preserves sample order when the output device accepts partial writes.
- Failed playlist imports preserve the current list. Saves use atomic replacement. M3U and M3U8 files preserve CUE offsets in a `#WINAMP-CUE` comment that other players may ignore.
- Clearing a pending folder scan prevents stale additions. Command-line playback starts at the first newly added item and accepts stream URLs, playlists and cue sheets.

### Compatibility

- MAKI scripts are unsupported. The optional AVS helper is built separately from the release packages. The Qt 6.2 AppImage supports playback and skin layouts without the Qt 6.8 audio tap.

## [1.5.0] - 2026-12-06

### Added

- EasyMove (Options, Ctrl+E) drags the main, equalizer, and playlist windows from any spot that is not a control. The choice is saved.
- Crossfade in Preferences, off by default. When on, the outgoing track fades out and the preloaded next track fades in over 0–10 seconds (default 3). Next and Previous skip the fade. With crossfade off, gapless playback is unchanged.
- Cue sheets. Opening or dropping a `.cue`, or an audio file with a matching `.cue` beside it, adds one playlist row per track with the track performer and title. Playback starts at `INDEX 01` (mm:ss:ff at 75 frames per second) and advances or pauses at the next index. The time readout and seek bar are relative to that span. Sheets are read as UTF-8, or Latin-1 when the bytes are not UTF-8.
- Global hotkeys in Preferences, off until a binding is enabled. Play/pause, stop, next, previous, volume up, volume down, and show/hide. Wayland uses the XDG GlobalShortcuts portal. X11 uses key grabs when xcb and xcb-keysyms are present at build time. Without either, the page notes that MPRIS media keys still work. The player still builds when those libraries are missing.
- Play Audio CD, from the main menu and the playlist File and right-click menus. libcdio reads the table of contents and CD-Text when the disc has it. Each track is a playlist row. GStreamer plays `cdda://` on the default drive; other drives and the FFmpeg backend are read with libcdio-paranoia into the normal player, so the EQ, visualizer, and PCM tap still run. There is no MusicBrainz or CDDB lookup.
- Play DVD and Play Blu-ray. The main title opens in the video window and the main-window transport controls it, including chapter next and previous when the disc libraries report chapter times. An encrypted DVD asks for libdvdcss. A commercial Blu-ray asks for AACS keys. Those libraries and keys are not included.
- Disc support is optional (`-DENABLE_DISC=OFF`, or leave the libraries uninstalled). Missing libraries leave the menu items disabled, with a tooltip that names the library.
- Common video files (`.avi`, `.mkv`, `.mp4`, `.m4v`, `.webm`, `.mov`, `.mpg`, `.mpeg`, `.wmv`, `.ogv`) are in the open dialog and play in the video window. Advancing to an audio track closes that window. Audio, the equalizer, and the visualizer keep using the same player.
- The video window has a right-click menu: fullscreen (also double-click and Alt+Enter; Esc leaves fullscreen), 50/100/200 percent of the video size, keep aspect ratio, always on top, transport, and close. Always on top, aspect, and the last size are saved.
- The video window uses the skin's `video.bmp` (Winamp 5 classic layout), then the bundled default `video.bmp`, then the playlist frame from `pledit.bmp`. It has a title bar, borders, bottom buttons, a resize grip, and it docks with the other windows.

### Fixed

- Opening a large non-MP3 file no longer freezes the window. TagLib's MPEG reader is used only for `.mp3`, `.mp2`, and `.mpa`. Other audio uses a FileRef without a full frame scan. Video containers and unknown extensions skip TagLib and use the file name.
- Toggling always-on-top on the video window no longer blanks the picture. The flag is set on the native window, and the player reattaches the video widget after that change and after fullscreen, without restarting playback.

### Changed

- J jumps to a file in the playlist. Ctrl+J jumps to a time. That matches classic Winamp.
- README is a short classic-Winamp front page. Build steps are in docs/BUILDING.md, the distro matrix is in docs/CI.md, and component notes are in docs/ARCHITECTURE.md. CONTRIBUTING.md stays the contribution guide.

## [1.4.0] - 2026-11-23

### Added

- Ubuntu 26.10 (stonking) is in CI and the release matrix. Packages are `winamp-<version>-ubuntu-stonking.deb` and `.tar.gz`. That release ships libprojectm3 3.1.12, so the .deb depends on `libprojectm3` rather than `libprojectm2v5`.
- Fedora 45 is in CI and the release matrix. Packages are `winamp-<version>-fedora45.rpm` and `.tar.gz`, built in `fedora:45` against FFmpeg 9 (`libavutil.so.61`). The Fedora 44 package still needs `libavutil.so.60` and is not a substitute.
- Arch Linux is in CI and the release matrix. Packages are `winamp-<version>-arch.pkg.tar.zst` and `.tar.gz`. The dependency is Extra's `projectm` 3.1.12, not `libprojectm` 4.x. Playback, the PCM tap, and Milkdrop were tested on real Arch hardware.

### Fixed

- Quitting after a gapless track change no longer crashes on Qt 6.8+ when the PCM tap is enabled. The audio buffer output was destroyed after the player it still pointed at.
- Playlist total time is read with TagLib instead of QMediaPlayer, so the footer no longer stays at 0m 00s (alexeevdv).
- The last selected skin is saved and restored. A missing skin file falls back to the default skin. Fixes #12.
- The main-window title ticker draws characters the classic bitmap font cannot show (including Cyrillic) with a system font. ASCII titles stay on the bitmap font. Fixes #10.

## [1.3.1] - 2026-10-30

### Fixed

- On Qt 6.8 and newer, changing tracks or quitting while a file is still opening no longer cancels FFmpeg mid-open (that cancel crashed the player). The open's completion is delivered before the player is destroyed. The gapless playback tests run on that FFmpeg backend; they are not skipped.
- Dropping a file on the window, or playing a bookmark, no longer resumes the previous playlist's preloaded next track when the new file ends.
- Clicking a playlist row only moves the highlight. Next, Previous, and gapless follow the track that is actually playing.
- Previous is the same action from the main window, the Z key, the tray, the terminal UI, plugins, and MPRIS (shuffle and repeat wrap).
- A playlist snapped to the side of the main window keeps its vertical position instead of jumping to the title bar.
- Closing the shaded playlist turns the main window's playlist button off.
- A brief HTTP stall is not treated as a failed stream.
- Desktop shells that watch MPRIS see a new track id when the song changes.
- Starting the Python plugin host no longer freezes the window.

### Changed

- On native Wayland (`QT_QPA_PLATFORM=wayland`), the equalizer and playlist are not docked to the main window. Docking still works on X11 and on XWayland, which is what the player uses when that variable is unset.
- CI and the release workflow build Fedora 43 and Fedora 44 instead of Fedora 41 and Fedora 42. Ubuntu 22.04, Ubuntu 24.04, Ubuntu Resolute, Debian Bookworm, Debian Trixie, and openSUSE Tumbleweed are unchanged.
- projectM is located with pkg-config (`libprojectM`) so a moved library is not kept as a stale CMake path.

## [1.3.0] - 2026-10-25

Spectrum, the 10-band EQ, Milkdrop samples, and stereo balance require Qt 6.8 or newer (`QAudioBufferOutput`). On older Qt, including Qt 5 and Qt 6.2/6.4 (Ubuntu 22.04, Ubuntu 24.04, Debian Bookworm, and the 1.3.0 AppImage), audio still plays through the normal output and those four features are compiled out. Dragging the balance slider appends ` (NO TAP)`.

### Fixed

- Playlist drag-and-drop keeps the row order and the track list together.
- Gapless swap leaves playback, end-of-track, metadata, and video on the player that is actually active.
- Qt builds without the audio tap no longer present the spectrum, EQ, Milkdrop, and balance as if they were processing audio.
- Balance is applied on the PCM tap when the equalizer itself is off (Qt 6.8+).
- Settings are written on every quit path (window close, tray, MPRIS, and the terminal UI).
- A stream lookup that finishes after playback has moved on is ignored. Redirects to a disallowed host are still refused.
- The terminal UI is stopped before quit destroys the window.
- A folder scan is finished before the playlist window is destroyed.
- Restored playlist durations are probed one track at a time. A timed-out or superseded probe is ignored.
- The equalizer center detent (slider 32) is 0 dB, so Flat is actually flat. Saved slider positions are left where they were.
- MPRIS volume 0–1 maps onto the player’s 0–255 scale. `OpenUri` accepts a local file or `http`/`https`. `Previous` follows the same shuffle and repeat wrap as `Next`.
- Milkdrop is fed the right number of samples per channel. A short write to the audio sink is retried until the buffer is accepted.

### Added

- PLS playlists enqueue every `FileN=` entry. Remote M3U and PLS playlists enqueue every entry, and relative paths resolve against the playlist. Only an explicit `http`, `https`, `icy`, or `ftp` scheme is remote.
- A crashed Python plugin host restarts after 500 ms, 1 s, 2 s, 4 s, then 8 s, and stops after five crashes. A host that stays up for 30 seconds resets that count. The host is a separate process with the user’s privileges. It is not an OS sandbox.
- `.wsz`, `.zip`, and `.wal` skins are read in-process with zlib. Nested folders are kept. The cache under `~/.cache/winamp/skins/` is rebuilt when the archive’s size, mtime, or SHA-256 changes. The `unzip` program is not required.
- MP3 File Info writes ID3v2.3 and an ID3v1 tag. TagLib 1.12 and newer use the current save API; 1.11 still passes version 3. ID3v1 text outside Latin-1 is mapped and truncated (title, artist, and album 30 bytes, comment 28) instead of dropping the field. A year above 9999 is omitted. A track outside 1–255 is stored as 0 on v1.
- `Winamp-1.3.0-x86_64.AppImage` and `.zsync`, built on Ubuntu 22.04 (glibc 2.35). It bundles Qt 6.2, GStreamer, TagLib, and projectM. OpenGL and `python3` stay on the host. This Qt is older than 6.8, so the AppImage is a no-tap build.

### Changed

- The classic repeat button, the `R` key, and the modern repeat control cycle off, then repeat all, then repeat one, then off.
- CI installs libavutil (`libavutil-dev` on Debian/Ubuntu, `libavutil-free-devel` on Fedora, `libavutil-devel` on openSUSE) and builds `HAVE_AVUTIL`. A Qt 5 job configures with `-DCMAKE_DISABLE_FIND_PACKAGE_Qt6=ON`, builds, and runs the tests.
- Wayland window positioning and classic-skin fixes landed on master between v1.2.2 and this release, along with the README donate badges.
- Published packages: Ubuntu 22.04 and 24.04, Debian Bookworm and Trixie, Fedora 42, and openSUSE Tumbleweed (`.deb` / `.rpm` / `.tar.gz`), plus the AppImage. Fedora 41 and Ubuntu Resolute did not upload packages because `playback_test` crashed in `testGaplessSwapFollowsActivePlayer` on those images.

## [1.2.2] - 2026-07-22

### Added

- Terminal mode (`--tui` / `--cli`).

### Changed

- The README install layout documents the themed app icon.
- Published packages for Ubuntu 22.04, 24.04, and Resolute, Debian Bookworm and Trixie, Fedora 41 and 42, and openSUSE Tumbleweed (`.deb`, `.rpm`, and `.tar.gz`).

## [1.2.1] - 2026-07-21

### Fixed

- The app icon shows up in XFCE and other strict icon-theme menus.
- Internet radio streams that played with no audio.

### Changed

- Published the same distro package set as v1.2.2.

## [1.2.0] - 2026-07-21

### Fixed

- Preferences settings now persist.

### Changed

- Published the same distro package set as v1.2.2.

## [1.1.1] - 2026-07-18

### Fixed

- Window snapping.

### Changed

- Published the same distro package set as v1.2.2.

## [1.1.0] - 2026-07-18

### Added

- Full ID3 read/write for the Winamp 2.x File Info dialog.

### Fixed

- TagLib 1.11 support, and openSUSE CI dependencies.

### Changed

- Published the same distro package set as v1.2.2.

## [1.0.0] - 2026-07-18

### Added

- Multi-distro GitHub release packages (the same Ubuntu, Debian, Fedora, and openSUSE set as v1.2.2).

### Fixed

- CI dependency installs for Ubuntu 22.04, Debian Bookworm, and openSUSE.

## [0.5.0-beta2] - 2026-07-18

The GitHub release body for this tag is empty. The items below are the commits between v0.5.0-beta1 and v0.5.0-beta2.

### Added

- Out-of-process Python plugin host, and a plugin manager in Preferences (enable, disable, configure, add, remove).
- Icecast DJ streaming plugin with multi-mount and metadata support.
- Playlist integration tests, Qt Test, and the CONTRIBUTING, plugin-development, and configuration guides.
- Packaging and release workflow, including an Ubuntu Resolute container build.

### Changed

- The player was split out of the monolith into `src/` (compat, EQ DSP, constants, dialogs, skins, playlist, equalizer, video, Milkdrop, media library, preferences, MPRIS).
- License is GPLv2.
- README and related docs were rebuilt. The product version string matches the tag.
- Equalizer, Preferences, and Video windows were decoupled from headers. Folder scanning runs on a background thread.
- GStreamer runtime dependencies for playback are documented.

### Fixed

- `QAudioBufferOutput` / `setAudioBufferOutput` version checks on older Qt 6, and missing Qt 5 includes.
- Stream URL persistence, the default skin when installed under `/usr`, inverted EQ slider direction, Linux stream playback fallback, and Qt 5 performance.
- Security, stability, and warning cleanups in the packaging pass (no further detail is in that commit subject).

### Removed

- Broken modern-skin support.
- Orphaned Windows-only files, `build_linux.sh`, and temporary Python extraction scripts.
- Private local tool instruction stores are no longer tracked.

## [0.5.0-beta1] - 2026-02-18

First beta. Pre-release. Packages: `.deb` (Debian / Ubuntu / Mint), `.rpm` (Fedora / RHEL / openSUSE), `.AppImage`, and `.tar.gz`.

### Added

- Classic Winamp UI with `.wsz` skin support.
- Audio playback via Qt 6 Multimedia.
- 10-band equalizer with presets.
- Playlist editor and media library.
- Milkdrop visualizations via projectM.
- MPRIS2 (media keys), system tray, and drag-and-drop file loading.
- English, German, and Spanish.

### Known limitations

- Modern/XML skins (Wasabi/Bento) are not supported.
- Some plugins are not ported.
- A Windows build was planned via CI and is not part of this release.

[Steventechno Edition, build 26]: https://github.com/ffseestevanli-oss/winamp-linux-st-edition/compare/build-21...build-26
[Steventechno Edition, build 21]: https://github.com/ffseestevanli-oss/winamp-linux-st-edition/releases/tag/build-21
[1.5.2]: https://github.com/lord3nd3r/winamp-linux/compare/v1.5.1...v1.5.2
[1.5.1]: https://github.com/lord3nd3r/winamp-linux/compare/v1.5.0...v1.5.1
[1.5.0]: https://github.com/lord3nd3r/winamp-linux/compare/v1.4.0...v1.5.0
[1.4.0]: https://github.com/lord3nd3r/winamp-linux/compare/v1.3.1...v1.4.0
[1.3.1]: https://github.com/lord3nd3r/winamp-linux/compare/v1.3.0...v1.3.1
[1.3.0]: https://github.com/lord3nd3r/winamp-linux/compare/v1.2.2...v1.3.0
[1.2.2]: https://github.com/lord3nd3r/winamp-linux/compare/v1.2.1...v1.2.2
[1.2.1]: https://github.com/lord3nd3r/winamp-linux/compare/v1.2.0...v1.2.1
[1.2.0]: https://github.com/lord3nd3r/winamp-linux/compare/v1.1.1...v1.2.0
[1.1.1]: https://github.com/lord3nd3r/winamp-linux/compare/v1.1.0...v1.1.1
[1.1.0]: https://github.com/lord3nd3r/winamp-linux/compare/v1.0.0...v1.1.0
[1.0.0]: https://github.com/lord3nd3r/winamp-linux/compare/v0.5.0-beta2...v1.0.0
[0.5.0-beta2]: https://github.com/lord3nd3r/winamp-linux/compare/v0.5.0-beta1...v0.5.0-beta2
[0.5.0-beta1]: https://github.com/lord3nd3r/winamp-linux/releases/tag/v0.5.0-beta1
