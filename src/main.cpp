#include <QApplication>
#include <QWidget>
#include <QPainter>
#include <cstdio>  // freopen/stderr for --tui log redirection
#include <QMediaPlayer>
#include <QMediaMetaData>
#include <QAudioOutput>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QAudioBufferOutput>
#endif
#include <QAudioBuffer>
#include <QAudioSink>
#include <QAudioDevice>
#include <QMediaDevices>
#endif
#include <QVideoWidget>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QVideoSink>
#endif
#include <QFileDialog>
#include <QMouseEvent>
#include <QTimer>
#include <QRandomGenerator>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QIODevice>
#include <QListWidget>
#include <QVBoxLayout>
#include <QPixmap>
#include <QImage>
#include <QIcon>
#include <QFile>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QSettings>
#include <QDir>
#include <QMenu>
#include <QAction>
#include <QCloseEvent>
#include <algorithm>
#include <random>
#include <cmath>
#include <cstring>
#include <memory>
#include <QInputDialog>
#include <QTabWidget>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QDebug>
#include <QFileInfo>
#include <QDateTime>
#include <QProcess>
#include <QDesktopServices>
#include <QMessageBox>
#include <QSet>
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QKeyEvent>
#include <QTreeView>
#include <QFileSystemModel>
#include <QStandardPaths>
#include <type_traits>
#include <QSystemTrayIcon>
#include <QToolTip>
#include <QSplashScreen>
#include <QStandardPaths>
#include <QScreen>
#include <QScrollBar>
#include <QComboBox>
#include <QCheckBox>
#include <QSpinBox>
#include <QGroupBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QStackedWidget>
#include <QHeaderView>
#include <QSlider>
#include <QTextEdit>
#include <QSizeGrip>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <QStyle>

// Qt5/Qt6 compatibility layer
#include "desktop_entry.h"
#include "compat.h"

// D-Bus for MPRIS2 media player interface (Linux desktop integration)
#if defined(QT_DBUS_LIB) && QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusInterface>
#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QDBusMetaType>
#endif

// projectM — Milkdrop-compatible visualization engine
#include <libprojectM/projectM.hpp>

// EQ10 DSP engine (10-band graphic equalizer)
#include "eq_dsp.h"

// Skin helpers, playlist colors, archive extraction
#include "constants.h"

// Global skin playlist colors (loaded when skin changes)
SkinPlaylistColors g_plColors;

// ============================================================
// Bookmark Manager — store/retrieve bookmarked files and URLs
// ============================================================
#include "bookmark_manager.h"

// ============================================================
// Recent Files Manager — track recently played files
// ============================================================
#include "recent_files.h"

// ============================================================
// Jump to File Dialog — search within playlist (J; Ctrl+J is jump to time)
// ============================================================

// ====================================================================
// File Info Dialog — Display/edit ID3 tags (Alt+3, matches FileInfo.cpp)
// ====================================================================

// Winamp visualization colors (24 entries from draw.cpp ppal2[])
// Can be overridden by viscolor.txt in skin directory
QColor visColors[24] = {
    QColor(0, 0, 0),         // 0: background
    QColor(24, 33, 41),      // 1: grey dots
    QColor(239, 49, 16),     // 2: spectrum top (brightest)
    QColor(206, 41, 16),     // 3
    QColor(214, 90, 0),      // 4
    QColor(214, 102, 0),     // 5
    QColor(214, 115, 0),     // 6
    QColor(198, 123, 8),     // 7
    QColor(222, 165, 24),    // 8
    QColor(214, 181, 33),    // 9
    QColor(189, 222, 41),    // 10
    QColor(148, 222, 33),    // 11
    QColor(41, 206, 16),     // 12
    QColor(50, 190, 16),     // 13
    QColor(57, 181, 16),     // 14
    QColor(49, 156, 8),      // 15
    QColor(41, 148, 0),      // 16
    QColor(24, 132, 8),      // 17: spectrum bottom (dimmest)
    QColor(255, 255, 255),   // 18: oscilloscope brightest
    QColor(214, 214, 222),   // 19
    QColor(181, 189, 189),   // 20
    QColor(160, 170, 175),   // 21
    QColor(148, 156, 165),   // 22
    QColor(150, 150, 150),   // 23: analyzer peak dot
};

// ============================================================
// Simple Translation System for Language Pack Support
// ============================================================
#include "translator.h"

// Convenience macro
#define TR(key, def) Translator::instance().tr(key, def)

// Forward declarations
class WinampWindow;
class VideoWindow;
class MilkdropWindow;
class MediaLibraryWindow;



// About Dialog — Demoscene-style animated credits (faithful to Windows original)

