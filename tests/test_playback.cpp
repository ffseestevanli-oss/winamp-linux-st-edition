#include <QScroller>
#include <QScrollBar>
#include <QHeaderView>
#include <QScopeGuard>
#include <QtTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QObject>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QScopedValueRollback>
#include <QTemporaryDir>
#include <QUrl>
#include <memory>

#include <QMenu>
#include <QAction>
#include "../src/desktop_entry.h"
#include "../src/constants.h"
#include "../src/winamp_window.h"
#include "../src/welcome.h"
#include <QRadioButton>
#include <QScrollArea>
#include <QToolButton>
#include "../src/video.h"
#include "../src/global_hotkeys.h"

bool g_isModernSkin = false;
ModernSkinEngine *g_modernSkin = nullptr;
SkinPlaylistColors g_plColors;
bool g_snapWindowsEnabled = true;
int g_snapDistance = 25;
QColor visColors[24];

#if defined(QT_DBUS_LIB) && QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void Mpris2PlayerAdaptor::Next() {
    WinampWindow *w = qobject_cast<WinampWindow *>(parent());
    if (w && w->getPlaylistWindow())
        w->playNext();
}
void Mpris2PlayerAdaptor::Previous() {
    WinampWindow *w = qobject_cast<WinampWindow *>(parent());
    if (w && w->getPlaylistWindow())
        w->playPrevious();
}
double Mpris2PlayerAdaptor::volume() const {
    WinampWindow *w = qobject_cast<WinampWindow *>(parent());
    if (w)
        return w->getPluginVolume() / 255.0;
    return m_audioOutput ? m_audioOutput->volume() : 0.0;
}
void Mpris2PlayerAdaptor::setVolume(double v) {
    const double clamped = qBound(0.0, v, 1.0);
    WinampWindow *w = qobject_cast<WinampWindow *>(parent());
    if (w) {
        w->setPluginVolume(qRound(clamped * 255.0));
        return;
    }
    if (m_audioOutput)
        m_audioOutput->setVolume(clamped);
}
void Mpris2PlayerAdaptor::OpenUri(const QString &uri) {
    WinampWindow *w = qobject_cast<WinampWindow *>(parent());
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

static void writeSilence(const QString &path, int seconds);

class TestPlayback : public QObject {
    Q_OBJECT

private slots:
    void testLibraryWearsOldSkins();
    // Every cursor file gets its own hotspot, which tells them apart.
    void classicSkinCursors() {
        const QString classic = QFINDTESTDATA("../skins/default");
        const QString party = QFINDTESTDATA("../skins/Steventechno-Party");
        QFile move(QFINDTESTDATA("../assets/MOVE.CUR"));
        QVERIFY(!classic.isEmpty() && !party.isEmpty() && move.open(QIODevice::ReadOnly));
        const QByteArray data = move.readAll();
        QTemporaryDir skin;
        const QStringList files = QDir(classic).entryList(QDir::Files);
        for (const QString &file : files)
            QVERIFY(QFile::copy(classic + "/" + file, skin.filePath(file)));
        const QStringList names = {"", "NORMAL", "TITLEBAR", "CLOSE", "MIN", "WINBUT", "MAINMENU", "SONGNAME",
            "VOLBAL", "POSBAR", "WSNORMAL", "MMENU", "WSPOSBAR", "EQNORMAL", "EQTITLE", "EQCLOSE", "EQSLID",
            "PNORMAL", "PTBAR", "PCLOSE", "PWINBUT", "PVSCROLL", "PWSNORM", "PSIZE"};
        for (int i = 1; i < names.size(); ++i) {
            QByteArray own = data;
            own[10] = char(i);
            QFile file(skin.filePath(names[i].toLower() + ".cur"));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(own);
        }

        WinampWindow w;
        w.onSkinChanged(skin.path());
        const auto at = [&names](QWidget *widget, int x, int y) {
            const QPointF pos(x, y);
            QMouseEvent event(QEvent::MouseMove, pos, widget->mapToGlobal(pos.toPoint()),
                              Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(widget, &event);
            return names.value(widget->cursor().hotSpot().x());
        };
        QCOMPARE(at(&w, 10, 7), "MAINMENU");
        QCOMPARE(at(&w, 100, 7), "TITLEBAR");
        QCOMPARE(at(&w, 248, 7), "MIN");
        QCOMPARE(at(&w, 258, 7), "WINBUT");
        QCOMPARE(at(&w, 268, 7), "CLOSE");
        QCOMPARE(at(&w, 150, 30), "SONGNAME");
        QCOMPARE(at(&w, 150, 63), "VOLBAL");
        QCOMPARE(at(&w, 200, 63), "VOLBAL");
        QCOMPARE(at(&w, 150, 77), "POSBAR");
        QCOMPARE(at(&w, 50, 95), "NORMAL");
        w.onToggleDoubleSize();
        QCOMPARE(at(&w, 300, 126), "VOLBAL");
        w.onToggleDoubleSize();
        w.onToggleShadeMode();
        QCOMPARE(at(&w, 10, 7), "MMENU");
        QCOMPARE(at(&w, 100, 7), "WSNORMAL");
        QCOMPARE(at(&w, 230, 7), "WSPOSBAR");
        QCOMPARE(at(&w, 268, 7), "CLOSE");
        w.onToggleShadeMode();

        QWidget *eq = w.eqWindow;
        QCOMPARE(at(eq, 100, 7), "EQTITLE");
        QCOMPARE(at(eq, 268, 7), "EQCLOSE");
        QCOMPARE(at(eq, 28, 60), "EQSLID");
        QCOMPARE(at(eq, 85, 60), "EQSLID");
        QCOMPARE(at(eq, 60, 60), "EQNORMAL");

        PlaylistWindow *list = w.playlistWindow;
        const int right = list->width(), bottom = list->height();
        QCOMPARE(at(list, 100, 7), "PTBAR");
        QCOMPARE(at(list, right - 7, 7), "PCLOSE");
        QCOMPARE(at(list, right - 16, 7), "PWINBUT");
        QCOMPARE(at(list, right - 12, 60), "PVSCROLL");
        QCOMPARE(at(list, 100, bottom - 20), "PNORMAL");
        QCOMPARE(at(list, right - 2, bottom - 2), "PSIZE");
        at(list, 100, bottom - 2);
        QCOMPARE(list->cursor().shape(), Qt::SizeVerCursor);
        QCOMPARE(names.value(list->findChild<QListWidget *>()->cursor().hotSpot().x()), "PNORMAL");
        list->toggleShadeMode();
        QCOMPARE(at(list, 100, 7), "PWSNORM");
        list->toggleShadeMode();

        // A skin without cursors, and a modern skin, go back to the desktop's.
        w.onSkinChanged(classic);
        QCOMPARE(w.cursor().shape(), Qt::ArrowCursor);
        at(list, right - 2, bottom - 2);
        QCOMPARE(list->cursor().shape(), Qt::SizeFDiagCursor);
        w.onSkinChanged(skin.path());
        QCOMPARE(at(&w, 100, 7), "TITLEBAR");
        w.onSkinChanged(party);
        QCOMPARE(w.cursor().shape(), Qt::ArrowCursor);
        w.onSkinChanged(classic);
    }

    void testLibraryShufflePlaysEachTrackOnce() {
        QTemporaryDir dir;
        QVector<LibraryTrack> songs;
        for (int i = 0; i < 40; ++i) {
            LibraryTrack song;
            song.path = dir.filePath(QString("%1.wav").arg(i, 2, 10, QChar('0')));
            writeSilence(song.path, 1);
            song.title = QString("Song %1").arg(i);
            song.artist = "Ann";
            song.lengthMs = 1000;
            songs.append(song);
        }
        WinampWindow w;
        w.shuffleOn = true;
        w.repeatOn = false;
        w.playlistWindow->addTrack("http://example.com/old.mp3");
        w.playLibraryTracks(songs, 0, true);
        QCOMPARE(w.playlistWindow->trackCount(), 40);
        QStringList inOrder;
        for (const auto &song : songs) inOrder << song.path;
        QVERIFY(w.playlistWindow->allTracks() != inOrder);
        QCOMPARE(w.playlistWindow->durationAt(0), qint64(1000));

        // The Shuffle light is on, but the list is already in random order.
        QStringList played{w.playlistWindow->trackAt(w.playlistWindow->playingTrackIndex())};
        for (int i = 1; i < 40; ++i) {
            w.playNext();
            played << w.playlistWindow->trackAt(w.playlistWindow->playingTrackIndex());
        }
        QCOMPARE(played, w.playlistWindow->allTracks());

        w.playLibraryTracks(songs, 3, false);
        QCOMPARE(w.playlistWindow->allTracks(), inOrder);
        QCOMPARE(w.playlistWindow->playingTrackIndex(), 3);
        QVERIFY(w.picksRandomTrack());
    }

    void testModernLayout() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QPixmap image(12, 10);
        image.fill(Qt::red);
        QVERIFY(image.save(dir.filePath("buttons.png")));
        QFile root(dir.filePath("SKIN.XML"));
        QVERIFY(root.open(QFile::WriteOnly));
        root.write(R"(<WinampAbstractionLayer><include file="parts.xml"/></WinampAbstractionLayer>)");
        root.close();
        QFile parts(dir.filePath("parts.xml"));
        QVERIFY(parts.open(QFile::WriteOnly));
        parts.write(R"(<elements><bitmap id="custom" file="buttons.png"/></elements>
            <Wasabi:StandardFrame:NoStatus/>
            <container id="main">
              <groupdef id="transport">
                <button action="PLAY" image="CUSTOM" x="3" y="5"/>
                <togglebutton id="Shuffle" image="custom" x="23" y="5"/>
                <slider action="VOLUME" x="1" y="20" w="100" h="12" thumb="custom"/>
              </groupdef>
              <groupdef id="LeftDrawer"><slider action="EQ_BAND" param="1" w="10" h="20"/></groupdef>
              <groupdef id="RightDrawer"><component param="guid:pl" w="36" h="42"/></groupdef>
              <layout id="normal" w="180" h="60">
                <group id="transport" x="20" y="10"/>
                <group id="LeftDrawer" x="8" y="30"/>
                <group id="RightDrawer" x="140" y="5"/>
                <component param="guid:avs" x="75" y="1" w="40" h="24"/>
                <button id="avsToggle" image="custom" x="124" y="5"/>
              </layout>
            </container>)");
        parts.close();
        QVERIFY(isModernSkinDir(dir.path()));
        WinampWindow w;
        QSettings saved(dir.filePath("startup.ini"), QSettings::IniFormat);
        saved.setValue("WindowState/alwaysOnTop", true);
        saved.setValue("Playback/eqVisible", true);
        saved.setValue("Playback/plVisible", true);
        w.readSettings(saved);
        QVERIFY(w.isHidden());
        QVERIFY(w.eqWindow->isHidden());
        QVERIFY(w.playlistWindow->isHidden());
        QVERIFY(w.modernSkin.loadSkin(dir.path()));
        w.isModernSkin = true;
        w.refreshModernLayout();
        w.showPlayer();
        QVERIFY(w.isVisible());
        QVERIFY(w.eqBtnOn && w.plBtnOn);
        QVERIFY(w.eqWindow->isHidden());
        QVERIFY(w.playlistWindow->isHidden());
        QTest::keyClick(&w, Qt::Key_E, Qt::AltModifier);
        QCOMPARE(w.modernHit({145, 15}), -1);
        QVERIFY(w.playlistWindow->isHidden());
        QTest::keyClick(&w, Qt::Key_E, Qt::AltModifier);
        QVERIFY(w.modernHit({145, 15}) >= 0);
        QTest::keyClick(&w, Qt::Key_G, Qt::AltModifier);
        QVERIFY(!w.modernSkin.layout.leftOpen);
        QVERIFY(w.eqWindow->isHidden());
        QCOMPARE(w.size(), QSize(180, 60));
        QVERIFY(w.modernSkin.layout.hasAvs);
        QTest::mouseClick(&w, Qt::LeftButton, Qt::NoModifier, QPoint(128, 8));
        QCOMPARE(w.avs->enabled(), AvsPlayer::installed());
        QVERIFY(!w.milkdropWindow);
        QTest::mouseClick(&w, Qt::LeftButton, Qt::NoModifier, QPoint(128, 8));
        QVERIFY(!w.avs->enabled());
        QCOMPARE(w.modernHit({23, 15}), 0);
        QCOMPARE(w.modernHit({3, 5}), -1);
        QCOMPARE(w.grab().toImage().pixelColor(25, 18), QColor(Qt::red));
        const bool initial = w.shuffleOn;
        QTest::mouseClick(&w, Qt::LeftButton, Qt::NoModifier, QPoint(45, 19));
        QCOMPARE(w.shuffleOn, !initial);
        QTest::mouseClick(&w, Qt::LeftButton, Qt::NoModifier, QPoint(120, 36));
        QCOMPARE(w.getPluginVolume(), 255);
        QVERIFY(!w.modernSkin.selectLayout("missing"));
        QCOMPARE(w.modernHit({23, 15}), 0);
        QVERIFY(parts.open(QFile::WriteOnly | QFile::Truncate));
        parts.write(R"(<elements><bitmap id="custom" file="buttons.png"/></elements>)");
        parts.close();
        w.isModernSkin = false;
        w.modernSkin = ModernSkinEngine();
        w.syncStandalonePanels();
        QVERIFY(w.eqWindow->isVisible());
        QVERIFY(w.playlistWindow->isVisible());
        ModernSkinEngine incomplete;
        QVERIFY(!incomplete.loadSkin(dir.path()));

        QVERIFY(parts.open(QFile::WriteOnly | QFile::Truncate));
        parts.write(R"(<elements><bitmap id="p" file="buttons.png"/></elements>
            <container id="main"><layout id="normal" w="180" h="60">
            <include file="controls.xml"/></layout></container>)");
        parts.close();
        QFile controls(dir.filePath("controls.xml"));
        QVERIFY(controls.open(QIODevice::WriteOnly));
        controls.write(R"(<button action="PLAY" image="p" x="3" y="5"/>
            <component param="guid:pl" x="30" y="5" w="60" h="42"/>)");
        controls.close();
        QVERIFY(w.modernSkin.loadSkin(dir.path()));
        w.isModernSkin = true;
        w.refreshModernLayout();
        QVERIFY(w.modernHit({35, 10}) >= 0);
        w.togglePanel(false);
        QCOMPARE(w.modernHit({35, 10}), -1);
        QVERIFY(w.playlistWindow->isHidden());
    }

    void testSkinColor() {
        // Every choice gives a color that can be told from the dark skin.
        QVector<SkinAccent::Choice> all = SkinAccent::solids() + SkinAccent::pastels() + SkinAccent::blends();
        QCOMPARE(all.size(), 27);
        QCOMPARE(SkinAccent::fromId("steventechno").at(0), QColor("#29a5d7"));
        all.append(SkinAccent::Choice{"#000000", "Black"});
        for (const auto &choice : all) {
            const SkinAccent accent = SkinAccent::fromId(choice.id);
            QVERIFY2(accent.isValid(), qPrintable(choice.id));
            for (int i = 0; i <= 4; ++i) QVERIFY(qGray(accent.at(i / 4.).rgb()) > 90);
        }
        for (const char *bad : {"", "nonsense", "#12", "pastel-", "pastel-#ff0000"})
            QVERIFY(!SkinAccent::fromId(bad).isValid());
        // Grey stays grey, pure red becomes the accent, a mix becomes a mix.
        const SkinAccent blue = SkinAccent::fromId("blue");
        QImage art(3, 1, QImage::Format_ARGB32);
        art.setPixel(0, 0, qRgb(80, 80, 80));
        art.setPixel(1, 0, qRgb(255, 0, 0));
        art.setPixel(2, 0, qRgba(255, 255, 255, 40));
        blue.tint(art, "x");
        QCOMPARE(art.pixel(0, 0), qRgb(80, 80, 80));
        QCOMPARE(QColor(art.pixel(1, 0)), blue.at(0));
        QCOMPARE(qAlpha(art.pixel(2, 0)), 40);
        QCOMPARE(blue.parse("accent 0 0 10,20,30,40"), QColor(10, 20, 30, 40));

        // The skin follows a choice at once, and one without colors ignores it.
        ModernSkinEngine engine;
        QVERIFY(engine.loadSkin(QFINDTESTDATA("../skins/Steventechno-Sober")));
        QCOMPARE(engine.color("accent"), QColor("#29a5d7")); // until another is chosen
        const QImage before = engine.getBitmap("st.play-normal").toImage();
        QVERIFY(!before.isNull());
        engine.applyAccent(blue);
        const QImage after = engine.getBitmap("st.play-normal").toImage();
        QVERIFY(before != after);
        QCOMPARE(engine.color("accent"), blue.at(.5));

        // Only a start without any settings gets the new skin.
        QTemporaryDir dir;
        QSettings settings(dir.filePath("winamp.conf"), QSettings::IniFormat);
        QVERIFY(isFirstStart(settings));
        QVERIFY(!resolveSkinForLoad(kDefaultSkin).isEmpty() || builtinSkinDir("Steventechno-Party").isEmpty());
        settings.setValue("MainWindow/x", 5);
        QVERIFY(!isFirstStart(settings));

        SkinColorDialog dialog("blue", nullptr);
        QSignalSpy spy(&dialog, &SkinColorDialog::colorChosen);
        dialog.reject();
        QCOMPARE(spy.size(), 1);
        QCOMPARE(spy[0][0].toString(), QString("blue"));
    }

    void testWelcome() {
        if (resolveSkinForLoad(kDefaultSkin).isEmpty()) QSKIP("the skins folder is not beside the build folder");
        QTemporaryDir dir;
        const QString music = dir.path() + "/Music";
        QVERIFY(QDir().mkpath(music) && QFile::copy(QFINDTESTDATA("../skins/default/text.bmp"), music + "/no-music.bmp"));
        MediaIndex index(dir.path() + "/library.cache");
        index.setFolders({});

        // Closed at once, it changes nothing.
        {
            WelcomeWindow welcome(&index, kDefaultSkin, QString());
            QCOMPARE(welcome.skin(), QString(kDefaultSkin));
            QVERIFY(welcome.color().isEmpty()); // the skin's own
            welcome.reject();
            QVERIFY(!welcome.lookChosen());
            QVERIFY(index.folders().isEmpty());
        }

        WelcomeWindow welcome(&index, kDefaultSkin, "nonsense");
        welcome.show();
        QVERIFY(welcome.color().isEmpty());
        auto *next = welcome.findChild<QPushButton *>("next");
        const auto swatch = [&](const QString &name) {
            for (auto *button : welcome.findChildren<QToolButton *>())
                if (button->accessibleName() == name) return button;
            return static_cast<QToolButton *>(nullptr);
        };
        next->click();
        QVERIFY(swatch("Green") && swatch("Pastel green") && swatch("Rainbow"));
        QVERIFY(swatch("Green")->isVisible());
        swatch("Pastel green")->click();
        QCOMPARE(welcome.color(), QString("pastel-green"));
        QVERIFY(swatch("Pastel green")->isChecked() && !swatch("Green")->isChecked());
        // Only the Sober skins have colors to choose.
        const auto choose = [&](const QString &name) {
            for (auto *skin : welcome.findChildren<QRadioButton *>())
                if (skin->text() == name) skin->setChecked(true);
        };
        choose("Steventechno Retro Sober");
        QCOMPARE(welcome.skin(), QString("builtin:Steventechno-Retro-Sober"));
        QVERIFY(swatch("Green")->isVisible());
        choose("Steventechno Party");
        QCOMPARE(welcome.skin(), QString("builtin:Steventechno-Party"));
        QVERIFY(!swatch("Green")->isVisible());
        QVERIFY(!welcome.lookChosen());
        next->click();
        QVERIFY(welcome.lookChosen());

        welcome.addFolder(music + "/");
        welcome.addFolder(music); // the same one
        welcome.addFolder(QString());
        QCOMPARE(welcome.folders(), QStringList(music));
        QVERIFY(index.folders().isEmpty());
        QSignalSpy finished(&index, &MediaIndex::scanFinished);
        next->click();
        QCOMPARE(index.folders(), QStringList(music));
        QVERIFY(finished.wait());
        next->click();
        QCOMPARE(welcome.result(), int(QDialog::Accepted));

        // Every page fits a narrow screen.
        WelcomeWindow small(&index, kDefaultSkin, QString());
        small.resize(320, 480);
        small.show();
        QCOMPARE(small.width(), 320);
        for (auto *area : small.findChildren<QScrollArea *>())
            QVERIFY2(area->widget()->minimumSizeHint().width() <= 306, // beside a scroll bar
                     qPrintable(QString::number(area->widget()->minimumSizeHint().width())));
    }

    void testPlayerKeysWorkInSongLists() {
        const QString config = configPath(), aside = config + ".aside";
        const bool had = QFile::exists(config);
        QVERIFY(!had || QFile::rename(config, aside));
        int lists = 0;
        QStringList missed;
        {
            WinampWindow w;
            w.onSkinChanged(QFINDTESTDATA("../skins/Steventechno-Sober"));
            w.showPlayer();
            for (auto *list : w.findChildren<QAbstractItemView *>()) {
                if (qobject_cast<QHeaderView *>(list)) continue;
                // The choices of a combo box, where a letter jumps to an entry
                if (list->inherits("QComboBoxListView")) continue;
                ++lists;
                w.eggStr[7] = 0;
                QTest::keyClick(list, Qt::Key_C);
                if (w.eggStr[7] != 'C') missed << list->metaObject()->className(); // the player did not see it
            }
            auto *search = w.mediaLibraryWindow->findChild<QLineEdit *>();
            QTest::keyClicks(search, "xcv");
            if (search->text() != "xcv") missed << "search field";
        }
        QFile::remove(config);
        QVERIFY(!had || QFile::rename(aside, config));
        QVERIFY(lists >= 2);
        QVERIFY2(missed.isEmpty(), qPrintable(missed.join(' ')));
    }

    void testClassicFirstStartShowsThePlaylist() {
        const QString classic = QFINDTESTDATA("../skins/default");
        QVERIFY(!classic.isEmpty());
        const QString config = configPath(), aside = config + ".aside";
        const bool had = QFile::exists(config);
        QVERIFY(!had || QFile::rename(config, aside));
        bool shown = false;
        {
            WinampWindow w;
            w.onSkinChanged(classic);
            w.showPlayer();
            shown = w.playlistWindow->isVisible() && !w.eqWindow->isVisible();
        }
        QFile::remove(config);
        QVERIFY(!had || QFile::rename(aside, config));
        QVERIFY(shown);
    }

    void testShippedBentoSkin_data() {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("glass");
        QTest::newRow("retro party") << "Steventechno-Retro-Party" << false;
        QTest::newRow("retro sober") << "Steventechno-Retro-Sober" << false;
        QTest::newRow("party") << "Steventechno-Party" << true;
        QTest::newRow("sober") << "Steventechno-Sober" << true;
    }

    // The Retro skins have Bento's strip: every button works in each arrangement,
    // and nothing lies on top of something else.
    void testBentoStrip_data() {
        QTest::addColumn<QString>("name");
        QTest::newRow("party") << "Steventechno-Retro-Party";
        QTest::newRow("sober") << "Steventechno-Retro-Sober";
    }

    void testBentoStrip() {
        QFETCH(QString, name);
        WinampWindow w;
        w.onSkinChanged(QFINDTESTDATA("../skins/" + name));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto &layout = w.modernSkin.layout;
        const auto press = [&](const QString &action) {
            for (const auto &c : QVector<SkinControl>(layout.controls))
                if (c.action == action && w.modernVisible(c)) return w.modernAction(c, c.rect.center()), true;
            return false;
        };
        const auto check = [&] {
            QVector<SkinControl> shown;
            for (const auto &c : layout.controls) {
                if (c.action.isEmpty() || !w.modernVisible(c)) continue;
                QVERIFY2(w.rect().contains(c.rect), qPrintable(c.action));
                for (const auto &other : shown)
                    QVERIFY2(!other.rect.adjusted(0, 0, -1, 0).intersects(c.rect.adjusted(0, 0, -1, 0)),
                             qPrintable(other.action + " and " + c.action));
                shown << c;
            }
        };
        QWidget *list = w.playlistWindow->trackList(), *library = w.mediaLibraryWindow;
        for (const QSize size : {QSize(900, 480), QSize(1040, 680), QSize(1600, 900)}) {
            w.resize(size);
            w.arrangeModern();
            for (int tall = 0; tall < 2; ++tall) {
                for (const QString &side : {"side:info", "side:eq", "side:vis"})
                    for (const QString &page : {"library", "visualizer"}) {
                        w.showModernTab(side);
                        w.showModernTab(page);
                        check();
                        if (QTest::currentTestFailed()) return;
                        QVERIFY(!list->isHidden());
                        QCOMPARE(library->isHidden(), page != "library");
                    }
                QCOMPARE(list->height() > 200, tall == 1);
                QVERIFY(press("PL_SIZE"));
            }
        }
        // The strip on its own, with either playlist, and back to the old size.
        w.resize(900, 700); // the test screen is small
        for (int tall = 0; tall < 2; ++tall) {
            const QSize before = w.size();
            w.showModernTab("library");
            QVERIFY(press("COLLAPSE"));
            QVERIFY(w.height() < 200 && library->isHidden() && !list->isHidden());
            check();
            QVERIFY(press("COLLAPSE"));
            QCOMPARE(w.size(), before);
            QVERIFY(!library->isHidden());
            QVERIFY(press("PL_SIZE"));
        }
        // The equalizer sits beside the player.
        w.showModernTab("side:info");
        w.togglePanel(true);
        QVERIFY(w.eqPanelOpen());
        w.togglePanel(true);
        QCOMPARE(layout.activeSide, QString("side:info"));
    }

    void testNarrowLayout_data() {
        QTest::addColumn<QString>("name");
        QTest::newRow("party") << "Steventechno-Party";
        QTest::newRow("sober") << "Steventechno-Sober";
    }

    void testNarrowLayout() {
        QFETCH(QString, name);
        WinampWindow w;
        w.onSkinChanged(QFINDTESTDATA("../skins/" + name));
        auto &layout = w.modernSkin.layout;
        const auto actions = [&] {
            QSet<QString> found;
            for (const auto &c : layout.controls)
                if (!c.action.isEmpty() && c.action != "SPLIT") found << c.action + ":" + c.get("param");
            return found;
        };
        w.resize(1040, 680);
        w.arrangeModern();
        QVERIFY(!layout.isNarrow());
        const auto wide = actions();
        QList<QWidget *> bodies{w.playlistWindow->trackList(), w.mediaLibraryWindow};

        for (const QSize size : {QSize(350, 480), QSize(360, 720), QSize(899, 700)}) {
            w.resize(size);
            w.arrangeModern();
            QCOMPARE(w.size(), size);
            QVERIFY(layout.isNarrow());
            // Everything is still there, and the playlist has a page.
            auto narrow = actions();
            QVERIFY(narrow.remove("TAB:playlist"));
            QCOMPARE(narrow, wide);
            // Nothing lies outside the window or under something else. The title
            // buttons share a border.
            for (const QString &page : QStringList(layout.tabs)) {
                w.showModernTab(page);
                QCOMPARE(layout.page(), page);
                QVector<SkinControl> shown;
                for (const auto &c : layout.controls) {
                    if (!w.modernVisible(c)) continue;
                    if (!c.get("image").isEmpty()) QVERIFY2(w.modernSkin.hasBitmap(c.get("image")), qPrintable(c.get("image")));
                    if (c.action.isEmpty()) continue;
                    QVERIFY2(w.rect().contains(c.rect), qPrintable(c.action));
                    for (const auto &other : shown)
                        QVERIFY2(!other.rect.adjusted(0, 0, -1, 0).intersects(c.rect.adjusted(0, 0, -1, 0)), qPrintable(other.action + " and " + c.action));
                    shown << c;
                }
                QCOMPARE(bodies[0]->isHidden(), page != "playlist");
                QCOMPARE(bodies[1]->isHidden(), page != "library");
            }
        }

        // The playlist's own switch opens its page, and closes it again.
        w.showModernTab("library");
        w.togglePanel(false);
        QCOMPARE(layout.page(), QString("playlist"));
        QVERIFY(w.playlistOpen());
        // The wide layout has no such page. It comes back with the narrow one.
        w.resize(1040, 680);
        w.arrangeModern();
        QCOMPARE(layout.page(), QString("library"));
        QVERIFY(!bodies[0]->isHidden() && !bodies[1]->isHidden());
        w.resize(360, 720);
        w.arrangeModern();
        QCOMPARE(layout.page(), QString("playlist"));
        w.togglePanel(false);
        QCOMPARE(layout.page(), QString("library"));
        w.onSkinChanged(QFINDTESTDATA("../skins/default"));
        QVERIFY(!g_roomyMenus && !w.playlistWindow->isCompact());
    }

    // On a phone, a finger scrolls the playlist. It must not pick up songs.
    void testFingerScrollsPlaylist() {
        QTemporaryDir music;
        WinampWindow w;
        w.onSkinChanged(QFINDTESTDATA("../skins/Steventechno-Sober"));
        QStringList files;
        for (int i = 0; i < 30; ++i) {
            files << music.filePath(QString("%1.wav").arg(i));
            writeSilence(files.last(), 1);
            w.playlistWindow->addTrack(files.last());
        }
        w.resize(360, 720);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.showModernTab("playlist");
        auto *list = w.playlistWindow->trackList();
        QVERIFY(w.playlistWindow->isCompact() && list->visualItemRect(list->item(0)).height() >= 44);
        const auto drag = [&] {
            QWindow *window = w.windowHandle();
            QPoint at = list->viewport()->mapTo(&w, QPoint(100, 250));
            QTest::mousePress(window, Qt::LeftButton, {}, at);
            for (int i = 0; i < 10; ++i) {
                at.ry() -= 15;
                QTest::mouseMove(window, at, 15);
            }
            QTest::mouseRelease(window, Qt::LeftButton, {}, at);
        };
        drag();
        QTRY_VERIFY(list->verticalScrollBar()->value() > 50);
        QTRY_COMPARE(QScroller::scroller(list->viewport())->state(), QScroller::Inactive);
        for (int i = 0; i < files.size(); ++i) QCOMPARE(w.playlistWindow->trackAt(i), files[i]);
        // The wide layout keeps drag and drop.
        w.resize(1040, 680);
        w.arrangeModern();
        const QPoint row = list->viewport()->mapTo(&w, QPoint(100, 50));
        QTest::mousePress(w.windowHandle(), Qt::LeftButton, {}, row);
        QCOMPARE(QScroller::scroller(list->viewport())->state(), QScroller::Inactive);
        QTest::mouseRelease(w.windowHandle(), Qt::LeftButton, {}, row);
        QCOMPARE(list->verticalScrollMode(), QAbstractItemView::ScrollPerItem);
    }

    void testShippedBentoSkin() {
        QFETCH(QString, name);
        QFETCH(bool, glass);
        const QString path = QFINDTESTDATA("../skins/" + name);
        QVERIFY(!path.isEmpty());
        ModernSkinEngine skin;
        QVERIFY(skin.loadSkin(path));
        const auto &layout = skin.layout;
        QVERIFY(layout.resizable && layout.hasEq && layout.hasPlaylist && layout.hasLibrary);
        for (const auto &c : layout.controls)
            for (const auto *key : {"image", "hoverimage", "downimage", "activeimage", "thumb", "fillimage", "notfoundimage"})
                if (!c.get(key).isEmpty()) QVERIFY2(skin.hasBitmap(c.get(key)), qPrintable(c.get(key)));
        for (int i = 0; i <= 10; ++i) {
            int found = 0;
            for (const auto &c : layout.controls)
                found += i ? c.action == "EQ_BAND" && c.number("param") == i : c.action == "EQ_PREAMP";
            QCOMPARE(found, 1);
        }
        QCOMPARE(resolveSkinForLoad("builtin:../default"), QString());
        // Older builds saved Retro Party under its earlier names.
        for (const QString &old : {"builtin:Steventechno-Bento", "builtin:Steventechno-Glossy-Retro"})
            QCOMPARE(resolveSkinForLoad(old), resolveSkinForLoad("builtin:Steventechno-Retro-Party"));
        QVector<SkinEntry> skins = availableSkins();
        if (skins.size() > 4 && skins[0].path.startsWith("builtin:")) {
            QCOMPARE(skins[0].name, QString("Steventechno Party"));
            QCOMPARE(skins[1].name, QString("Steventechno Sober"));
            QCOMPARE(skins[2].name, QString("Steventechno Retro Party"));
            QCOMPARE(skins[3].name, QString("Steventechno Retro Sober"));
            QCOMPARE(activeSkinIndex(skins, "builtin:Steventechno-Glossy-Retro"), 2);
        }

        // See-through colors are used only while the desktop blurs.
        QCOMPARE(layout.wantsGlass(), glass);
        QCOMPARE(skin.color("st.window").alpha(), 255);
        skin.glass = true;
        QCOMPARE(skin.color("st.window").alpha() < 255, glass);
        QCOMPARE(skin.color("st.well").alpha(), 255); // the song lists stay solid

        WinampWindow w;
        w.onSkinChanged(path);
        if (!w.windowBlur->available()) QVERIFY(!w.modernSkin.glass);
        QCOMPARE(w.avs->enabled(), AvsPlayer::installed()); // from the first skin on
        const int cut = w.modernSkin.layout.cornerCut();
        QVERIFY(cut > 0);
        QVERIFY(!w.mask().contains(QPoint(0, 0)) && !w.mask().contains(QPoint(w.width() - 1, 0)));
        QVERIFY(w.mask().contains(QPoint(cut + 1, 1)) && w.mask().contains(QPoint(0, w.height() - 1)));
        w.resize(w.width() + 90, w.height() + 40);
        w.arrangeModern();
        QVERIFY(w.mask().contains(QPoint(w.width() - 1, w.height() - 1)));
        // An empty path is ignored, so go back the way Preferences does.
        const QString classic = QFINDTESTDATA("../skins/default");
        QVERIFY(!classic.isEmpty());
        w.onSkinChanged(classic);
        QVERIFY(!w.isModernSkin);
        QVERIFY(w.mask().isEmpty());
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    void testSingleWindowLayout() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("skin/xml") && QDir(dir.path()).mkpath("Shared") &&
                QDir(dir.path()).mkpath("private"));
        QPixmap image(12, 10);
        image.fill(Qt::red);
        const auto write = [&](const QString &name, const QByteArray &text) {
            QFile f(dir.filePath(name));
            return f.open(QFile::WriteOnly) && f.write(text) == text.size();
        };
        // A neighbor that is a skin may be shared. Any other folder may not.
        QVERIFY(image.save(dir.filePath("Shared/b.png")) && image.save(dir.filePath("private/b.png")));
        QVERIFY(write("Shared/skin.xml", "<WinampAbstractionLayer/>"));
        QVERIFY(write("skin/skin.xml", R"(<WinampAbstractionLayer><elements>
            <bitmap id="b" file="../Shared/b.png"/><bitmap id="secret" file="../private/b.png"/>
            <color id="base" value="1,2,3"/><color id="wasabi.list.background" value="base"/></elements>
            <groupdef id="left">
              <button action="TAB" param="one" image="b" x="0" y="0"/>
              <button action="TAB" param="two" image="b" x="20" y="0"/>
              <component param="guid:ml" y="20" relatw="1" relath="1" h="-20" tab="one"/>
              <slider action="EQ_BAND" param="1" x="5" y="20" w="10" h="60" tab="two"/>
            </groupdef>
            <groupdef id="right"><component param="guid:pl" relatw="1" relath="1"/></groupdef>
            <container id="main"><layout id="normal" minimum_w="300" minimum_h="200" default_w="400" default_h="240">
              <button action="PLAY" image="b" x="10" y="10"/>
              <Wasabi:Frame id="split" x="10" y="40" w="-20" relatw="1" h="-50" relath="1" from="right"
                            left="left" right="right" width="150" minwidth="60"/>
            </layout></container></WinampAbstractionLayer>)"));
        WinampWindow w;
        w.eqBtnOn = w.plBtnOn = true;
        w.modernSize = QSize();
        w.savedTab.clear();
        QVERIFY(w.modernSkin.loadSkin(dir.filePath("skin")));
        QVERIFY(w.modernSkin.hasBitmap("b"));
        QVERIFY(!w.modernSkin.hasBitmap("secret"));
        QCOMPARE(w.modernSkin.layout.listColors.value("wasabi.list.background"), QColor(1, 2, 3));
        w.isModernSkin = true;
        w.refreshModernLayout();
        w.showPlayer();
        auto *list = w.playlistWindow->trackList();
        QCOMPARE(w.size(), QSize(400, 240));
        QCOMPARE(list->parentWidget(), &w);
        QCOMPARE(list->geometry(), QRect(240, 40, 150, 190));
        QVERIFY(w.mediaLibraryWindow->isEmbedded() && w.mediaLibraryWindow->isVisible());
        QVERIFY(w.eqWindow->isHidden() && w.playlistWindow->isHidden());

        // Dragging the divider and resizing the window move the real widgets.
        QTest::mousePress(&w, Qt::LeftButton, Qt::NoModifier, QPoint(237, 100));
        QMouseEvent drag(QEvent::MouseMove, QPointF(200, 100), QPointF(w.mapToGlobal(QPoint(200, 100))),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&w, &drag);
        QTest::mouseRelease(&w, Qt::LeftButton, Qt::NoModifier, QPoint(200, 100));
        QCOMPARE(list->width(), 186);
        w.resize(500, 300);
        QTRY_COMPARE(list->geometry(), QRect(304, 40, 186, 250));

        QTest::keyClick(&w, Qt::Key_G, Qt::AltModifier);
        QVERIFY(w.eqPanelOpen() && w.mediaLibraryWindow->isHidden());
        QTest::keyClick(&w, Qt::Key_G, Qt::AltModifier);
        QVERIFY(!w.eqPanelOpen() && w.mediaLibraryWindow->isVisible());
        QTest::keyClick(&w, Qt::Key_E, Qt::AltModifier);
        QVERIFY(list->isHidden());
        QTest::keyClick(&w, Qt::Key_E, Qt::AltModifier);
        QVERIFY(list->isVisible());

        // Leaving the skin gives both widgets back to their own windows.
        w.isModernSkin = false;
        w.releasePanels();
        w.modernSkin = ModernSkinEngine();
        w.syncStandalonePanels();
        QCOMPARE(list->parentWidget(), w.playlistWindow);
        QVERIFY(list->isVisible());
        QVERIFY(!w.mediaLibraryWindow->isEmbedded() && w.mediaLibraryWindow->isHidden());
    }

    void testPanelsDockAgainAfterASingleWindowSkin() {
        const QString classic = QFINDTESTDATA("../skins/default");
        const QString party = QFINDTESTDATA("../skins/Steventechno-Party");
        QVERIFY(!classic.isEmpty() && !party.isEmpty());
        WinampWindow w;
        w.onSkinChanged(classic);
        w.eqBtnOn = w.plBtnOn = true;
        w.showPlayer();
        w.toggleLibrary();
        QVERIFY(w.eqWindow->isSnapped() && w.playlistWindow->isSnapped());
        QVERIFY(w.dock->isAttached(w.mediaLibraryWindow));
        const QPoint library = w.mediaLibraryWindow->pos() - w.pos();

        w.onSkinChanged(party);
        QVERIFY(w.mediaLibraryWindow->isEmbedded());
        QVERIFY(!w.dock->isAttached(w.mediaLibraryWindow));
        const QPoint player = w.pos();
        w.move(player + QPoint(40, 30));

        w.onSkinChanged(classic);
        QCOMPARE(w.pos(), player);
        QVERIFY(w.eqWindow->isVisible() && w.eqWindow->isSnapped());
        QCOMPARE(w.eqWindow->pos(), w.pos() + QPoint(0, 116));
        QCOMPARE(w.playlistWindow->pos(), w.pos() + QPoint(275, 0));
        QVERIFY(w.mediaLibraryWindow->isVisible());
        QCOMPARE(w.mediaLibraryWindow->pos(), w.pos() + library);
        w.eqWindow->toggleShadeMode();
        QVERIFY(w.eqWindow->isSnapped() && w.playlistWindow->isSnapped());
    }

    void testPanelsDockAfterStartingInASingleWindowSkin() {
        const QString classic = QFINDTESTDATA("../skins/default");
        const QString party = QFINDTESTDATA("../skins/Steventechno-Party");
        QVERIFY(!classic.isEmpty() && !party.isEmpty());
        WinampWindow w;
        w.onSkinChanged(party);
        w.eqBtnOn = w.plBtnOn = true;
        w.showPlayer();
        w.move(w.pos() + QPoint(40, 30));

        w.onSkinChanged(classic);
        QCOMPARE(w.eqWindow->pos(), w.pos() + QPoint(0, 116));
        QCOMPARE(w.playlistWindow->pos(), w.pos() + QPoint(275, 0));
    }

    void testClassicLayoutSurvivesAModernSkin() {
        const QString classic = QFINDTESTDATA("../skins/default");
        const QString party = QFINDTESTDATA("../skins/Steventechno-Party");
        const QString config = configPath();
        const QByteArray before = [&] { QFile f(config); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }();
        QFile::remove(config);
        QVector<QRect> layout;
        const auto panels = [](WinampWindow &w) {
            return QVector<QRect>{w.geometry(), w.eqWindow->geometry(), w.playlistWindow->geometry(),
                                  w.mediaLibraryWindow->geometry()};
        };
        const auto allOpen = [](WinampWindow &w) {
            return w.eqWindow->isVisible() && w.playlistWindow->isVisible() && w.mediaLibraryWindow->isVisible();
        };
        QPoint partyPos;
        {
            WinampWindow w;
            w.onSkinChanged(classic);
            w.eqBtnOn = w.plBtnOn = true;
            w.showPlayer();
            w.dock->place(&w, QPoint(30, 40));
            if (!w.mediaLibraryWindow->isVisible()) w.toggleLibrary();
            w.playlistWindow->resize(330, 300);
            w.mediaLibraryWindow->resize(590, 320);
            // The library to the right of the playlist, the equalizer on its own
            w.dock->place(w.mediaLibraryWindow, QPoint(30 + 275 + 330, 40));
            w.dock->place(w.eqWindow, QPoint(20, 420));
            QVERIFY(w.dock->isAttached(w.mediaLibraryWindow) && !w.dock->isAttached(w.eqWindow));
            layout = panels(w);
            for (int round = 0; round < 2; ++round) {
                w.onSkinChanged(party);
                QVERIFY(!w.eqWindow->isVisible() && !w.playlistWindow->isVisible());
                if (round == 0) w.move(partyPos = QPoint(70, 10));
                QCOMPARE(w.pos(), partyPos);
                QCoreApplication::processEvents();
                w.onSkinChanged(classic);
                QVERIFY(allOpen(w));
                QCOMPARE(panels(w), layout);
            }
            w.onSkinChanged(party);
            w.saveAllSettings();
        }
        for (int start = 0; start < 2; ++start) {  // twice without leaving Party
            WinampWindow w;
            w.onSkinChanged(party);
            w.showPlayer();
            QCOMPARE(w.pos(), partyPos);
            if (start == 1) {
                w.onSkinChanged(classic);
                QVERIFY(allOpen(w));
                QCOMPARE(panels(w), layout);
            }
            w.saveAllSettings();
        }
        {
            WinampWindow w;
            w.onSkinChanged(classic);
            w.showPlayer();
            QVERIFY(allOpen(w));
            QCOMPARE(panels(w), layout);
            // A library closed by hand stays closed
            w.toggleLibrary();
            w.onSkinChanged(party);
            w.onSkinChanged(classic);
            QVERIFY(!w.mediaLibraryWindow->isVisible());
        }
        QFile f(config);
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(before) == before.size());
    }
    // The window manager keeps windows that belong to the player above it, and
    // brings them to the front with it.
    void testPanelsBelongToThePlayer() {
        const QString classic = QFINDTESTDATA("../skins/default");
        const QString party = QFINDTESTDATA("../skins/Steventechno-Party");
        WinampWindow w;
        w.onSkinChanged(classic);
        w.eqBtnOn = w.plBtnOn = true;
        w.showPlayer();
        if (!w.mediaLibraryWindow->isVisible()) w.toggleLibrary();
        for (int round = 0; round < 2; ++round) {
            for (QWidget *panel : {static_cast<QWidget *>(w.eqWindow), static_cast<QWidget *>(w.playlistWindow),
                                   static_cast<QWidget *>(w.mediaLibraryWindow)}) {
                QVERIFY(panel->isVisible() && panel->isWindow());
                QCOMPARE(panel->windowHandle()->transientParent(), w.windowHandle());
            }
            w.onSkinChanged(party);
            w.onSkinChanged(classic);
        }
        // The playlist's own close button counts like the PL button.
        QTest::mouseClick(w.playlistWindow, Qt::LeftButton, {}, QPoint(w.playlistWindow->width() - 7, 7));
        QVERIFY(!w.playlistWindow->isVisible() && !w.plBtnOn);
    }
    void testLibraryReopensIfItWasOpen() {
        const QString config = configPath();
        const QByteArray before = [&] { QFile f(config); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }();
        for (const bool open : {true, false}) {
            {
                WinampWindow w;
                w.showPlayer();
                if (w.mediaLibraryWindow->isVisible() != open)
                    w.toggleLibrary();
                w.saveAllSettings();
            }
            WinampWindow w;
            QVERIFY(!w.mediaLibraryWindow->isVisible());
            w.showPlayer();
            QCOMPARE(w.mediaLibraryWindow->isVisible(), open);
        }
        QFile f(config);
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(before) == before.size());
    }

    void testUnusedPlayerCleanup() {
        // An idle second player can be released without ever loading a URL.
        auto *unused = new QMediaPlayer;
        waReleaseMediaPlayer(unused);
        delete unused;
        QVERIFY(!waSourceGate().requests.contains(unused));
        QVERIFY(!waSourceGate().hooked.contains(unused));
    }

    void testOpenedSongShowsItsFolder() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("album/more"));
        const auto path = [&dir](const QString &name) { return dir.filePath(name); };
        for (const char *name : {"album/10.wav", "album/2.wav", "album/1.wav", "album/more/deep.wav",
                                 "mine a.wav", "mine b.wav"})
            writeSilence(path(name), 16);
        QFile note(path("album/note.txt"));
        QVERIFY(note.open(QIODevice::WriteOnly));
        WinampWindow w;
        w.shuffleOn = w.repeatOn = false;
        PlaylistWindow *list = w.playlistWindow;
        list->clearPlaylist();
        const QStringList mine{path("mine a.wav"), path("mine b.wav")};
        for (const QString &file : mine) list->addTrack(file);

        const auto open = [&w](const QStringList &files) {
            w.openFiles(OpenRequest::fromArguments(files));
        };
        open({path("album/2.wav")});
        QCOMPARE(w.currentFile, path("album/2.wav")); // plays before the folder is read
        const QStringList album{path("album/1.wav"), path("album/2.wav"), path("album/10.wav")};
        QTRY_COMPARE(list->allTracks(), album);
        QCOMPARE(list->currentTrackIndex(), 1);
        QCOMPARE(list->playingTrackIndex(), 1);
        QCOMPARE(w.successorIndex(), 2);
        QTRY_VERIFY(list->durationAt(2) > 0);

        // A second song does not replace the list that is being kept.
        open({path("album/more/deep.wav")});
        QTest::qWait(300);
        QCOMPARE(list->allTracks(), QStringList{path("album/more/deep.wav")});
        open({path("album/10.wav"), path("album/1.wav")}); // several play by themselves
        QTest::qWait(300);
        QCOMPARE(list->allTracks(), (QStringList{path("album/10.wav"), path("album/1.wav")}));
        QCOMPARE(w.currentFile, path("album/10.wav"));
        open({"--enqueue", path("album/2.wav")});
        QCOMPARE(list->trackCount(), 3);
        QCOMPARE(w.currentFile, path("album/10.wav"));

        QVERIFY(list->hasPreviousPlaylist());
        list->restorePreviousPlaylist();
        QCOMPARE(list->allTracks(), mine);
        QCOMPARE(w.currentFile, path("album/10.wav")); // still playing
        QVERIFY(!list->hasPreviousPlaylist());
    }

    void testSecondInstanceHandsOver() {
        QTemporaryDir dir;
        const QString socket = dir.filePath("socket");
        auto first = std::make_unique<SingleInstance>(socket);
        QVERIFY(!first->handOver({}));
        const auto startAnother = [&socket](const QStringList &files, std::atomic<int> *took) {
            return QThread::create([=] {
                OpenRequest request;
                request.files = files;
                *took = SingleInstance(socket).handOver(request, 1000);
            });
        };
        // One arrives before the window is there, one after.
        QVector<OpenRequest> got;
        std::atomic<int> took{-1};
        QThread *early = startAnother({"/a.mp3"}, &took);
        early->start();
        QTRY_COMPARE(took.load(), 1);
        first->setHandler([&got](const OpenRequest &request) { got.append(request); });
        QCOMPARE(got.size(), 1);
        took = -1;
        QThread *late = startAnother({"/b.mp3", "/c.mp3"}, &took);
        late->start();
        QTRY_COMPARE(took.load(), 1);
        QTRY_COMPARE(got.size(), 2);
        QCOMPARE(got[1].files, (QStringList{"/b.mp3", "/c.mp3"}));
        early->wait(); late->wait();
        delete early; delete late;

        // When the first is gone, the next one opens its own window.
        first.reset();
        QVERIFY(!SingleInstance(socket).handOver({}, 1000));
    }

    void testRegisterFileTypes() {
        const QByteArray home = qgetenv("XDG_DATA_HOME");
        QTemporaryDir dir;
        qputenv("XDG_DATA_HOME", dir.path().toLocal8Bit());
        qputenv("APPIMAGE", "/home/me/My Apps/Winamp $1 100%.AppImage");
        QVERIFY(QDir(dir.path()).mkpath("applications"));
        PreferencesDialog prefs(nullptr);
        QPushButton *button = nullptr;
        for (auto *candidate : prefs.findChildren<QPushButton *>())
            if (candidate->text() == "Register File Types") button = candidate;
        QVERIFY(button);
        QTimer::singleShot(200, this, [] {
            if (auto *box = QApplication::activeModalWidget()) box->close();
        });
        button->click();
        qunsetenv("APPIMAGE");
        home.isNull() ? qunsetenv("XDG_DATA_HOME") : qputenv("XDG_DATA_HOME", home);
        QFile file(dir.filePath("applications/winamp.desktop"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray text = file.readAll();
        QVERIFY2(text.contains("Exec=\"/home/me/My Apps/Winamp \\\\$1 100%%.AppImage\" %F\n"), text.constData());
    }

    void testOnlyOneMenuEntry() {
        QApplication::setWindowIcon(createFallbackAppIcon()); // as main() does
        const QByteArray home = qgetenv("XDG_DATA_HOME");
        QTemporaryDir dir;
        qputenv("XDG_DATA_HOME", dir.path().toLocal8Bit());
        const QString image = dir.filePath("My Winamp.AppImage"), old = dir.filePath("Old.AppImage");
        qputenv("APPIMAGE", image.toLocal8Bit());
        QVERIFY(QDir(dir.path()).mkpath("applications"));
        const QString own = dir.filePath("applications/winamp.desktop"), other = dir.filePath("applications/tool.desktop");
        const auto write = [](const QString &path, const QByteArray &text) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly) && file.write(text) >= 0);
        };
        const auto read = [](const QString &path) {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        const auto entry = [](const QString &program) {
            return QString("[Desktop Entry]\nName=Winamp - Linux (Steventechno Edition)\nExec=%1 %F\n").arg(program).toUtf8();
        };
        write(image, "x");
        write(old, "x");

        // Alone, the entry of an earlier build gets its icon and keeps its program.
        write(own, entry('"' + old + '"'));
        DesktopEntry::repair();
        QVERIFY(read(own).contains("Icon=winamp\n"));
        QVERIFY(read(own).contains("Old.AppImage\" %F\n"));
        QVERIFY(QFile::exists(dir.filePath("icons/hicolor/128x128/apps/winamp.png")));

        // Its program is gone: it starts this one.
        QVERIFY(QFile::remove(old));
        DesktopEntry::repair();
        QVERIFY(read(own).contains("My Winamp.AppImage\" %F\n"));

        // Another entry for the same program makes it needless.
        write(other, entry("env A=1 \"" + image + "\""));
        DesktopEntry::repair();
        QVERIFY(!QFile::exists(own) && QFile::exists(other));
        DesktopEntry::Result result = DesktopEntry::registerFileTypes();
        QVERIFY(result.ok && result.path == other && result.otherBuilds.isEmpty());
        QVERIFY(!QFile::exists(own));

        // One for another build is reported, and left alone.
        write(old, "x");
        write(other, entry(old));
        result = DesktopEntry::registerFileTypes();
        QVERIFY(result.ok && result.path == own);
        QCOMPARE(result.otherBuilds, QStringList{other});
        QVERIFY(QFile::exists(other));

        // Somebody else's winamp.desktop is not touched.
        const QByteArray foreign = "[Desktop Entry]\nName=Winamp\nExec=wine winamp.exe\n";
        write(own, foreign);
        DesktopEntry::repair();
        QCOMPARE(read(own), foreign);

        qunsetenv("APPIMAGE");
        home.isNull() ? qunsetenv("XDG_DATA_HOME") : qputenv("XDG_DATA_HOME", home);
    }

    void testWindowTitle() {
        QTemporaryDir dir;
        const QString song = dir.filePath("Some Song.wav");
        writeSilence(song, 16);
        WinampWindow w;
        QCOMPARE(w.windowTitle(), QString("Winamp SE"));
        w.playFile(song);
        QTRY_COMPARE_WITH_TIMEOUT(w.windowTitle(), QString("Some Song - Winamp SE"), 5000);
        w.metaTitle = "Artist - Title";
        w.updateTrayTooltip();
        QTRY_COMPARE(w.windowTitle(), QString("Artist - Title - Winamp SE"));
        w.player->pause();
        QTest::qWait(300);
        QCOMPARE(w.windowTitle(), QString("Artist - Title - Winamp SE"));
        w.stopPlayback();
        QTRY_COMPARE(w.windowTitle(), QString("Winamp SE"));
    }

    void testAvsWindowStopsEngine() {
        if (!AvsPlayer::installed()) QSKIP("The optional AVS engine is not installed");
        const QString classic = QFINDTESTDATA("../skins/default");
        QVERIFY(!classic.isEmpty());
        WinampWindow w;
        w.onSkinChanged(classic);
        QVERIFY(!w.avs->enabled());
        w.openAvs();
        QVERIFY(w.avs->enabled());
        QTest::keyClick(w.avsWindow, Qt::Key_Escape);
        QTRY_VERIFY(!w.avsWindow);
        QVERIFY(!w.avs->enabled());
    }

    void testAvsAudio() {
        if (!AvsPlayer::installed()) QSKIP("The optional AVS engine is not installed");
        QTemporaryDir more;
        AvsPlayer avs;
        avs.setChangeSeconds(0);
        const int shipped = avs.presets().size();
        int own = 0;
        for (const auto &preset : avs.presets()) own += preset.group == "Steventechno";
        QCOMPARE(own, 100);
        QVERIFY(shipped - own > 30);
        QAudioFormat format;
        format.setSampleRate(44100);
        format.setChannelCount(1);
        format.setSampleFormat(QAudioFormat::Int16);
        QAudioBuffer tone(1024, format);
        auto *pcm = tone.data<qint16>();
        for (int i = 0; i < tone.frameCount(); ++i)
            pcm[i] = qint16(20000 * std::sin(i * 0.05));
        QTimer timer;
        connect(&timer, &QTimer::timeout, &avs, [&]() { avs.feed(tone); });
        timer.start(32);

        // Nothing runs until something shows it.
        avs.setEnabled(true);
        QTest::qWait(100);
        QVERIFY(avs.frame().isNull());
        AvsDisplay display(&avs);
        display.resize(203, 151);
        display.show();
        QTRY_VERIFY_WITH_TIMEOUT(!avs.frame().isNull(), 3000);
        QCOMPARE(avs.frame().size(), QSize(200, 150));
        // The picture stays solid in a translucent window.
        QImage shown(display.size(), QImage::Format_ARGB32_Premultiplied);
        shown.fill(Qt::transparent);
        display.render(&shown);
        for (int y = 0; y < shown.height(); ++y)
            for (int x = 0; x < shown.width(); ++x)
                if (qAlpha(shown.pixel(x, y)) != 255) QFAIL("The AVS picture is see-through");
        display.resize(320, 200);
        QTRY_COMPARE_WITH_TIMEOUT(avs.frame().size(), QSize(320, 200), 3000);
        const auto preset = [&](const QString &name) {
            for (int i = 0; i < avs.presets().size(); ++i)
                if (avs.presets()[i].name() == name) return i;
            return -1;
        };
        avs.play(preset("justin - joy"));
        QImage first;
        QTRY_VERIFY_WITH_TIMEOUT((first = avs.frame().copy(), first != QImage()), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(avs.frame() != first, 3000);

        // Back leads to the preset before.
        avs.play(preset("yay"));
        avs.previousPreset();
        QCOMPARE(avs.currentName(), QString("justin - joy"));

        // A file that is no preset is skipped, and the engine goes on.
        QVERIFY(QDir(more.path()).mkpath("pack"));
        QFile bad(more.filePath("pack/bad.avs"));
        QVERIFY(bad.open(QFile::WriteOnly));
        bad.write("not a preset");
        bad.close();
        QCOMPARE(avs.addFolder(more.filePath("empty")), 0);
        QCOMPARE(avs.addFolder(more.path()), 1);
        QCOMPARE(avs.presets().size(), shipped + 1);
        QCOMPARE(avs.currentName(), QString("justin - joy"));
        avs.play(preset("bad"));
        QTRY_VERIFY_WITH_TIMEOUT(avs.currentName() != "bad", 3000);
        first = avs.frame().copy();
        QTRY_VERIFY_WITH_TIMEOUT(avs.frame() != first, 3000);
        avs.removeFolder(more.path());
        QCOMPARE(avs.presets().size(), shipped);
        QVERIFY(avs.problem().isEmpty());

        avs.setEnabled(false);
        QVERIFY(avs.frame().isNull());
    }
#endif

    void testEqClassicControls() {
        WinampWindow w;
        auto &sheet = WinampBitmaps::instance().eqmain;
        QScopedValueRollback<QPixmap> restore(sheet, QPixmap(275, 315));
        sheet.fill(Qt::black);
        QPainter painter(&sheet);
        painter.fillRect(0, 164, 11, 11, Qt::yellow);
        painter.end();
        w.eqBtnOn = true;
        w.eqWindow->show();
        for (int y : {43, 95}) {
            QTest::mouseClick(w.eqWindow, Qt::LeftButton, Qt::NoModifier, QPoint(84, y));
            QCOMPARE(w.eqWindow->getBandValue(0), y == 43 ? 63 : 0);
            QCOMPARE(w.eqWindow->grab().toImage().pixelColor(84, y), QColor(Qt::yellow));
        }
        QTest::mouseClick(w.eqWindow, Qt::LeftButton, Qt::NoModifier, QPoint(268, 7));
        QVERIFY(!w.eqBtnOn);
        QVERIFY(w.eqWindow->isHidden());
    }

    void testEqButtonStates() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QPixmap icon(12, 10);
        icon.fill(Qt::red);
        QVERIFY(icon.save(dir.filePath("off.png")));
        icon.fill(Qt::green);
        QVERIFY(icon.save(dir.filePath("on.png")));
        QFile root(dir.filePath("skin.xml"));
        QVERIFY(root.open(QFile::WriteOnly));
        root.write(R"(<WinampAbstractionLayer>
            <elements><bitmap id="eq.off" file="off.png"/><bitmap id="eq.on" file="on.png"/></elements>
            <container id="main">
              <groupdef id="player">
                <button action="PLAY" image="eq.off"/>
                <button id="eqToggle" action="SWITCH" param="normal" image="eq.off" x="20"/>
              </groupdef>
              <layout id="normal" w="120" h="60">
                <group id="player" w="120" h="20"/>
                <button action="EQ_TOGGLE" image="eq.off" activeImage="eq.on" x="20" y="30"/>
                <button action="EQ_AUTO" image="eq.off" activeImage="eq.on" x="40" y="30"/>
                <button id="eqclose" action="SWITCH" param="closed" image="eq.off" x="60" y="30"/>
                <slider action="EQ_BAND" param="1" x="90" w="10" h="20"/>
              </layout>
              <layout id="closed" w="120" h="20"><group id="player" w="120" h="20"/></layout>
            </container></WinampAbstractionLayer>)");
        root.close();
        WinampWindow w;
        QVERIFY(w.modernSkin.loadSkin(dir.path()));
        w.isModernSkin = true;
        w.eqBtnOn = false;
        w.refreshModernLayout();
        w.showPlayer();
        auto click = [&](QPoint p) { QTest::mouseClick(&w, Qt::LeftButton, Qt::NoModifier, p); };
        auto color = [&](QPoint p) { return w.grab().toImage().pixelColor(p); };
        const QPoint panel(25, 5), power(25, 35), automatic(45, 35);
        QCOMPARE(color(panel), QColor(Qt::green));
        click(panel);
        QCOMPARE(w.height(), 20);
        QCOMPARE(color(panel), QColor(Qt::red));
        click(panel);
        QCOMPARE(w.height(), 60);
        QCOMPARE(color(panel), QColor(Qt::green));
        const bool initiallyOn = w.eqWindow->isEnabled();
        const bool wasAuto = w.eqWindow->isAutoEnabled();
        click(automatic);
        QCOMPARE(color(automatic), QColor(wasAuto ? Qt::red : Qt::green));
        QCOMPARE(w.eqWindow->isEnabled(), initiallyOn);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        w.balance = 0;
        w.setPluginVolume(0);
        w.eqWindow->setSliderValue(1, 63);
        for (bool on : {!initiallyOn, initiallyOn}) {
            click(power);
            QCOMPARE(color(power), QColor(on ? Qt::green : Qt::red));
            QCOMPARE(w.eqWindow->getBandGainDb(0), on ? 12.f : 0.f);
            QCOMPARE(color(panel), QColor(Qt::green));
            if (!QMediaDevices::defaultAudioOutput().isNull()) {
                QAudioFormat fmt;
                fmt.setSampleRate(48000);
                fmt.setChannelCount(2);
                fmt.setSampleFormat(QAudioFormat::Float);
                QAudioBuffer block(512, fmt);
                std::fill_n(block.data<float>(), block.sampleCount(), 0.f);
                w.processAudioBuffer(block);
                QCOMPARE(w.eqDspActive, on);
            }
        }
#else
        QCOMPARE(color(power), QColor(Qt::red));
#endif
    }

    void testRestsWhenNothingMoves() {
        const QString classic = QFINDTESTDATA("../skins/default");
        QVERIFY(!classic.isEmpty());
        WinampWindow w;
        w.onSkinChanged(classic);
        w.crossfadeOn = false;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QTRY_VERIFY_WITH_TIMEOUT(!w.timer->isActive(), 3000);
        // Anything that can change the display draws it for a moment.
        QTest::mouseMove(&w, QPoint(20, 20));
        QTest::keyClick(w.playlistWindow, Qt::Key_Shift);
        QVERIFY(w.timer->isActive());
        QTRY_VERIFY_WITH_TIMEOUT(!w.timer->isActive(), 3000);
        QTemporaryDir music;
        writeSilence(music.filePath("new.wav"), 1);
        w.playlistWindow->addTrack(music.filePath("new.wav"));
        QVERIFY(w.timer->isActive());

        const auto meters = [&w](bool wanted) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
            return w.metersWanted() == wanted;
#else
            Q_UNUSED(wanted); // older Qt has no levels to measure
            return true;
#endif
        };
        w.awakeFor.invalidate();
        w.visMode = 1;
        QVERIFY(meters(true));
        QCOMPARE(w.movingRegion().boundingRect(), w.classicRect(QRect(24, 43, 75, 16)));
        w.visMode = 0;
        QVERIFY(meters(false));
        w.visMode = 1;
        w.hide();
        QVERIFY(meters(false));
        w.awakeFor.invalidate();
        w.updateActivity();
        QVERIFY(!w.timer->isActive());
        w.tuiSpectrum(0, 56);
        QVERIFY(meters(true));
    }

    void testPausedPlayerReleasesTheDevice() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        if (QMediaDevices::defaultAudioOutput().isNull()) QSKIP("Requires an audio output device");
        QTemporaryDir dir;
        const QString song = dir.filePath("a.wav");
        writeSilence(song, 16);
        WinampWindow w;
        w.playTrack(song);
        QTRY_VERIFY(w.player->position() > 200);
        w.player->pause();
        QVERIFY(w.player->audioOutput());
        QTRY_VERIFY_WITH_TIMEOUT(!w.player->audioOutput(), 3000);
        const qint64 at = w.player->position();
        w.playOrResume();
        QCOMPARE(w.player->audioOutput(), w.audioOutput);
        QTRY_VERIFY(w.player->position() > at + 100);
        // Stopping a paused song also makes it ready for the next one.
        w.player->pause();
        QTRY_VERIFY_WITH_TIMEOUT(!w.player->audioOutput(), 3000);
        w.stopPlayback();
        QCOMPARE(w.player->audioOutput(), w.audioOutput);
