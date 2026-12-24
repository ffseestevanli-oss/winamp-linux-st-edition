// preferences.h — Winamp Preferences Dialog
#pragma once

#include <QDialog>
#include <QVariant>
#include <QVector>
#include <QString>
#include <functional>

class QTreeWidget;
class QStackedWidget;
class QListWidget;
class QSettings;
class QTreeWidgetItem;
class QListWidgetItem;
class QLabel;

// Snapshot of the app's actual current settings, used to initialize the dialog's controls so
// they reflect reality instead of hardcoded defaults every time the dialog is opened.
struct PreferencesInitialState {
    bool alwaysOnTop = false;
    bool showInTray = true;
    bool minimizeToTray = false;
    bool showNotifications = true;
    bool showTooltips = true;
    bool snapWindows = true;
    int snapDistance = 25;
    bool doubleSize = false;
    int playbackPriority = 3; // combo index: 0=Idle .. 5=Highest, 3=Normal
    bool stopAfterCurrent = false;
    bool continuePlaybackOnStartup = false;
    bool fadeOnStopPause = false;
    bool crossfadeOn = false;
    int crossfadeSeconds = 3;
    QVector<bool> hotkeyEnabled;
    QVector<QString> hotkeySequence;
    QString hotkeyNote;
    bool useCustomPlaylistFont = false;
    QString playlistFontFamily = "Courier New";
    int playlistFontSize = 8;
    bool playlistRecycleBin = false;
    bool showTrackNumbers = true;
    int saFalloffSpeed = 1;     // 0=Slow, 1=Medium, 2=Fast, 3=Fastest
    int saPeakFalloffSpeed = 1;
    bool showPeakDots = true;
    QString openPage;           // name of the page to start on
    std::function<QVector<float>()> spectrum; // levels from 0 to 1, for the display strip
};

class PreferencesDialog : public QDialog {
    Q_OBJECT
public:
    PreferencesDialog(QWidget *parent = nullptr, const PreferencesInitialState &state = PreferencesInitialState());

signals:
    void skinChanged(const QString &skinPath);
    void settingChanged(const QString &key, const QVariant &value);

protected:
    void changeEvent(QEvent *event) override;

private:
    QTreeWidget *treeWidget;
    QStackedWidget *stackedWidget;
    QListWidget *pluginListWidget = nullptr;
    QListWidget *skinListWidget = nullptr;
    QLabel *skinPreview = nullptr;
    QLabel *skinInfo = nullptr;
    QLabel *skinHint = nullptr;
    PreferencesInitialState initState;

    QWidget *createGeneralPage();
    QWidget *createFileTypesPage();
    QWidget *createTitlesPage();
    QWidget *createLanguagePage();
    QWidget *createSkinsPage();
    QWidget *createPlaybackPage();
    QWidget *createHotkeysPage();
    QWidget *createPlaylistPrefsPage();
    QWidget *createBookmarksPage();
    QWidget *createVisualizationPage();
    QWidget *createPluginsPage();
    void populatePlugins();
    void populateSkins();
    QString savedSkin() const;
    void chooseSkin(const QString &path);
    void showSkinPreview(QListWidgetItem *item);
};