// Play Location Dialog
#include "dialogs.h"

// Preferences Dialog — Tree-based layout matching Windows Winamp (Options.cpp)
#include "preferences.h"


#include "winamp_bitmaps.h"

#include "modern_skin.h"

// Detect modern skin (now in constants.h: isModernSkinDir)

bool g_isModernSkin = false;
ModernSkinEngine *g_modernSkin = nullptr;
bool g_snapWindowsEnabled = true;
int g_snapDistance = 25;

// Custom list widget for dragging tracks to file manager

// Playlist Window
#include "playlist.h"

// Equalizer Window
#include "equalizer.h"

// Playlist Window Constructor

// Equalizer Window Constructor


// ============================================================
// VideoWindow — Video playback window with skin support
// ============================================================
#include "video.h"

// ============================================================
// MilkdropWindow — projectM-powered Milkdrop visualization
// ============================================================
#include "milkdrop.h"

// ============================================================================
// MPRIS2 D-Bus Adaptor — Linux desktop media player integration
// Implements org.mpris.MediaPlayer2 and org.mpris.MediaPlayer2.Player
// This enables media keys (play/pause/next/prev), KDE Connect, panel widgets, etc.
// Matches what Windows Winamp does with its global hotkeys + remote control features
// ============================================================================
#if defined(QT_DBUS_LIB) && QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)


#include "mpris2_adaptors.h"

#endif // QT_DBUS_LIB && Qt6

// ============================================================
// MediaLibraryWindow — Media Library browser with gen.bmp skin
// ============================================================
#include "media_library.h"

// Main Winamp Window
#include "winamp_window.h"

// MPRIS2 out-of-line method implementations (need full WinampWindow definition)
#if defined(QT_DBUS_LIB) && QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void Mpris2PlayerAdaptor::Next() {
    WinampWindow *w = qobject_cast<WinampWindow*>(parent());
    if (w) {
        PlaylistWindow *pl = w->getPlaylistWindow();
        if (pl) w->playNext();
    }
}
void Mpris2PlayerAdaptor::Previous() {
    WinampWindow *w = qobject_cast<WinampWindow*>(parent());
    if (w && w->getPlaylistWindow())
        w->playPrevious();
}
double Mpris2PlayerAdaptor::volume() const {
    WinampWindow *w = qobject_cast<WinampWindow*>(parent());
    if (w)
        return w->getPluginVolume() / 255.0;
    return m_audioOutput ? m_audioOutput->volume() : 0.0;
}
void Mpris2PlayerAdaptor::setVolume(double v) {
    const double clamped = qBound(0.0, v, 1.0);
    WinampWindow *w = qobject_cast<WinampWindow*>(parent());
    if (w) {
        // The 0-255 value is what the slider and the EQ/balance tap apply.
        // Writing only QAudioOutput is overwritten on the next applyVolume(),
        // and is ignored entirely while that tap has the device muted.
        w->setPluginVolume(qRound(clamped * 255.0));
        emitPropertyChanged(QStringLiteral("Volume"), volume());
        return;
    }
    if (m_audioOutput)
        m_audioOutput->setVolume(clamped);
}
void Mpris2PlayerAdaptor::OpenUri(const QString &uri) {
    WinampWindow *w = qobject_cast<WinampWindow*>(parent());
    if (!w || uri.isEmpty())
        return;
    const QUrl url = QUrl::fromUserInput(uri.trimmed());
    if (url.isLocalFile()) {
        w->playTrack(url.toLocalFile());
        return;
    }
    const QString scheme = url.scheme().toLower();
    if (scheme == QLatin1String("http") || scheme == QLatin1String("https"))
        w->playUrl(url.toString());
}
#endif

#include "python_plugin.h"
#include "tui.h"
#include <QLoggingCategory>
#include <taglib/tdebuglistener.h>
#ifdef HAVE_AVUTIL
extern "C" {
#include <libavutil/log.h>
}
#endif