#endif
    }

    void testAvsRestsOutOfSight() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        if (!AvsPlayer::installed()) QSKIP("The optional AVS engine is not installed");
        AvsPlayer avs;
        QAudioFormat format;
        format.setSampleRate(44100);
        format.setChannelCount(1);
        format.setSampleFormat(QAudioFormat::Float);
        QAudioBuffer tone(1024, format);
        std::fill_n(tone.data<float>(), 1024, .5f);
        QTimer sound;
        connect(&sound, &QTimer::timeout, &avs, [&] { avs.feed(tone); });
        sound.start(23);
        AvsDisplay display(&avs);
        display.resize(200, 150);
        display.show();
        avs.setEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(!avs.frame().isNull(), 3000);
        QVERIFY(avs.timer.isActive());
        display.hide();
        QTRY_VERIFY_WITH_TIMEOUT(!avs.timer.isActive(), 1000);
        QTest::qWait(100);
        QVERIFY(!avs.timer.isActive());
        display.show();
        QTRY_VERIFY_WITH_TIMEOUT(avs.timer.isActive(), 1000);
        sound.stop();
        QTRY_VERIFY_WITH_TIMEOUT(!avs.timer.isActive(), 4000);
#endif
    }

    void testClassicMeterReset() {
        WinampWindow w;
        w.vuData[0] = w.vuData[1] = 0.8f;
        w.oscData[1] = 0.5f;
        w.spectrumData[3] = 1.f;
        w.saBarHeight[3] = w.saPeakHeight[3] = 15;
        w.saBarFalloffAccum[3] = w.saPeakVel[3] = 0.5f;
        w.nextPlayer->playbackStateChanged(QMediaPlayer::StoppedState);
        QCOMPARE(w.vuData[0], 0.8f);
        w.player->playbackStateChanged(QMediaPlayer::StoppedState);
        QCOMPARE(w.vuData[0], 0.f);
        QCOMPARE(w.vuData[1], 0.f);
        QCOMPARE(w.oscData[1], 0.f);
        QCOMPARE(w.spectrumData[3], 0.f);
        QCOMPARE(w.saBarHeight[3], 0);
        QCOMPARE(w.saPeakHeight[3], 0);
        QCOMPARE(w.saBarFalloffAccum[3], 0.f);
        QCOMPARE(w.saPeakVel[3], 0.f);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        QAudioFormat format;
        format.setSampleRate(44100);
        format.setChannelCount(1);
        format.setSampleFormat(QAudioFormat::Float);
        QAudioBuffer late(512, format);
        std::fill_n(late.data<float>(), 512, 0.5f);
        if (w.eqWindow->isEnabled()) w.eqWindow->tryToggleEnabled();
        w.balance = 0;
        w.processAudioBuffer(late);
        QCOMPARE(w.vuData[0], 0.f);
        QCOMPARE(w.oscData[1], 0.f);
#endif
    }

    void testEditedSuccessor();
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    void testCueTransitions();
    void testAbandonedFade();
