// avs.h — Advanced Visualization Studio: engine process, presets and widgets
#pragma once

#include <QDialog>
#include <QElapsedTimer>
#include <QImage>
#include <QMouseEvent>
#include <QPointer>
#include <QProcess>
#include <QSet>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include "avs_protocol.h"

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QAudioBuffer>
#endif

class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QTreeWidget;

struct AvsPreset {
    QString path;
    QString group;  // folder shown in the preset list; empty for Winamp's own
    QString root;   // where the pictures it refers to are
    QString name() const;
};

// Runs the engine process and hands out its frames. Views register themselves,
// and the engine only runs while one of them is on screen and music plays.
class AvsPlayer : public QObject {
    Q_OBJECT
public:
    explicit AvsPlayer(QObject *parent = nullptr);
    ~AvsPlayer() override;

    // The engine is optional, so a build without it has no AVS.
    static bool installed();
    static QString userPresetDir();

    bool enabled() const { return active; }
    void setEnabled(bool enable);
    const QImage &frame() const { return pixels; }
    // Why there is no picture, when something is wrong.
    QString problem() const { return trouble; }

    const QVector<AvsPreset> &presets() const { return list; }
    int currentIndex() const { return index; }
    QString currentName() const;
    void play(int preset);
    void nextPreset();
    void previousPreset();
    void randomPreset();

    QStringList folders() const { return extraFolders; }
    int addFolder(const QString &dir);  // the number of presets found in it
    void removeFolder(const QString &dir);

    int changeSeconds() const { return seconds; }  // 0 = stay on one preset
    void setChangeSeconds(int value);
    bool randomOrder() const { return shuffled; }
    void setRandomOrder(bool on);
    int detail() const { return detailLevel; }  // 0 = low, 1 = normal, 2 = high
    void setDetail(int level);

    void addView(QWidget *view);
    // For a skin that paints the frames itself in a small display.
    void setSkinDisplay(QSize size, QWidget *skin) {
        skinDisplay = size;
        skinWindow = skin;
    }
    void fillMenu(QMenu *menu, QWidget *dialogParent);
    void browse(QWidget *parent);
    void chooseFolder(QWidget *parent);

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    void feed(const QAudioBuffer &buffer);
#endif

signals:
    void frameChanged();
    void enabledChanged();
    void presetChanged();
    void presetsChanged();

private:
    friend class TestPlayback;
    void loadPresets();
    void scan(const QString &dir, const QString &group);
    void save(const char *key, const QVariant &value) const;
    void tick();
    bool idle() const;
    void start();
    void stop();
    void readReply();
    void presetFailed();
    void step(int by);
    QSize renderSize() const;

    QVector<AvsPreset> list;
    int index = -1;
    QVector<int> history;       // presets to go back to
    QSet<QString> broken;       // presets that stopped the engine
    QStringList extraFolders;
    int seconds = 30;
    bool shuffled = true;
    int detailLevel = 1;

    bool active = false;
    bool pending = false;
    bool sendPreset = true;
    int failures = 0;           // in a row
    QString trouble;
    QString processRoot;
    QProcess *process = nullptr;
    QByteArray incoming;
    QImage pixels;
    QTimer timer;
    QElapsedTimer sent, shownFor;
    QVector<QPointer<QWidget>> views;
    QSize skinDisplay;
    QPointer<QWidget> skinWindow;
    QPointer<QDialog> browser;

    // The latest block of sound and when it arrived.
    QVector<float> left, right;
    int rate = 44100;
    QElapsedTimer heard;
};

// Shows the frames. Double-click for full screen, right-click for the menu.
class AvsDisplay : public QWidget {
    Q_OBJECT
public:
    explicit AvsDisplay(AvsPlayer *player, QWidget *parent = nullptr);
    void setShowsNames(bool on) { showsNames = on; }

signals:
    void fullScreenRequested();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override { event->accept(); }
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    AvsPlayer *avs;
    bool showsNames = false;
    QElapsedTimer named;
};

// The row of buttons below the picture in a skin's visualizer pane.
class AvsBar : public QWidget {
    Q_OBJECT
public:
    explicit AvsBar(AvsPlayer *player, QWidget *parent = nullptr);
    void setCompact(bool on);   // shorter captions, so that all buttons fit

signals:
    void toggled();
    void fullScreenRequested();

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void refresh();
    AvsPlayer *avs;
    QPushButton *toggle, *previous, *next, *random, *choose, *full;
    QLabel *name;
};

class AvsWindow : public QWidget {
    Q_OBJECT
public:
    explicit AvsWindow(AvsPlayer *player);
    // Esc leaves AVS altogether when full screen is all the user asked for.
    void openFullScreen();

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    void toggleFullScreen();
    AvsPlayer *avs;
    bool closeAfterFullScreen = false;
};

class AvsBrowser : public QDialog {
    Q_OBJECT
public:
    AvsBrowser(AvsPlayer *player, QWidget *parent);

private:
    void fill();
    void filter();
    void markCurrent();
    AvsPlayer *avs;
    QLineEdit *search;
    QTreeWidget *tree;
    QPushButton *remove;
};