int main(int argc, char *argv[]) {
    // Terminal (CLI/TUI) mode: the QPA platform must be selected before the
    // QApplication is constructed, so scan argv in a tiny pre-pass here. Under
    // the offscreen platform the whole engine runs headless (no display server
    // needed); the WinampTui front-end becomes the entire user interface.
    bool tuiMode = false;
    for (int i = 1; i < argc; i++) {
        QString a = QString::fromLocal8Bit(argv[i]);
        if (a == "--help" || a == "-h") {
            std::fprintf(stdout,
                "Winamp %s for Linux (Steventechno Edition)\n"
                "\n"
                "Usage: winamp [options] [files or directories...]\n"
                "\n"
                "Options:\n"
                "  -h, --help       Show this help and exit\n"
                "  --version        Show the version and exit\n"
                "  --cli, --tui     Terminal interface (no window)\n"
                "  --enqueue        Add files without starting playback\n"
                "  --play           Start playback when files are given (the default)\n"
                "  --pause          Pause shortly after startup\n"
                "  --stop           Stop shortly after startup\n"
                "  --welcome        Show the welcome setup again (quit Winamp first)\n",
                kWinampVersion);
            return 0;
        }
        if (a == "--version") {
            std::fprintf(stdout, "Winamp %s (Steventechno Edition, build %s)\n", kWinampVersion, kEditionBuild);
            return 0;
        }
        if (a == "--tui" || a == "--cli") { tuiMode = true; break; }
    }
    if (tuiMode && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    // Wayland forbids clients positioning their own windows: dragging works natively
    // (waSystemMove), but EQ/playlist docking and snapping cannot. Default to XWayland
    // for the full experience; QT_QPA_PLATFORM=wayland opts into native.
    if (!tuiMode && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")
        && !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", "xcb");
    }
    // The AppImage carries its own Qt, which cannot load the host's KDE or GNOME
    // theme plugin and would drop to Qt's plain file dialog. The bundled portal
    // theme asks the desktop for its own dialog instead, and still falls back to
    // Qt's when no portal is running.
    if (!tuiMode && !qEnvironmentVariableIsEmpty("APPIMAGE"))
        qputenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
    // Qt's streams otherwise keep only about 17 ms of sound ready, and wake the
    // processor hundreds of times a second to refill it. 60 ms halves that and
    // still answers the volume and the equalizer at once.
    if (qEnvironmentVariableIsEmpty("PULSE_LATENCY_MSEC"))
        qputenv("PULSE_LATENCY_MSEC", "60");
    if (tuiMode) {
        // The terminal is the UI in --tui mode, so keep it clean: send the
        // multimedia backend / Qt / plugin diagnostics (all stderr) to a log
        // file instead of letting them scribble over the rendered frame.
        QString logDir = QDir::homePath() + "/.cache/winamp";
        QDir().mkpath(logDir);
        if (!freopen((logDir + "/winamp-tui.log").toLocal8Bit().constData(), "w", stderr)) {
            // Non-fatal: fall back to a quiet Qt logging filter at least.
            qputenv("QT_LOGGING_RULES", "*=false");
        }
    }

    // Quiet FFmpeg's per-file chatter ("Input #0 ...", "Estimating duration ...") while
    // keeping errors. QT_LOGGING_RULES in the environment still overrides the Qt part.
    QLoggingCategory::setFilterRules("qt.multimedia.ffmpeg*.debug=false\n"
                                     "qt.multimedia.ffmpeg*.info=false");
#ifdef HAVE_AVUTIL
    av_log_set_level(AV_LOG_ERROR);
#endif
    // TagLib warns on every slightly malformed MP3 header; nothing actionable for users.
    struct QuietTagLib : TagLib::DebugListener { void printMessage(const TagLib::String &) override {} };
    static QuietTagLib quietTagLib;
    TagLib::setDebugListener(&quietTagLib);

    QApplication app(argc, argv);
    app.setApplicationName("Winamp");
    app.setApplicationVersion(QString::fromUtf8(kWinampVersion));
    app.setOrganizationName("Nullsoft");
    app.setDesktopFileName("winamp");

    // Files opened while Winamp runs belong in that window. The terminal
    // interface is always a player of its own.
    const OpenRequest request = OpenRequest::fromArguments(app.arguments().mid(1));
    SingleInstance instance;
    if (!tuiMode && instance.handOver(request))
        return 0;

    // Load the Winamp icon from the source resource directory
    QString appDir = QCoreApplication::applicationDirPath();
    QIcon appIcon;
    QStringList iconCandidates = {
        appDir + "/../../assets/WinampIcon.ico",
        appDir + "/../assets/WinampIcon.ico",
        appDir + "/WinampIcon.ico"
    };
    for (const QString &root : winampDataRoots(appDir)) {
        iconCandidates << (root + "/resource/WinampIcon.ico");
    }
    for (const QString &iconPath : iconCandidates) {
        if (QFile::exists(iconPath)) {
            appIcon = QIcon(iconPath);
            break;
        }
    }
    if (appIcon.isNull()) {
        appIcon = createFallbackAppIcon();
    }
    app.setWindowIcon(appIcon);
    if (!tuiMode) DesktopEntry::repair();

    // Load bitmaps — try saved skin, then project skins/default, then resource dir
    QSettings settings(configPath(), QSettings::IniFormat);
    QString skinPath = settings.value("skin").toString();
    const bool firstStart = isFirstStart(settings);
    if (firstStart) skinPath = kDefaultSkin;
    const bool welcome = !tuiMode && (firstStart || app.arguments().contains("--welcome"));
    const QString loadPath = resolveSkinForLoad(skinPath);
    if (loadPath.isEmpty())
        skinPath.clear();

    // Load language pack
    QString langCode = settings.value("language", "en").toString();
    Translator::instance().loadLanguage(langCode);

    // Build a list of candidate paths
    QStringList candidates;
    if (!loadPath.isEmpty()) candidates << loadPath;
    candidates << winampSkinAndResourcePaths(appDir);

    // Check if saved skin is a modern (XML) skin — still load classic as fallback
    bool savedIsModern = !loadPath.isEmpty() && isModernSkinDir(loadPath);

    bool loaded = false;
    for (const QString &path : candidates) {
        QDir d(path);
        // Skip modern skin paths when loading classic bitmaps
        if (isModernSkinDir(d.absolutePath())) continue;
        if (d.exists() && WinampBitmaps::instance().loadAll(d.absolutePath())) {
            qDebug() << "Successfully loaded authentic Winamp bitmaps from:" << d.absolutePath();
            loaded = true;
            break;
        }
    }

    // If no classic skin loaded yet and saved skin was modern, load default classic as fallback
    if (!loaded) {
        QStringList fallbackClassic = winampSkinAndResourcePaths(appDir);
        for (const QString &path : fallbackClassic) {
            QDir d(path);
            if (d.exists() && WinampBitmaps::instance().loadAll(d.absolutePath())) {
                loaded = true;
                break;
            }
        }
    }

    // Also try loading any missing bitmaps from all other candidate paths
    if (loaded) {
        for (const QString &path : candidates) {
            QDir d(path);
            if (d.exists()) {
                WinampBitmaps::instance().loadMissing(d.absolutePath());
            }
        }
    }

    if (!loaded) {
        qWarning() << "Could not load Winamp skin bitmaps from any candidate path.";
        // Continue anyway — fallback rendering will be used
    }

    // Splash screen (matches Windows SPLASH.cpp)
    QPixmap splashPix;
    QSplashScreen *splash = nullptr;
    // Look for SPLASH.BMP in the loaded skin or fallback paths
    QStringList splashCandidates = candidates;
    splashCandidates << appDir + "/../Src/resources" << appDir + "/../../Src/resources";
    for (const QString &root : winampDataRoots(appDir)) {
        splashCandidates << (root + "/resource");
    }
    for (const QString &path : splashCandidates) {
        QString splashFile = QDir(path).filePath("SPLASH.BMP");
        if (QFile::exists(splashFile)) {
            splashPix.load(splashFile);
            break;
        }
        // Try lowercase
        splashFile = QDir(path).filePath("splash.bmp");
        if (QFile::exists(splashFile)) {
            splashPix.load(splashFile);
            break;
        }
    }
    bool showSplashScreen = settings.value("showSplashScreen", true).toBool();
    if (showSplashScreen && !welcome && !splashPix.isNull() && !tuiMode) {
        splash = new QSplashScreen(splashPix);
        splash->show();
        app.processEvents();
    }

    g_plColors = parsePleditTxt(WinampBitmaps::instance().basePath);
    SkinCursors::instance().load(WinampBitmaps::instance().basePath);
    WinampWindow w;
    // Out-of-process Python host: construction itself should not throw, but
    // keep a narrow guard so a future change cannot take down startup.
    std::unique_ptr<PythonPluginManager> pyManager;
    try {
        pyManager = std::make_unique<PythonPluginManager>(&w);
    } catch (const std::exception &e) {
        qWarning() << "[Python Plugins] Host manager init failed:" << e.what();
        qWarning() << "[Python Plugins] Continuing without plugin support.";
    }

    // If saved skin is modern, trigger modern skin loading
    if (savedIsModern) {
        w.onSkinChanged(skinPath);
    } else {
        w.setActiveSkinPath(skinPath);
    }
    
    if (welcome) w.runWelcome();
    w.openFiles(request);
    instance.setHandler([&w](const OpenRequest &later) { w.openFromOtherInstance(later); });

    if (splash) {
        QTimer::singleShot(1500, splash, [splash]() {
            splash->close();
            splash->deleteLater();
        });
    }

    // Terminal mode: drive the hidden engine from the terminal instead of
    // showing the GUI window. WinampTui owns the raw-terminal lifetime and
    // restores it on destruction (normal exit) or on quit ('q'/Ctrl-C).
    if (tuiMode) {
        WinampTui tui(&w);
        tui.start();
        return app.exec();
    }

    w.showPlayer();
    return app.exec();
}