#endif
    void testTerminalSpectrum();
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    void testSurroundSinkReuse();
    void testIntegerMeterScaling();
#endif
    void testGaplessSwapFollowsActivePlayer();
    void testGaplessClearsStaleSuccessor();
    void testSettingsWrite();
    void testStalePlaybackCallback();
    void testStreamAnswers();
    void testLocalPlaylistEnqueuesEveryEntry();
    void testPreviousMatchesNextWrap();
    void testRepeatCyclesOffAllOne();
    void testMprisVolumeAndOpenUri();
    void testCrossfadeOffStillGapless();
    void testCrossfadeWouldStart();
    void testManualNextSkipsCrossfade();
    void testEasyMoveAndCrossfadeSettings();
    void testCueTrackBounds();
    void testVideoWindowMenuState();
    void testSkippingDamagedSongsIsQuick();
    void testLibraryFrameSprites();
    void testFileDialogRemembersFolder();
    void testVideoFrameSpritesAndFallback();
    void testVideoStaysAttachedWhenAlwaysOnTop();
};

static void writeSilence(const QString &path, int seconds) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    // Mono, 8 kHz, 16-bit PCM silence.
    QDataStream out(&f);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32(36 + seconds * 16000);
    out.writeRawData("WAVEfmt ", 8);
    out << quint32(16) << quint16(1) << quint16(1) << quint32(8000)
        << quint32(16000) << quint16(2) << quint16(16);
    out.writeRawData("data", 4);
    out << quint32(seconds * 16000);
    f.write(QByteArray(seconds * 16000, 0));
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
void TestPlayback::testCueTransitions() {
    if (QMediaDevices::defaultAudioOutput().isNull())
        QSKIP("Requires an audio output device");
    QTemporaryDir dir;
    const auto song = dir.filePath("album.wav");
    const auto other = dir.filePath("other.wav");
    writeSilence(song, 16);
    writeSilence(other, 16);
    QFile sheet(dir.filePath("album.cue"));
    QVERIFY(sheet.open(QIODevice::WriteOnly));
    sheet.write("FILE \"album.wav\" WAVE\n TRACK 01 AUDIO\n INDEX 01 00:00:00\n"
                " TRACK 02 AUDIO\n INDEX 01 00:04:00\n TRACK 03 AUDIO\n INDEX 01 00:08:00\n");
    sheet.close();
    WinampWindow w;
    auto *pl = w.playlistWindow;
    pl->clearPlaylist();
    w.shuffleOn = w.repeatOn = w.crossfadeOn = false;
    w.setPluginVolume(0);
    QVERIFY(w.openCueSheet(sheet.fileName()));
    pl->setCurrentTrackIndex(1);
    w.playTrack(song);
    QTRY_VERIFY(w.player->position() > 4000 && w.player->position() < 6000);
    QCOMPARE(w.trackLengthMs(), qint64(4000));
#if defined(QT_DBUS_LIB)
    QCOMPARE(w.mprisPlayer->metadata().value("mpris:length").toLongLong(), qint64(4000000));
    w.mprisPlayer->Seek(-5000000);
    QVERIFY(w.player->position() >= 4000);
#endif
    w.stopPlayback();
    w.playOrResume();
    QTRY_VERIFY(w.player->position() > 4000 && w.player->position() < 6000);
    w.stopAfterCurrent = true;
    w.player->setPosition(8050);
    QTRY_VERIFY(!w.stopAfterCurrent);
    QCOMPARE(pl->playingTrackIndex(), 1);
    QCOMPARE(w.player->playbackState(), QMediaPlayer::StoppedState);

    w.playOrResume();
    w.setPluginVolume(100);
    w.fadeOnStopPause = true;
    w.fadeThenExecute([&] { w.stopPlayback(); });
    w.playFile(other);
    QVERIFY(!w.pendingFade);
    QTRY_COMPARE(w.trackLengthMs(), qint64(16000));
    QTRY_VERIFY(w.player->position() > 250);
    QCOMPARE(w.activeCueStartMs, qint64(0));
    QCOMPARE(w.activeCueEndMs, qint64(-1));
    pl->queueTrack(2);
    w.playNext();
    QCOMPARE(pl->playingTrackIndex(), 2);
    QCOMPARE(pl->queuedTrack(), -1);

    w.continuePlaybackOnStartup = true;
    w.setPluginVolume(0);
    QSettings settings(dir.filePath("resume.ini"), QSettings::IniFormat);
    w.writeSettings(settings);
    w.stopPlayback();
    for (int restart = 0; restart < 2; ++restart) {
        WinampWindow restored;
        restored.playlistWindow->clearPlaylist();
        restored.readSettings(settings);
        QCOMPARE(restored.playlistWindow->trackCount(), 3);
        QCOMPARE(restored.playlistWindow->playingTrackIndex(), 2);
        QCOMPARE(restored.activeCueStartMs, qint64(8000));
        restored.writeSettings(settings);
    }
}

void TestPlayback::testAbandonedFade() {
    if (QMediaDevices::defaultAudioOutput().isNull())
        QSKIP("Requires an audio output device");
    QTemporaryDir dir;
    writeSilence(dir.filePath("a.wav"), 16);
    writeSilence(dir.filePath("b.wav"), 16);
    WinampWindow w;
    w.setPluginVolume(0);
    w.shuffleOn = w.repeatOn = w.stopAfterCurrent = false;
    auto *pl = w.playlistWindow;
    pl->clearPlaylist();
    pl->addFolderAsync(dir.path(), true);
    w.stopPlayback();
    QTRY_COMPARE(pl->trackCount(), 2);
    QCOMPARE(w.player->playbackState(), QMediaPlayer::StoppedState);
    w.crossfadeOn = true;
    w.crossfadeSeconds = 5;
    pl->setCurrentTrackIndex(0);
    w.playTrack(pl->trackAt(0));
    QTRY_VERIFY(w.player->isSeekable() && w.nextPlayer->isSeekable());
    w.seekTrackMs(12000);
    QTRY_VERIFY(w.crossfadeActive && w.nextPlayer->position() > 200);
    w.player->pause();
    QCOMPARE(w.nextPlayer->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(w.nextPlayer->position() > 0);
    w.playOrResume();
    w.seekTrackMs(1000);
    QTRY_VERIFY(!w.crossfadeActive);
    QCOMPARE(w.nextPlayer->position(), qint64(0));
}
#endif

void TestPlayback::testEditedSuccessor() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto a = dir.filePath("a.wav");
    const auto b = dir.filePath("b.wav");
    const auto c = dir.filePath("c.wav");
    for (const auto &path : {a, b, c}) writeSilence(path, 1);
    WinampWindow w;
    w.shuffleOn = w.repeatOn = w.stopAfterCurrent = false;
    auto *pl = w.playlistWindow;
    pl->clearPlaylist();
    pl->addTrack(a);
    pl->addTrack(b);
    pl->setCurrentTrackIndex(0);
    pl->notePlayingTrack(a);
    w.currentFile = a;
    w.preloadNextTrack();
    QVERIFY(w.preloadMatches(w.successorIndex()));
    pl->clearPlaylist();
    pl->addTrack(a);
    pl->addTrack(c);
    pl->setCurrentTrackIndex(1);
    QCOMPARE(w.successorIndex(), 1);
    QVERIFY(!w.preloadMatches(w.successorIndex()));
    auto *original = w.player;
    w.handleActiveMediaStatus(original, QMediaPlayer::EndOfMedia);
    QCOMPARE(w.player, original);
    QCOMPARE(w.currentFile, c);
    QCOMPARE(waSource(w.player), QUrl::fromLocalFile(c));
    QCOMPARE(pl->playingTrackIndex(), 1);
    QVERIFY(waSource(w.nextPlayer).isEmpty());

    w.repeatOn = true;
    w.preloadNextTrack();
    QCOMPARE(w.successorIndex(), 0);
    QVERIFY(w.preloadMatches(0));
    pl->clearPlaylist();
    w.handleActiveMediaStatus(original, QMediaPlayer::EndOfMedia);
    QCOMPARE(w.player, original);
    QVERIFY(waSource(w.nextPlayer).isEmpty());
}

void TestPlayback::testTerminalSpectrum() {
    WinampWindow w;
    for (int band = 0; band < 19; ++band)
        w.spectrumData[band] = float(band + 1) / 19;
    QSet<int> seen;
    for (int col = 0; col < 56; ++col) {
        const float level = w.tuiSpectrum(col, 56);
        QVERIFY(level > 0);
        seen.insert(qRound(level * 19));
    }
    QCOMPARE(seen.size(), 19);
    QCOMPARE(w.tuiSpectrum(55, 56), 1.f);
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
void TestPlayback::testSurroundSinkReuse() {
    if (QMediaDevices::defaultAudioOutput().isNull())
        QSKIP("Requires an audio output device");
    WinampWindow w;
    w.balance = 40;
    w.setPluginVolume(0);
    QAudioFormat format;
    format.setSampleRate(48000);
    format.setSampleFormat(QAudioFormat::Float);
    auto feed = [&](int channels) {
        format.setChannelCount(channels);
        QAudioBuffer block(512, format);
        std::fill_n(block.data<float>(), block.sampleCount(), 0.f);
        w.processAudioBuffer(block);
    };
    feed(6);
    QPointer<QAudioSink> stereo = w.audioSink;
    QVERIFY(stereo);
    QCOMPARE(w.eqChannels, 2);
    feed(6);
    feed(8);
    feed(2);
    QVERIFY(stereo && stereo.data() == w.audioSink);
    feed(1);
    QVERIFY(!stereo);
    QCOMPARE(w.eqChannels, 1);
    for (auto type : {QAudioFormat::Int32, QAudioFormat::UInt8}) {
        format.setSampleFormat(type);
        QAudioBuffer input(512, format);
        if (type == QAudioFormat::Int32)
            std::fill_n(input.data<qint32>(), 512, 1073741824);
        else
            std::fill_n(input.data<quint8>(), 512, 192);
        if (w.eqWindow->isEnabled()) w.eqWindow->tryToggleEnabled();
        w.processAudioBuffer(input);
        QVERIFY(qAbs(w.eqDspFloatBuf[0] - 0.5f) < 0.01f);
    }
}

void TestPlayback::testIntegerMeterScaling() {
    WinampWindow w;
    QAudioFormat format;
    format.setSampleRate(44100);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    QAudioBuffer ints(512, format);
    format.setSampleFormat(QAudioFormat::Float);
    QAudioBuffer floats(512, format);
    for (int i = 0; i < 512; ++i) {
        ints.data<qint16>()[i] = i % 4 < 2 ? 16384 : -16384;
        floats.data<float>()[i] = i % 4 < 2 ? .5f : -.5f;
    }
    w.updateMeters(ints, 1, 512);
    QCOMPARE(w.oscData[0], .5f);
    QCOMPARE(w.oscData[2], -.5f);
    const float level = w.vuData[0];
    // Four samples per period place the tone at FFT bin 128 (101..136).
    const float peak = w.spectrumData[13];
    QVERIFY(peak > 0);
    w.updateMeters(floats, 1, 512);
    QCOMPARE(w.vuData[0], level);
    QCOMPARE(w.spectrumData[13], peak);
    for (auto type : {QAudioFormat::Int32, QAudioFormat::UInt8}) {
        format.setSampleFormat(type);
        QAudioBuffer block(512, format);
        for (int i = 0; i < 512; ++i) {
            const int sign = i % 4 < 2 ? 1 : -1;
            if (type == QAudioFormat::Int32) block.data<qint32>()[i] = sign * 1073741824;
            else block.data<quint8>()[i] = 128 + sign * 64;
        }
        w.resetMeters();
        w.updateMeters(block, 1, 512);
        QCOMPARE(w.oscData[2], -.5f);
        QCOMPARE(w.vuData[0], level);
        QCOMPARE(w.spectrumData[13], peak);
    }
}
#endif

void TestPlayback::testGaplessSwapFollowsActivePlayer() {
    WinampWindow window;
    window.shuffleOn = false;
    window.repeatOn = false;
    window.repeatTrack = false;
    window.stopAfterCurrent = false;
    QVERIFY(!window.crossfadeOn);
    QVERIFY(!window.crossfadeActive);

    PlaylistWindow *playlist = window.playlistWindow;
    playlist->addTrack("http://example.com/a.mp3");
    playlist->addTrack("http://example.com/b.mp3");
    playlist->setCurrentTrackIndex(0);
    window.currentFile = QStringLiteral("http://example.com/a.mp3");

    QMediaPlayer *original = window.player;
    QMediaPlayer *preloaded = window.nextPlayer;
    waSetSource(original, QUrl(QStringLiteral("http://example.com/a.mp3")));
    waSetSource(preloaded, QUrl(QStringLiteral("http://example.com/b.mp3")));
    window.player->setVideoOutput(window.videoWindow->getVideoWidget());

    window.handleActiveMediaStatus(original, QMediaPlayer::EndOfMedia);

    QCOMPARE(window.player, preloaded);
    QCOMPARE(window.nextPlayer, original);
    QVERIFY(!window.crossfadeActive);
    QCOMPARE(window.crossfadeOutGain, 1.f);
    QCOMPARE(window.currentFile, QStringLiteral("http://example.com/b.mp3"));
    QCOMPARE(playlist->currentTrackIndex(), 1);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QCOMPARE(window.player->videoOutput(), static_cast<QObject *>(window.videoWindow->getVideoWidget()));
    QCOMPARE(window.nextPlayer->videoOutput(), static_cast<QObject *>(nullptr));
#endif
    // The track that just finished must not stay queued on the idle player.
    QVERIFY(waSource(window.nextPlayer).isEmpty());
#if defined(QT_DBUS_LIB) && QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QVERIFY(window.mprisPlayer);
    QCOMPARE(window.mprisPlayer->activePlayer(), window.player);
    QCOMPARE(window.mprisPlayer->activeAudioOutput(), window.audioOutput);
#endif

    // A late status event from the idle player must not swap back or skip.
    window.handleActiveMediaStatus(original, QMediaPlayer::EndOfMedia);
    QCOMPARE(window.player, preloaded);
    QCOMPARE(window.currentFile, QStringLiteral("http://example.com/b.mp3"));
    QCOMPARE(playlist->currentTrackIndex(), 1);
}

void TestPlayback::testGaplessClearsStaleSuccessor() {
    WinampWindow window;
    window.shuffleOn = false;
    window.repeatOn = false;
    window.repeatTrack = false;

    PlaylistWindow *playlist = window.playlistWindow;
    playlist->addTrack("http://example.com/only.mp3");
    playlist->setCurrentTrackIndex(0);
    waSetSource(window.nextPlayer, QUrl(QStringLiteral("http://example.com/stale.mp3")));

    window.preloadNextTrack();
    QVERIFY(waSource(window.nextPlayer).isEmpty());

    playlist->addTrack("http://example.com/next.mp3");
    window.preloadNextTrack();
    QCOMPARE(waSource(window.nextPlayer).toString(), QStringLiteral("http://example.com/next.mp3"));

    window.shuffleOn = true;
    window.preloadNextTrack();
    QVERIFY(waSource(window.nextPlayer).isEmpty());
}

void TestPlayback::testSettingsWrite() {
    WinampWindow window;
    window.volume = 123;
    window.balance = -40;
    window.shuffleOn = true;
    window.repeatOn = true;

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ini = dir.filePath("winamp.ini");
    {
        QSettings s(ini, QSettings::IniFormat);
        window.writeSettings(s);
    }
    QSettings loaded(ini, QSettings::IniFormat);
    loaded.beginGroup("Playback");
    QCOMPARE(loaded.value("volume").toInt(), 123);
    QCOMPARE(loaded.value("balance").toInt(), -40);
    QCOMPARE(loaded.value("shuffle").toBool(), true);
    QCOMPARE(loaded.value("repeat").toBool(), true);
    loaded.endGroup();
}

void TestPlayback::testLocalPlaylistEnqueuesEveryEntry() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QDir(dir.path()).mkpath(QStringLiteral("sub"));
    QFile song(dir.filePath(QStringLiteral("b.mp3")));
    QVERIFY(song.open(QIODevice::WriteOnly));
    song.write("x");
    song.close();
    QFile nested(dir.filePath(QStringLiteral("sub/c.mp3")));
    QVERIFY(nested.open(QIODevice::WriteOnly));
    nested.write("y");
    nested.close();
    QFile pls(dir.filePath(QStringLiteral("list.pls")));
    QVERIFY(pls.open(QIODevice::WriteOnly));
    pls.write("[playlist]\n"
              "File1=http://example.com/a.mp3\n"
              "Title1=Nope\n"
              "File2=b.mp3\n"
              "File3=sub/c.mp3\n"
              "NumberOfEntries=3\n");
    pls.close();

    WinampWindow window;
    const auto started = std::make_shared<bool>(false);
    window.resolveLocalPlaylistFile(pls.fileName(), 0, window.playbackGeneration, started);
    QCOMPARE(window.playlistWindow->trackCount(), 3);
    QCOMPARE(window.playlistWindow->trackAt(0), QStringLiteral("http://example.com/a.mp3"));
    QCOMPARE(window.playlistWindow->trackAt(1), song.fileName());
    QCOMPARE(window.playlistWindow->trackAt(2), nested.fileName());
    QCOMPARE(window.playlistWindow->currentTrackIndex(), 0);
    QVERIFY(*started);
}

void TestPlayback::testPreviousMatchesNextWrap() {
    WinampWindow window;
    window.shuffleOn = false;
    window.repeatOn = false;
    PlaylistWindow *playlist = window.playlistWindow;
    playlist->addTrack(QStringLiteral("http://example.com/a.mp3"));
    playlist->addTrack(QStringLiteral("http://example.com/b.mp3"));
    playlist->addTrack(QStringLiteral("http://example.com/c.mp3"));
    playlist->setCurrentTrackIndex(0);

    window.playPrevious();
    QCOMPARE(playlist->currentTrackIndex(), 0);

    window.repeatOn = true;
    window.playPrevious();
    QCOMPARE(playlist->currentTrackIndex(), 2);

    window.repeatOn = false;
    playlist->setCurrentTrackIndex(2);
    window.playNext();
    QCOMPARE(playlist->currentTrackIndex(), 2);
    window.repeatOn = true;
    window.playNext();
    QCOMPARE(playlist->currentTrackIndex(), 0);

    window.shuffleOn = true;
    window.repeatOn = false;
    playlist->setCurrentTrackIndex(1);
    playlist->notePlayingTrack(QStringLiteral("http://example.com/b.mp3"));
    window.playPrevious();
    QVERIFY(playlist->currentTrackIndex() != 1);
    QVERIFY(playlist->currentTrackIndex() >= 0);
    QVERIFY(playlist->currentTrackIndex() < 3);
}

void TestPlayback::testRepeatCyclesOffAllOne() {
    WinampWindow window;
    // Stale repeat-one flag with repeat off used to make the next click
    // land on repeat-one. The cycle treats that as off.
    window.repeatOn = false;
    window.repeatTrack = true;

    window.cycleRepeat();
    QVERIFY(window.repeatOn);
    QVERIFY(!window.repeatTrack);

    window.cycleRepeat();
    QVERIFY(window.repeatOn);
    QVERIFY(window.repeatTrack);

    window.cycleRepeat();
    QVERIFY(!window.repeatOn);
    QVERIFY(!window.repeatTrack);

    window.cycleRepeat();
    QVERIFY(window.repeatOn);
    QVERIFY(!window.repeatTrack);
}

void TestPlayback::testCrossfadeOffStillGapless() {
    WinampWindow window;
    window.crossfadeOn = false;
    window.crossfadeSeconds = 3;
    window.shuffleOn = false;
    window.repeatOn = false;
    window.repeatTrack = false;
    PlaylistWindow *playlist = window.playlistWindow;
    playlist->addTrack(QStringLiteral("http://example.com/a.mp3"));
    playlist->addTrack(QStringLiteral("http://example.com/b.mp3"));
    playlist->setCurrentTrackIndex(0);
    playlist->notePlayingTrack(QStringLiteral("http://example.com/a.mp3"));
    QMediaPlayer *original = window.player;
    QMediaPlayer *preloaded = window.nextPlayer;
    waSetSource(preloaded, QUrl(QStringLiteral("http://example.com/b.mp3")));
    window.handleActiveMediaStatus(original, QMediaPlayer::EndOfMedia);
    QCOMPARE(window.player, preloaded);
    QVERIFY(!window.crossfadeActive);
    window.tickCrossfade();
    QVERIFY(!window.crossfadeActive);
}

void TestPlayback::testCrossfadeWouldStart() {
    WinampWindow window;
    window.shuffleOn = false;
    window.repeatOn = false;
    window.repeatTrack = false;
    window.crossfadeOn = false;
    window.crossfadeSeconds = 3;
    // Set the source directly: on Qt 6.8+ waSetSource() queues it behind any
    // load still in progress, which made this check timing-dependent.
    const QUrl next(QStringLiteral("http://example.com/next.mp3"));
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    waSourceGate().requests[window.nextPlayer].pending = false;
    window.nextPlayer->setSource(next);
#else
    waSetSource(window.nextPlayer, next);
#endif
    QVERIFY(waSource(window.nextPlayer).isValid());
    QVERIFY(!window.crossfadeWouldStart(100000, 102000));
    window.crossfadeOn = true;
    QVERIFY(window.crossfadeWouldStart(100000, 102000));
    QVERIFY(!window.crossfadeWouldStart(0, 102000));
    window.crossfadeSeconds = 0;
    QVERIFY(!window.crossfadeWouldStart(100000, 102000));
    window.crossfadeSeconds = 3;
    window.shuffleOn = true;
    QVERIFY(!window.crossfadeWouldStart(100000, 102000));
}

void TestPlayback::testManualNextSkipsCrossfade() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile a(dir.filePath(QStringLiteral("a.mp3")));
    QVERIFY(a.open(QIODevice::WriteOnly));
    a.write("a");
    a.close();
    QFile b(dir.filePath(QStringLiteral("b.mp3")));
    QVERIFY(b.open(QIODevice::WriteOnly));
    b.write("b");
    b.close();

    WinampWindow window;
    window.shuffleOn = false;
    window.repeatOn = false;
    window.crossfadeOn = true;
    window.crossfadeSeconds = 3;
    window.crossfadeActive = true;
    window.crossfadeOutGain = 0.2f;
    PlaylistWindow *playlist = window.playlistWindow;
    playlist->addTrack(a.fileName());
    playlist->addTrack(b.fileName());
    playlist->setCurrentTrackIndex(0);
    playlist->notePlayingTrack(a.fileName());
    window.playNext();
    QVERIFY(!window.crossfadeActive);
    QCOMPARE(window.crossfadeOutGain, 1.f);
    QCOMPARE(playlist->currentTrackIndex(), 1);
}

void TestPlayback::testEasyMoveAndCrossfadeSettings() {
    WinampWindow window;
    window.easyMove = true;
    window.crossfadeOn = true;
    window.crossfadeSeconds = 7;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ini = dir.filePath(QStringLiteral("winamp.ini"));
    {
        QSettings s(ini, QSettings::IniFormat);
        window.writeSettings(s);
    }
    QSettings loaded(ini, QSettings::IniFormat);
    loaded.beginGroup(QStringLiteral("WindowState"));
    QCOMPARE(loaded.value(QStringLiteral("easyMove")).toBool(), true);
    loaded.endGroup();
    loaded.beginGroup(QStringLiteral("Preferences"));
    QCOMPARE(loaded.value(QStringLiteral("crossfade")).toBool(), true);
    QCOMPARE(loaded.value(QStringLiteral("crossfadeSeconds")).toInt(), 7);
    loaded.endGroup();
}

void TestPlayback::testCueTrackBounds() {
    WinampWindow window;
    window.activeCueStartMs = 1000;
    window.activeCueEndMs = 5000;
    QCOMPARE(window.trackLengthMs(), qint64(4000));
    QVERIFY(!window.cueEndReached(4999));
    QVERIFY(window.cueEndReached(5000));
    window.seekDragPos = 1500;
    QCOMPARE(window.shownPosition(), qint64(1500));
    int key = 0;
    unsigned mods = 0;
    QVERIFY(GlobalHotkeys::parseSequence(QStringLiteral("Ctrl+Alt+P"), &key, &mods));
    QCOMPARE(key, int(Qt::Key_P));
    QCOMPARE(mods, 1u | 2u);
    GlobalHotkeys hotkeys;
    QVERIFY(hotkeys.availabilityNote().contains(QStringLiteral("MPRIS")));
    hotkeys.setBinding(GlobalHotkeys::PlayPause, false, QStringLiteral("Ctrl+Alt+P"));
    hotkeys.apply();
    QVERIFY(!hotkeys.portalActive());
    QVERIFY(!hotkeys.x11Active());
}

void TestPlayback::testMprisVolumeAndOpenUri() {
#if defined(QT_DBUS_LIB) && QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    WinampWindow window;
    QVERIFY(window.mprisPlayer);
    window.volume = 40;
    window.mprisPlayer->setVolume(1.0);
    QCOMPARE(window.volume, 255);
    QCOMPARE(window.getPluginVolume(), 255);
    window.applyVolume();
    QCOMPARE(window.volume, 255);
    QCOMPARE(window.mprisPlayer->volume(), 1.0);

    window.mprisPlayer->setVolume(0.0);
    QCOMPARE(window.volume, 0);

    const quint64 before = window.playbackGeneration;
    window.mprisPlayer->OpenUri(QStringLiteral("https://example.com/stream.mp3"));
    QVERIFY(window.playbackGeneration > before);
    QCOMPARE(window.pendingStreamUrl, QUrl(QStringLiteral("https://example.com/stream.mp3")));

    window.mprisPlayer->OpenUri(QStringLiteral("ftp://example.com/nope.mp3"));
    QCOMPARE(window.pendingStreamUrl, QUrl(QStringLiteral("https://example.com/stream.mp3")));
#else
    QSKIP("MPRIS is built for Qt 6 with DBus");
#endif
}

void TestPlayback::testStalePlaybackCallback() {
    WinampWindow window;
    const quint64 before = window.playbackGeneration;
    window.playUrl(QStringLiteral("http://example.test/a.mp3"));
    const quint64 firstRequest = window.playbackGeneration;
    QVERIFY(firstRequest > before);
    QVERIFY(window.playbackCallbackCurrent(firstRequest));

    window.playUrl(QStringLiteral("http://example.test/b.mp3"));
    QVERIFY(window.playbackGeneration > firstRequest);
    QVERIFY(!window.playbackCallbackCurrent(firstRequest));
    QVERIFY(window.playbackCallbackCurrent(window.playbackGeneration));
}

void TestPlayback::testStreamAnswers() {
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QByteArray answer, asked;
    connect(&server, &QTcpServer::newConnection, &server, [&] {
        QTcpSocket *socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
            asked = socket->readAll();
            socket->write(answer);
            socket->disconnectFromHost();
        });
    });
    const QString base = QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort());
    WinampWindow window;
    // The address check refuses this computer, so go in behind it.
    const auto ask = [&window](const QString &url) {
        window.streamName = "Jazz Corner";
        window.streamStage = WinampWindow::StreamAsking;
        window.currentFile = url;
        window.pendingStreamUrl = QUrl(url);
        window.startHttpStreamRequest(QUrl(url), ++window.playbackGeneration);
    };

    answer = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    ask(base + "gone");
    QTRY_COMPARE(window.metaTitle, QStringLiteral("Jazz Corner is off the air"));
    QVERIFY(!asked.contains("Mozilla")); // SHOUTcast would send it a web page
    QCOMPARE(window.streamStage, WinampWindow::StreamIdle);
    QVERIFY(waSource(window.player).isEmpty()); // so Play tries again

    // A link file with another type than its name says. Its address is checked too.
    answer = "HTTP/1.1 200 OK\r\nContent-Type: audio/x-mpegurl; charset=utf-8\r\nConnection: close\r\n\r\n"
             "#EXTM3U\nhttp://192.168.1.1/reboot\n";
    ask(base + "listen");
    QTRY_COMPARE(window.metaTitle, QStringLiteral("Jazz Corner cannot be found"));
    answer = "HTTP/1.1 200 OK\r\nContent-Type: audio/x-scpls\r\nConnection: close\r\n\r\n[playlist]\n";
    ask(base + "listen");
    QTRY_COMPARE(window.metaTitle, QStringLiteral("Jazz Corner has nothing to play"));

    server.close();
    ask(base + "down");
    QTRY_COMPARE(window.metaTitle, QStringLiteral("Jazz Corner is not answering"));

    // Stop gives up on a station that is still connecting.
    window.playUrl(QStringLiteral("http://example.test/live"));
    if (window.streamStage == WinampWindow::StreamAsking) {
        QVERIFY(window.metaTitle.startsWith("Connecting to "));
        window.stopPlayback();
    }
    QCOMPARE(window.streamStage, WinampWindow::StreamIdle);
    QVERIFY(!window.streamReply);
}

static QAction *findVideoAction(QMenu *menu, const QString &text) {
    for (QAction *action : menu->actions()) {
        if (action->text() == text)
            return action;
        if (action->menu()) {
            if (QAction *nested = findVideoAction(action->menu(), text))
                return nested;
        }
    }
    return nullptr;
}

void TestPlayback::testVideoWindowMenuState() {
    VideoWindow window;
    window.setNativeVideoSize(QSize(640, 480));
    QCOMPARE(window.sizePercent(), 100);
    QVERIFY(window.keepAspect());
    QVERIFY(!window.alwaysOnTop());

    QMenu *menu = window.createContextMenu();
    QVERIFY(findVideoAction(menu, QStringLiteral("Fullscreen\tAlt+Enter")));
    QVERIFY(findVideoAction(menu, QStringLiteral("Play/Pause")));
    QVERIFY(findVideoAction(menu, QStringLiteral("Stop")));
    QVERIFY(findVideoAction(menu, QStringLiteral("Previous")));
    QVERIFY(findVideoAction(menu, QStringLiteral("Next")));
    QVERIFY(findVideoAction(menu, QStringLiteral("Close")));

    int pauses = 0;
    int closes = 0;
    QObject::connect(&window, &VideoWindow::playPauseRequested, [&] { ++pauses; });
    QObject::connect(&window, &VideoWindow::closeRequested, [&] { ++closes; });

    findVideoAction(menu, QStringLiteral("50%"))->trigger();
    QCOMPARE(window.sizePercent(), 50);
    QCOMPARE(window.width(), 320 + VideoBmpLayout::leftW + VideoBmpLayout::rightW);
    QCOMPARE(window.height(), 240 + VideoBmpLayout::titleH + VideoBmpLayout::bottomH);

    findVideoAction(menu, QStringLiteral("200%"))->trigger();
    QCOMPARE(window.sizePercent(), 200);
    QCOMPARE(window.width(), 1280 + VideoBmpLayout::leftW + VideoBmpLayout::rightW);
    QCOMPARE(window.height(), 960 + VideoBmpLayout::titleH + VideoBmpLayout::bottomH);

    QAction *aspect = findVideoAction(menu, QStringLiteral("Keep aspect ratio"));
    QVERIFY(aspect->isChecked());
    aspect->trigger();
    QVERIFY(!window.keepAspect());

    QAction *top = findVideoAction(menu, QStringLiteral("Always on top"));
    QVERIFY(!top->isChecked());
    top->trigger();
    QVERIFY(window.alwaysOnTop());
    QVERIFY(window.windowFlags().testFlag(Qt::WindowStaysOnTopHint));

    findVideoAction(menu, QStringLiteral("Play/Pause"))->trigger();
    QCOMPARE(pauses, 1);
    findVideoAction(menu, QStringLiteral("Close"))->trigger();
    QCOMPARE(closes, 1);
    QVERIFY(!window.isVisible());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("winamp.conf")), QSettings::IniFormat);
    window.saveSettings(settings);
    settings.sync();
    VideoWindow restored;
    restored.setNativeVideoSize(QSize(640, 480));
    restored.loadSettings(settings);
    QCOMPARE(restored.sizePercent(), 200);
    QCOMPARE(restored.width(), 1280 + VideoBmpLayout::leftW + VideoBmpLayout::rightW);
    QVERIFY(!restored.keepAspect());
    QVERIFY(restored.alwaysOnTop());
    menu->deleteLater();
}

void TestPlayback::testVideoFrameSpritesAndFallback() {
    QPixmap video(QFINDTESTDATA("../skins/default/video.bmp"));
    QVERIFY(!video.isNull());
    QVERIFY(VideoBmpLayout::fits(video.size()));
    QCOMPARE(video.size(), QSize(234, 119));
    QCOMPARE(resolveVideoFrame(true, true), VideoFrameKind::VideoBmp);
    QCOMPARE(resolveVideoFrame(false, true), VideoFrameKind::Pledit);
    QCOMPARE(resolveVideoFrame(false, false), VideoFrameKind::None);
    QPixmap pledit(QFINDTESTDATA("../skins/default/Pledit.bmp"));
    QVERIFY(!pledit.isNull());
    QVERIFY(!VideoBmpLayout::fits(QSize()));
}

void TestPlayback::testSkippingDamagedSongsIsQuick() {
#if QT_VERSION < QT_VERSION_CHECK(6, 8, 0)
    QSKIP("Covers the media load queue, which only Qt 6.8 and newer use");
#endif
    QTemporaryDir dir;
    WinampWindow w;
    for (int i = 0; i < 20; ++i) {
        QFile damaged(dir.filePath(QString("%1.wav").arg(i)));
        QVERIFY(damaged.open(QIODevice::WriteOnly));
        w.playlistWindow->addTrack(damaged.fileName());
    }
    w.playlistWindow->setCurrentTrackIndex(0);
    w.playTrack(w.playlistWindow->trackAt(0));
    QElapsedTimer clock;
    clock.start();
    for (int i = 1; i < 20; ++i)
        w.playNext();
    QCOMPARE(w.playlistWindow->playingTrackIndex(), 19);
    QVERIFY2(clock.elapsed() < 4000, qPrintable(QString::number(clock.elapsed())));
}

void TestPlayback::testLibraryFrameSprites() {
    const QString skin = QFINDTESTDATA("../skins/default/gen.bmp").isEmpty()
        ? QFINDTESTDATA("../assets/gen.bmp") : QFINDTESTDATA("../skins/default/gen.bmp");
    const QImage sheet(skin);
    QVERIFY(!sheet.isNull());
    QVERIFY(GenBmpLayout::fits(sheet.size()));
    QVERIFY(!GenBmpLayout::fits(QSize()));
    const auto letters = GenBmpLayout::letters(sheet);
    QCOMPARE(letters.size(), 26);
    QCOMPARE(letters.first(), qMakePair(1, 6));

    WinampBitmaps::instance().gen = QPixmap::fromImage(sheet);
    WinampBitmaps::instance().genex = QPixmap(QFINDTESTDATA("../assets/genex.bmp"));
    MediaLibraryWindow library;
    library.refreshSkin();
    // The delimiter colour separates sprites and must never reach the screen,
    // whatever size the frame is tiled to.
    const QRgb delimiter = sheet.pixel(0, GenBmpLayout::glyphRow(true));
    const QList<QSize> sizes = {QSize(480, 240), QSize(620, 400), QSize(601, 333), QSize(800, 517)};
    for (const QSize &size : sizes) {
        library.resize(size);
        const QImage shot = library.grab().toImage();
        int leaked = 0;
        for (int y = 0; y < shot.height(); ++y)
            for (int x = 0; x < shot.width(); ++x)
                leaked += shot.pixel(x, y) == delimiter;
        QCOMPARE(leaked, 0);
    }
}

void TestPlayback::testFileDialogRemembersFolder() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    waRememberDir(kMediaDirKey, dir.path());
    QCOMPARE(waLastDir(kMediaDirKey), dir.path());
    waRememberDir(kMediaDirKey, QString());  // cancelled dialog
    QCOMPARE(waLastDir(kMediaDirKey), dir.path());
    waRememberDir(kMediaDirKey, dir.path() + "/gone");
    QVERIFY(QDir(waLastDir(kMediaDirKey)).exists());
}

void TestPlayback::testVideoStaysAttachedWhenAlwaysOnTop() {
    WinampWindow window;
    window.videoWindow->show();
    QVERIFY(window.videoWindow->windowHandle());
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QObject *before = window.player->videoOutput();
    QVERIFY(before);
    QCOMPARE(before, static_cast<QObject *>(window.videoWindow->getVideoWidget()));
#endif
    QMenu *menu = window.videoWindow->createContextMenu();
    QAction *top = findVideoAction(menu, QStringLiteral("Always on top"));
    QVERIFY(top);
    top->trigger();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QCOMPARE(window.player->videoOutput(), before);
#endif
    QVERIFY(window.videoWindow->alwaysOnTop());
    top->trigger();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QCOMPARE(window.player->videoOutput(), before);
#endif
    QVERIFY(!window.videoWindow->alwaysOnTop());
    menu->deleteLater();
}

// Skins without gen.bmp give the library their playlist's frame and colors.
void TestPlayback::testLibraryWearsOldSkins() {
    QTemporaryDir skin;
    QImage main(275, 116, QImage::Format_RGB32);
    main.fill(Qt::darkGreen);
    QVERIFY(main.save(skin.filePath("Main.bmp"), "BMP"));     // Windows skins mix upper and lower case
    QImage frame(280, 186, QImage::Format_RGB32);
    frame.fill(QColor("#a06030"));
    QVERIFY(frame.save(skin.filePath("PlEdit.BMP"), "BMP"));
    QFile list(skin.filePath("Pledit.Txt"));
    QVERIFY(list.open(QIODevice::WriteOnly));
    list.write("[Text]\r\nNormal = 00FF80\r\nNormalBG=#102030 ; blue\r\n");
    list.close();
    auto &bitmaps = WinampBitmaps::instance();
    const WinampBitmaps saved = bitmaps;
    const auto restore = qScopeGuard([&] { bitmaps = saved; });
    const SkinPlaylistColors colors = parsePleditTxt(skin.path());
    QCOMPARE(colors.normal, QColor("#00ff80"));
    QCOMPARE(colors.normBg, QColor("#102030"));

    QVERIFY(bitmaps.loadAll(skin.path()));
    QVERIFY(bitmaps.ownPledit && !bitmaps.ownGen);
    bitmaps.loadMissing(QFileInfo(QFINDTESTDATA("../skins/default/gen.bmp")).absolutePath());
    QVERIFY(!bitmaps.gen.isNull() && !bitmaps.ownGen);
    MediaLibraryWindow library;
    library.resize(600, 300);
    const QImage shot = library.grab().toImage();
    for (const QPoint &p : {QPoint(2, 100), QPoint(598, 100), QPoint(300, 298), QPoint(60, 4)})
        QCOMPARE(shot.pixelColor(p), QColor("#a06030"));

    // With a gen.bmp of its own, that is the frame
    QImage gen(194, 109, QImage::Format_RGB32);
    gen.fill(QColor("#304050"));
    QVERIFY(gen.save(skin.filePath("Gen.bmp"), "BMP"));
    QVERIFY(bitmaps.loadAll(skin.path()));
    QVERIFY(bitmaps.ownGen);
    library.refreshSkin();
    QCOMPARE(library.grab().toImage().pixelColor(2, 100), QColor("#304050"));
}

QTEST_MAIN(TestPlayback)
#include "test_playback.moc"
