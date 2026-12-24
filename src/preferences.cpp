#include "preferences.h"
#include "bookmark_manager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QFormLayout>
#include <QGroupBox>
#include <QCheckBox>
#include <QComboBox>
#include <QSlider>
#include <QDir>
#include <QSettings>
#include <QColorDialog>
#include <QFileDialog>
#include "file_dialogs.h"
#include "constants.h"
#include "translator.h"
#include <QCoreApplication>
#include <QTreeWidget>
#include <QScrollArea>
#include <QScroller>
#include <QStackedWidget>
#include <QTreeWidgetItemIterator>
#include <QSpinBox>
#include <QKeySequenceEdit>
#include <QDesktopServices>
#include <QMessageBox>
#include <QTextStream>
#include <QStandardPaths>
#include <QUrl>
#include <QEvent>
#include <QPainter>
#include <QTimer>
#include <algorithm>
#include "app_theme.h"
#include "skin_list.h"
#include "winamp_bitmaps.h"

// The black display above the pages: the page's name in the skin's own bitmap
// font, and the spectrum of what is playing in its analyzer colors.
class DisplayStrip : public QWidget {
public:
    DisplayStrip(std::function<QVector<float>()> spectrum, QWidget *parent)
        : QWidget(parent), m_spectrum(std::move(spectrum)) {
        setFixedHeight(48);
        if (m_spectrum) {
            m_timer.callOnTimeout(this, [this] { step(); });
            m_timer.start(33);
        }
    }

    void setTitle(const QString &title) {
        m_title = title;
        setAccessibleName(title);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), visColors[0]);
        p.setPen(AppTheme::current().line());
        p.drawRect(rect().adjusted(0, 0, -1, -1));

        const QPixmap &font = WinampBitmaps::instance().text;
        const int scale = 3;
        if (!font.isNull() && bitmapFontCanRender(m_title)) {
            // Only the letters: the font's own background differs from skin to skin.
            QImage sheet = font.toImage().convertToFormat(QImage::Format_ARGB32);
            const QRgb back = sheet.pixel(142, 2);
            const QImage mask = sheet.createMaskFromColor(back, Qt::MaskOutColor);
            sheet.setAlphaChannel(mask);
            int x = 14;
            for (const QChar ch : m_title) {
                p.drawImage(QRect(x, (height() - 6 * scale) / 2, 5 * scale, 6 * scale), sheet,
                            QRect(getTextCharPos(ch), QSize(5, 6)));
                x += 5 * scale;
            }
        } else {
            p.setPen(visColors[12]);
            p.drawText(rect().adjusted(14, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, m_title);
        }

        const int left = width() - 14 - kBars * 8, bottom = height() - 8;
        for (int i = 0; i < kBars; ++i) {
            for (int row = 0; row < 16; ++row) {
                const bool lit = row < qRound(m_level[i] * 16);
                if (lit) p.fillRect(left + i * 8, bottom - row * 2 - 2, 6, 2, visColors[17 - row]);
                else if (row % 4 == 0) p.fillRect(left + i * 8 + 2, bottom - row * 2 - 2, 2, 2, visColors[1]);
            }
        }
    }

private:
    static constexpr int kBars = 19;

    void step() {
        const QVector<float> now = m_spectrum();
        bool changed = false;
        for (int i = 0; i < kBars; ++i) {
            const float target = i < now.size() ? qBound(0.0f, now[i], 1.0f) : 0.0f;
            const float next = qMax(target, m_level[i] - 0.05f);
            changed |= next != m_level[i];
            m_level[i] = next;
        }
        if (changed) update();
        // Without music, only look now and then whether it started.
        const int wait = changed || !now.isEmpty() ? 33 : 250;
        if (m_timer.interval() != wait) m_timer.start(wait);
    }

    std::function<QVector<float>()> m_spectrum;
    QString m_title;
    float m_level[kBars] = {};
    QTimer m_timer;
};

// Puts the parts of each row that is too wide for the page below each other.
static void stackWideRows(QWidget *page, int room) {
    for (QWidget *child : page->findChildren<QWidget *>()) child->ensurePolished();
    const auto rows = page->findChildren<QHBoxLayout *>();
    for (auto it = rows.crbegin(); it != rows.crend(); ++it) { // the inner ones first
        QHBoxLayout *row = *it;
        if (row->minimumSize().width() <= room) continue;
        for (int i = row->count() - 1; i >= 0; --i)
            if (row->itemAt(i)->spacerItem()) delete row->takeAt(i);
        row->setDirection(QBoxLayout::TopToBottom);
    }
}

PreferencesDialog::PreferencesDialog(QWidget *parent, const PreferencesInitialState &state) : QDialog(parent), initState(state) {
        setWindowTitle("Winamp Preferences");
        const QSize usual(700, 480);
        waSizeWindow(this, QSize(840, 580), usual);
        // On a small screen the list of pages becomes a drop-down, and the pages scroll.
        const bool small = minimumSize() != usual;

        treeWidget = new QTreeWidget(this);
        treeWidget->setFixedWidth(200);
        treeWidget->setHeaderHidden(true);
        treeWidget->setIndentation(16);
        stackedWidget = new QStackedWidget(this);
        auto *strip = new DisplayStrip(state.spectrum, this);

        auto *pageCombo = new QComboBox(this);
        const auto addPage = [&](QTreeWidgetItem *parent, const QString &label, QWidget *page) {
            if (page->layout()) page->layout()->setContentsMargins(2, 2, 2, 2);
            if (small) {
                auto *area = new QScrollArea(this);
                area->setFrameShape(QFrame::NoFrame);
                area->setWidgetResizable(true);
                area->setWidget(page);
                QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
                page = area;
            }
            pageCombo->addItem((parent ? "    " : "") + label);
            auto *item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(treeWidget);
            item->setText(0, label);
            item->setData(0, Qt::UserRole, stackedWidget->addWidget(page));
            return item;
        };

        // The order of Winamp 5 on Windows
        QTreeWidgetItem *general = addPage(nullptr, "General Preferences", createGeneralPage());
        addPage(general, "File Types", createFileTypesPage());
        addPage(general, "Playlist", createPlaylistPrefsPage());
        addPage(general, "Playback", createPlaybackPage());
        addPage(general, "Language", createLanguagePage());
        addPage(general, "Global Hotkeys", createHotkeysPage());
        addPage(general, "Bookmarks", createBookmarksPage());
        addPage(nullptr, "Skins", createSkinsPage());
        QTreeWidgetItem *plugins = addPage(nullptr, "Plug-ins", createPluginsPage());
        addPage(plugins, "Visualization", createVisualizationPage());
        treeWidget->expandAll();

        connect(treeWidget, &QTreeWidget::currentItemChanged, this, [this, strip, pageCombo](QTreeWidgetItem *current) {
            if (!current) return;
            stackedWidget->setCurrentIndex(current->data(0, Qt::UserRole).toInt());
            strip->setTitle(current->text(0));
            pageCombo->setCurrentIndex(stackedWidget->currentIndex());
        });
        connect(pageCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int page) {
            for (QTreeWidgetItemIterator it(treeWidget); *it; ++it)
                if ((*it)->data(0, Qt::UserRole).toInt() == page) treeWidget->setCurrentItem(*it);
        });
        treeWidget->setVisible(!small);
        strip->setVisible(!small);
        pageCombo->setVisible(small);
        const auto wanted = treeWidget->findItems(state.openPage, Qt::MatchExactly | Qt::MatchRecursive);
        treeWidget->setCurrentItem(wanted.isEmpty() || state.openPage.isEmpty() ? general : wanted.first());

        auto *version = new QLabel(QString(small ? "Winamp SE %1, build %2" : "Winamp %1, Steventechno Edition, build %2")
                                       .arg(QLatin1String(kWinampVersion), QLatin1String(kEditionBuild)), this);
        version->setObjectName("faded");
        auto *closeBtn = new QPushButton("Close", this);
        connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

        auto *right = new QVBoxLayout;
        right->setSpacing(10);
        right->addWidget(strip);
        right->addWidget(pageCombo);
        right->addWidget(stackedWidget, 1);
        auto *columns = new QHBoxLayout;
        columns->setSpacing(12);
        columns->addWidget(treeWidget);
        columns->addLayout(right, 1);
        auto *bottom = new QHBoxLayout;
        bottom->addWidget(version);
        bottom->addStretch();
        bottom->addWidget(closeBtn);
        auto *all = new QVBoxLayout(this);
        all->setContentsMargins(12, 12, 12, 12);
        all->setSpacing(12);
        all->addLayout(columns, 1);
        all->addLayout(bottom);

        waApplyTheme(this);
        if (small)
            for (auto *area : stackedWidget->findChildren<QScrollArea *>(QString(), Qt::FindDirectChildrenOnly))
                stackWideRows(area->widget(), width() - 50);
    }

void PreferencesDialog::changeEvent(QEvent *event) {
        QDialog::changeEvent(event);
        if (event->type() == QEvent::ApplicationPaletteChange) waApplyTheme(this);
    }

QWidget *PreferencesDialog::createGeneralPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);

        QCheckBox *aotCheck = new QCheckBox("Always on top", page);
        aotCheck->setChecked(initState.alwaysOnTop);
        QCheckBox *trayCheck = new QCheckBox("Show in system tray", page);
        trayCheck->setChecked(initState.showInTray);
        QCheckBox *minToTrayCheck = new QCheckBox("Minimize to system tray", page);
        minToTrayCheck->setChecked(initState.minimizeToTray);
        QCheckBox *notifyCheck = new QCheckBox("Show song change notifications", page);
        notifyCheck->setChecked(initState.showNotifications);
        QCheckBox *tooltipCheck = new QCheckBox("Show tooltips", page);
        tooltipCheck->setChecked(initState.showTooltips);
        QCheckBox *snapCheck = new QCheckBox("Snap windows together", page);
        snapCheck->setChecked(initState.snapWindows);

        QHBoxLayout *snapDistLayout = new QHBoxLayout();
        snapDistLayout->addWidget(new QLabel("Snap distance:"));
        QSpinBox *snapDistSpin = new QSpinBox(page);
        snapDistSpin->setRange(1, 50);
        snapDistSpin->setValue(initState.snapDistance);
        snapDistSpin->setSuffix(" px");
        snapDistLayout->addWidget(snapDistSpin);
        snapDistLayout->addStretch();

        QCheckBox *dsizeCheck = new QCheckBox("Double size mode", page);
        dsizeCheck->setChecked(initState.doubleSize);
        QCheckBox *splashCheck = new QCheckBox("Show splash screen on startup", page);
        splashCheck->setChecked(QSettings(QDir::homePath() + "/.config/winamp/winamp.conf", QSettings::IniFormat)
                                     .value("showSplashScreen", true).toBool());

        QHBoxLayout *lookRow = new QHBoxLayout();
        lookRow->addWidget(new QLabel("Colors of this window and the menus:"));
        QComboBox *lookCombo = new QComboBox(page);
        lookCombo->addItem("Same as the desktop", "system");
        lookCombo->addItem("Same as the classic skin", "skin");
        lookCombo->addItem("Winamp dark", "dark");
        lookCombo->addItem("Winamp light", "light");
        lookCombo->setCurrentIndex(qMax(0, lookCombo->findData(
            QSettings(configPath(), QSettings::IniFormat).value(kLookKey, "system"))));
        lookRow->addWidget(lookCombo);
        lookRow->addStretch();
        layout->addLayout(lookRow);
        connect(lookCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, lookCombo] {
            QSettings(configPath(), QSettings::IniFormat).setValue(kLookKey, lookCombo->currentData());
            // After the combo box has finished with its own event
            QTimer::singleShot(0, this, [this] {
                waApplyTheme(this);
                populatePlugins();
            });
        });

        layout->addWidget(aotCheck);
        layout->addWidget(trayCheck);
        layout->addWidget(minToTrayCheck);
        layout->addWidget(notifyCheck);
        layout->addWidget(tooltipCheck);
        layout->addWidget(snapCheck);
        layout->addLayout(snapDistLayout);
        layout->addWidget(dsizeCheck);
        layout->addWidget(splashCheck);
        layout->addStretch();

        connect(aotCheck, &QCheckBox::toggled, this, [this](bool v) { emit settingChanged("aot", v); });
        connect(trayCheck, &QCheckBox::toggled, this, [this](bool v) { emit settingChanged("showTray", v); });
        connect(minToTrayCheck, &QCheckBox::toggled, this, [this](bool v) { emit settingChanged("minToTray", v); });
        connect(notifyCheck, &QCheckBox::toggled, this, [this](bool v) { emit settingChanged("showNotifications", v); });
        connect(tooltipCheck, &QCheckBox::toggled, this, [this](bool v) { emit settingChanged("showTooltips", v); });
        connect(snapCheck, &QCheckBox::toggled, this, [this](bool v) { emit settingChanged("snapWindows", v); });
        connect(snapDistSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int v) { emit settingChanged("snapDistance", v); });
        connect(dsizeCheck, &QCheckBox::toggled, this, [this](bool v) { emit settingChanged("doubleSize", v); });
        // Splash-screen preference only matters at next startup, so it's persisted immediately
        // (like the language picker) rather than routed through the live settingChanged pipeline.
        connect(splashCheck, &QCheckBox::toggled, this, [](bool v) {
            QSettings settings(QDir::homePath() + "/.config/winamp/winamp.conf", QSettings::IniFormat);
            settings.setValue("showSplashScreen", v);
        });

        return page;
    }

QWidget *PreferencesDialog::createFileTypesPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);

        QLabel *desc = new QLabel("Configure which file types Winamp handles.\n"
                                  "On Linux, .desktop file registration is used.", page);
        desc->setWordWrap(true);
        layout->addWidget(desc);

        QPushButton *registerBtn = new QPushButton("Register File Types", page);
        connect(registerBtn, &QPushButton::clicked, this, [this]() {
            // Create .desktop file for Winamp
            QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation) + "/winamp.desktop";
            QFile file(desktopPath);
            // An AppImage is not on the PATH, so name the file itself.
            QString program = qEnvironmentVariable("APPIMAGE", "winamp");
            program.replace("\\", "\\\\\\\\");
            for (const char *special : {"\"", "`", "$"})
                program.replace(special, QString("\\\\") + special);
            program.replace("%", "%%");
            if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QTextStream out(&file);
                out << "[Desktop Entry]\n"
                    << "Type=Application\n"
                    << "Name=Winamp - Linux (Steventechno Edition)\n"
                    << "Comment=Winamp Media Player for Linux\n"
                    << "Exec=\"" << program << "\" %F\n"
                    << "MimeType=audio/mpeg;audio/x-wav;audio/flac;audio/ogg;audio/aac;audio/mp4;\n"
                    << "Categories=AudioVideo;Audio;Player;\n"
                    << "Terminal=false\n";
                file.close();
                QMessageBox::information(this, "File Types", "Desktop file created at:\n" + desktopPath);
            }
        });
        layout->addWidget(registerBtn, 0, Qt::AlignLeft);
        layout->addStretch();
        return page;
    }

QWidget *PreferencesDialog::createTitlesPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);
        layout->addWidget(new QLabel("<b>Title Formatting</b>"));
        layout->addSpacing(10);

        QLabel *desc = new QLabel("Advanced title formatting string.\nUse metadata fields to customize how track titles appear.", page);
        desc->setWordWrap(true);
        layout->addWidget(desc);

        QLineEdit *fmtEdit = new QLineEdit(page);
        fmtEdit->setText("%artist% - %title%");
        fmtEdit->setPlaceholderText("[%artist% - ]$if2(%title%,$filepart(%filename%))");
        layout->addWidget(new QLabel("Title format:"));
        layout->addWidget(fmtEdit);

        QCheckBox *showNums = new QCheckBox("Show track numbers in playlist", page);
        showNums->setChecked(true);
        QCheckBox *zeroPad = new QCheckBox("Zero-pad track numbers", page);
        layout->addWidget(showNums);
        layout->addWidget(zeroPad);
        layout->addStretch();
        return page;
    }

QWidget *PreferencesDialog::createLanguagePage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);
        
        QLabel *infoLabel = new QLabel(
            "Select your preferred language for the Winamp interface.\n"
            "Language packs are loaded from ~/.winamp/lang/ directory."
        );
        infoLabel->setWordWrap(true);
        layout->addWidget(infoLabel);
        
        layout->addSpacing(10);
        
        QHBoxLayout *langLayout = new QHBoxLayout();
        langLayout->addWidget(new QLabel("Language:"));
        
        QComboBox *langCombo = new QComboBox(page);
        
        // Language map
        QMap<QString, QString> langNames;
        langNames["en"] = "English";
        langNames["de"] = "Deutsch (German)";
        langNames["es"] = "Español (Spanish)";
        langNames["fr"] = "Français (French)";
        langNames["pt"] = "Português (Portuguese)";
        langNames["ru"] = "Русский (Russian)";
        langNames["ja"] = "日本語 (Japanese)";
        langNames["zh"] = "中文 (Chinese)";
        
        // Add available languages
        QStringList availableLangs = Translator::instance().getAvailableLanguages();
        for (const QString &code : availableLangs) {
            QString name = langNames.contains(code) ? langNames[code] : code.toUpper();
            langCombo->addItem(name, code);
        }
        
        // Select current language
        QString currentLang = Translator::instance().getCurrentLanguage();
        int currentIdx = langCombo->findData(currentLang);
        if (currentIdx >= 0) {
            langCombo->setCurrentIndex(currentIdx);
        }
        
        langLayout->addWidget(langCombo);
        langLayout->addStretch();
        layout->addLayout(langLayout);
        
        layout->addSpacing(10);
        
        QLabel *noteLabel = new QLabel(
            "<i>Note: Winamp must be restarted for language changes to take effect.</i>"
        );
        noteLabel->setWordWrap(true);
        layout->addWidget(noteLabel);
        
        // Save language preference on change
        connect(langCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [langCombo](int index) {
            QString langCode = langCombo->itemData(index).toString();
            QSettings settings(QDir::homePath() + "/.config/winamp/winamp.conf", QSettings::IniFormat);
            settings.setValue("language", langCode);
        });
        
        layout->addStretch();
        return page;
    }

QWidget *PreferencesDialog::createSkinsPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);

        skinListWidget = new QListWidget(page);
        skinPreview = new QLabel(page);
        skinPreview->setObjectName("preview");
        skinPreview->setFixedSize(300, 200);
        skinPreview->setAlignment(Qt::AlignCenter);
        skinInfo = new QLabel(page);
        skinInfo->setWordWrap(true);
        skinHint = new QLabel("Winamp's own Bento is not included. If you have it as a zip, add it with Install skin.", page);
        skinHint->setObjectName("faded");
        skinHint->setWordWrap(true);

        QHBoxLayout *row = new QHBoxLayout();
        QVBoxLayout *side = new QVBoxLayout();
        side->addWidget(skinPreview);
        side->addWidget(skinInfo);
        side->addStretch();
        side->addWidget(skinHint);
        row->addWidget(skinListWidget, 1);
        row->addLayout(side);
        layout->addLayout(row, 1);

        QHBoxLayout *btnRow = new QHBoxLayout();
        QPushButton *installBtn = new QPushButton("Install skin...", page);
        QPushButton *moreBtn = new QPushButton("Get more skins", page);
        QPushButton *openDirBtn = new QPushButton("Open skins folder", page);
        btnRow->addWidget(installBtn);
        btnRow->addWidget(moreBtn);
        btnRow->addWidget(openDirBtn);
        btnRow->addStretch();
        layout->addLayout(btnRow);

        connect(installBtn, &QPushButton::clicked, this, [this] {
            const QString file = waOpenFileName(this, "Install skin", kSkinFileFilter, kSkinDirKey);
            if (file.isEmpty()) return;
            QString error;
            const QString path = installSkin(file, &error);
            if (path.isEmpty()) {
                QMessageBox::warning(this, "Install skin", error);
                return;
            }
            chooseSkin(path);
        });
        connect(moreBtn, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl(kMoreSkinsUrl)); });
        connect(openDirBtn, &QPushButton::clicked, this,
                [] { QDesktopServices::openUrl(QUrl::fromLocalFile(userSkinsDir())); });

        populateSkins();
        connect(skinListWidget, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
            if (item) showSkinPreview(item);
        });
        // As on Windows, one click changes the skin. The arrow keys only preview, Enter applies.
        const auto apply = [this](QListWidgetItem *item) {
            const QString path = item->data(Qt::UserRole).toString();
            if (!path.isEmpty() && path != savedSkin()) chooseSkin(path);
        };
        connect(skinListWidget, &QListWidget::itemClicked, this, apply);
        connect(skinListWidget, &QListWidget::itemActivated, this, apply);
        return page;
    }

QString PreferencesDialog::savedSkin() const {
        return QSettings(configPath(), QSettings::IniFormat).value("skin").toString();
    }

// The player keeps its skin when it cannot use the new one, so the list is
// filled again from what it saved.
void PreferencesDialog::chooseSkin(const QString &path) {
        emit skinChanged(path);
        QTimer::singleShot(0, this, [this] {
            waApplyTheme(this);
            populateSkins();
        });
    }

void PreferencesDialog::showSkinPreview(QListWidgetItem *item) {
        const QString path = item->data(Qt::UserRole).toString();
        if (path.isEmpty()) return;
        const QDir dir(resolveSkinForLoad(path));
        const bool modern = isModernSkinDir(dir.absolutePath());
        QPixmap picture = modern ? skinImage({dir.absolutePath()}, "screenshot.png")
                                 : classicSkinPicture(dir.absolutePath());
        if (modern && picture.isNull()) picture = skinImage({dir.absolutePath()}, "screenshot.jpg");
        if (picture.isNull()) {
            skinPreview->setPixmap(QPixmap());
            skinPreview->setText("No preview");
        } else {
            const double ratio = devicePixelRatioF();
            picture = picture.scaled(skinPreview->size() * ratio - QSize(16, 16), Qt::KeepAspectRatio,
                                     Qt::SmoothTransformation);
            picture.setDevicePixelRatio(ratio);
            skinPreview->setPixmap(picture);
        }
        skinInfo->setText(QString("<b>%1</b><br>%2").arg(item->text().toHtmlEscaped(),
                                                         modern ? "Modern skin" : "Classic skin"));
    }

QWidget *PreferencesDialog::createPlaybackPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);

        QGroupBox *priorityGroup = new QGroupBox("Priority", page);
        QVBoxLayout *priLayout = new QVBoxLayout(priorityGroup);
        QComboBox *priorityCombo = new QComboBox(page);
        priorityCombo->addItems({"Idle", "Lowest", "Below Normal", "Normal", "Above Normal", "Highest"});
        priorityCombo->setCurrentIndex(initState.playbackPriority);
        priLayout->addWidget(new QLabel("Playback thread priority:"));
        priLayout->addWidget(priorityCombo);
        layout->addWidget(priorityGroup);

        QGroupBox *advGroup = new QGroupBox("Advanced", page);
        QVBoxLayout *advLayout = new QVBoxLayout(advGroup);
        QCheckBox *stopAfterCheck = new QCheckBox("Stop after current track", page);
        stopAfterCheck->setChecked(initState.stopAfterCurrent);
        QCheckBox *alwaysContinue = new QCheckBox("Continue playback on startup", page);
        alwaysContinue->setChecked(initState.continuePlaybackOnStartup);
        QCheckBox *fadeOnStop = new QCheckBox("Fade on stop/pause", page);
        fadeOnStop->setChecked(initState.fadeOnStopPause);
        QCheckBox *crossfade = new QCheckBox("Crossfade to the next track", page);
        crossfade->setChecked(initState.crossfadeOn);
        QSpinBox *crossfadeSeconds = new QSpinBox(page);
        crossfadeSeconds->setRange(0, 10);
        crossfadeSeconds->setValue(qBound(0, initState.crossfadeSeconds, 10));
        crossfadeSeconds->setSuffix(" s");
        QHBoxLayout *crossfadeRow = new QHBoxLayout();
        crossfadeRow->addWidget(crossfade);
        crossfadeRow->addWidget(crossfadeSeconds);
        crossfadeRow->addStretch();
        advLayout->addWidget(stopAfterCheck);
        advLayout->addWidget(alwaysContinue);
        advLayout->addWidget(fadeOnStop);
        advLayout->addLayout(crossfadeRow);
        layout->addWidget(advGroup);

        connect(stopAfterCheck, &QCheckBox::toggled, this, [this](bool v) { emit settingChanged("stopAfterCurrent", v); });
        connect(priorityCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int idx) { emit settingChanged("playbackPriority", idx); });
        connect(alwaysContinue, &QCheckBox::toggled, this,
            [this](bool v) { emit settingChanged("continuePlaybackOnStartup", v); });
        connect(fadeOnStop, &QCheckBox::toggled, this,
            [this](bool v) { emit settingChanged("fadeOnStopPause", v); });
        connect(crossfade, &QCheckBox::toggled, this,
            [this](bool v) { emit settingChanged("crossfade", v); });
        connect(crossfadeSeconds, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int v) { emit settingChanged("crossfadeSeconds", v); });

        layout->addStretch();
        return page;
    }

QWidget *PreferencesDialog::createHotkeysPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);
        QLabel *note = new QLabel(initState.hotkeyNote, page);
        note->setWordWrap(true);
        layout->addWidget(note);
        const struct { const char *id; const char *label; } rows[] = {
            {"play-pause", "Play / Pause"},
            {"stop", "Stop"},
            {"next", "Next"},
            {"previous", "Previous"},
            {"volume-up", "Volume up"},
            {"volume-down", "Volume down"},
            {"show-hide", "Show / Hide"},
        };
        for (int i = 0; i < 7; ++i) {
            QHBoxLayout *row = new QHBoxLayout();
            auto *check = new QCheckBox(QString::fromUtf8(rows[i].label), page);
            const bool enabled = i < initState.hotkeyEnabled.size() && initState.hotkeyEnabled[i];
            check->setChecked(enabled);
            auto *edit = new QKeySequenceEdit(page);
            if (i < initState.hotkeySequence.size())
                edit->setKeySequence(QKeySequence(initState.hotkeySequence[i]));
            row->addWidget(check);
            row->addWidget(edit);
            layout->addLayout(row);
            const QString id = QString::fromUtf8(rows[i].id);
            connect(check, &QCheckBox::toggled, this, [this, id](bool v) {
                emit settingChanged(QStringLiteral("hotkey:") + id + QStringLiteral(":enabled"), v);
            });
            connect(edit, &QKeySequenceEdit::keySequenceChanged, this, [this, id](const QKeySequence &seq) {
                emit settingChanged(QStringLiteral("hotkey:") + id + QStringLiteral(":sequence"),
                                    seq.toString(QKeySequence::PortableText));
            });
        }
        layout->addStretch();
        return page;
    }

QWidget *PreferencesDialog::createPlaylistPrefsPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);

        QGroupBox *fontGroup = new QGroupBox("Font", page);
        QVBoxLayout *fontLayout = new QVBoxLayout(fontGroup);
        QCheckBox *customFont = new QCheckBox("Use custom playlist font", page);
        customFont->setChecked(initState.useCustomPlaylistFont);
        QComboBox *fontCombo = new QComboBox(page);
        fontCombo->addItems({"Courier New", "Tahoma", "Arial", "Verdana", "Segoe UI", "DejaVu Sans Mono"});
        int fontIdx = fontCombo->findText(initState.playlistFontFamily);
        fontCombo->setCurrentIndex(fontIdx >= 0 ? fontIdx : 0);
        QSpinBox *fontSizeSpin = new QSpinBox(page);
        fontSizeSpin->setRange(6, 24);
        fontSizeSpin->setValue(initState.playlistFontSize);
        fontSizeSpin->setSuffix(" pt");
        fontLayout->addWidget(customFont);
        QHBoxLayout *fontRow = new QHBoxLayout();
        fontRow->addWidget(fontCombo);
        fontRow->addWidget(fontSizeSpin);
        fontLayout->addLayout(fontRow);
        layout->addWidget(fontGroup);

        QCheckBox *recycleBin = new QCheckBox("Send removed files to playlist recycle bin", page);
        recycleBin->setChecked(initState.playlistRecycleBin);
        QCheckBox *showNumbers = new QCheckBox("Show track numbers in playlist", page);
        showNumbers->setChecked(initState.showTrackNumbers);
        layout->addWidget(recycleBin);
        layout->addWidget(showNumbers);
        layout->addStretch();

        connect(customFont, &QCheckBox::toggled, this,
            [this](bool v) { emit settingChanged("useCustomPlaylistFont", v); });
        connect(fontCombo, &QComboBox::currentTextChanged, this,
            [this](const QString &family) { emit settingChanged("playlistFontFamily", family); });
        connect(fontSizeSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int size) { emit settingChanged("playlistFontSize", size); });
        connect(recycleBin, &QCheckBox::toggled, this,
            [this](bool v) { emit settingChanged("playlistRecycleBin", v); });
        connect(showNumbers, &QCheckBox::toggled, this,
            [this](bool v) { emit settingChanged("showTrackNumbers", v); });

        return page;
    }

QWidget *PreferencesDialog::createBookmarksPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);

        QListWidget *bmList = new QListWidget(page);
        auto &mgr = BookmarkManager::instance();
        for (const auto &bm : mgr.bookmarks) {
            bmList->addItem(bm.title + " — " + bm.path);
        }

        QHBoxLayout *btnRow = new QHBoxLayout();
        QPushButton *addBtn = new QPushButton("Add...", page);
        QPushButton *removeBtn = new QPushButton("Remove", page);
        connect(addBtn, &QPushButton::clicked, this, [this, bmList]() {
            QString path = waOpenFileName(this, "Add Bookmark",
                "Audio Files (*.mp3 *.wav *.flac *.ogg *.m4a);;All Files (*)");
            if (!path.isEmpty()) {
                QString title = QFileInfo(path).baseName();
                BookmarkManager::instance().addBookmark(title, path);
                bmList->addItem(title + " — " + path);
            }
        });
        connect(removeBtn, &QPushButton::clicked, this, [bmList]() {
            int row = bmList->currentRow();
            if (row >= 0) {
                BookmarkManager::instance().removeBookmark(row);
                delete bmList->takeItem(row);
            }
        });
        btnRow->addWidget(addBtn);
        btnRow->addWidget(removeBtn);
        btnRow->addStretch();

        layout->addWidget(bmList);
        layout->addLayout(btnRow);
        return page;
    }

QWidget *PreferencesDialog::createVisualizationPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);

        QGroupBox *saGroup = new QGroupBox("Spectrum Analyzer", page);
        QVBoxLayout *saLayout = new QVBoxLayout(saGroup);

        QHBoxLayout *falloffRow = new QHBoxLayout();
        falloffRow->addWidget(new QLabel("Analyzer falloff speed:"));
        QComboBox *falloffCombo = new QComboBox(page);
        falloffCombo->addItems({"Slow", "Medium", "Fast", "Fastest"});
        falloffCombo->setCurrentIndex(initState.saFalloffSpeed);
        falloffRow->addWidget(falloffCombo);
        saLayout->addLayout(falloffRow);

        QHBoxLayout *peakRow = new QHBoxLayout();
        peakRow->addWidget(new QLabel("Peak falloff speed:"));
        QComboBox *peakCombo = new QComboBox(page);
        peakCombo->addItems({"Slow", "Medium", "Fast", "Fastest"});
        peakCombo->setCurrentIndex(initState.saPeakFalloffSpeed);
        peakRow->addWidget(peakCombo);
        saLayout->addLayout(peakRow);

        QCheckBox *peaksCheck = new QCheckBox("Show peak dots", page);
        peaksCheck->setChecked(initState.showPeakDots);
        saLayout->addWidget(peaksCheck);

        layout->addWidget(saGroup);

        connect(falloffCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int idx) { emit settingChanged("saFalloff", idx); });
        connect(peakCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int idx) { emit settingChanged("saPeakFalloff", idx); });
        connect(peaksCheck, &QCheckBox::toggled, this,
            [this](bool v) { emit settingChanged("saPeaks", v); });

        layout->addStretch();
        return page;
    }

QWidget *PreferencesDialog::createPluginsPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *layout = new QVBoxLayout(page);

        QLabel *desc = new QLabel(
            "Python plugins are loaded from <b>~/.config/winamp/plugins/</b><br>"
            "Each .py file that defines <code>on_winamp_start(api)</code> is a plugin.<br>"
            "Restart Winamp after making changes.", page);
        desc->setWordWrap(true);
        desc->setTextFormat(Qt::RichText);
        layout->addWidget(desc);
        layout->addSpacing(5);

        pluginListWidget = new QListWidget(page);
        pluginListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
        populatePlugins();
        layout->addWidget(pluginListWidget, 1);

        // Status label
        QLabel *statusLabel = new QLabel("", page);
        statusLabel->setObjectName("faded");
        layout->addWidget(statusLabel);

        // Button row
        QHBoxLayout *btnRow = new QHBoxLayout();

        QPushButton *enableBtn = new QPushButton("Enable/Disable", page);
        QPushButton *configBtn = new QPushButton("Configure", page);
        QPushButton *addBtn = new QPushButton("Add...", page);
        QPushButton *removeBtn = new QPushButton("Remove", page);
        QPushButton *refreshBtn = new QPushButton("Refresh", page);
        QPushButton *openDirBtn = new QPushButton("Open Folder", page);

        btnRow->addWidget(enableBtn);
        btnRow->addWidget(configBtn);
        btnRow->addWidget(addBtn);
        btnRow->addWidget(removeBtn);
        btnRow->addWidget(refreshBtn);
        btnRow->addWidget(openDirBtn);
        layout->addLayout(btnRow);

        QString pluginDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/winamp/plugins";

        // Enable/Disable toggle
        connect(enableBtn, &QPushButton::clicked, this, [this, statusLabel, pluginDir]() {
            QListWidgetItem *item = pluginListWidget->currentItem();
            if (!item) return;
            QString filename = item->data(Qt::UserRole).toString();
            QString filepath = pluginDir + "/" + filename;
            QString disabledPath = filepath + ".disabled";

            if (filename.endsWith(".disabled")) {
                // Re-enable: rename from .py.disabled to .py
                QString enabledPath = filepath.chopped(9); // strip .disabled
                if (QFile::rename(filepath, enabledPath)) {
                    statusLabel->setText("Enabled: " + QFileInfo(enabledPath).fileName() + " (restart to apply)");
                    populatePlugins();
                }
            } else {
                // Disable: rename from .py to .py.disabled
                if (QFile::rename(filepath, disabledPath)) {
                    statusLabel->setText("Disabled: " + filename + " (restart to apply)");
                    populatePlugins();
                }
            }
        });

        // Configure — open associated .json config or the .py file itself
        connect(configBtn, &QPushButton::clicked, this, [this, statusLabel, pluginDir]() {
            QListWidgetItem *item = pluginListWidget->currentItem();
            if (!item) return;
            QString filename = item->data(Qt::UserRole).toString();
            // Strip .disabled suffix if present
            QString baseName = filename;
            if (baseName.endsWith(".disabled")) baseName.chop(9);
            QString stem = QFileInfo(baseName).completeBaseName();

            // Look for a matching .json config file
            QString jsonPath = pluginDir + "/" + stem + ".json";
            QString pyPath = pluginDir + "/" + filename;

            if (QFile::exists(jsonPath)) {
                QDesktopServices::openUrl(QUrl::fromLocalFile(jsonPath));
                statusLabel->setText("Opened config: " + stem + ".json");
            } else {
                // Fall back to opening the .py file
                QDesktopServices::openUrl(QUrl::fromLocalFile(pyPath));
                statusLabel->setText("Opened script: " + filename + " (no .json config found)");
            }
        });

        // Add — copy a .py file into the plugins directory
        connect(addBtn, &QPushButton::clicked, this, [this, statusLabel, pluginDir]() {
            QString srcFile = QFileDialog::getOpenFileName(this, "Add Python Plugin",
                QDir::homePath(), "Python Plugins (*.py);;All Files (*)");
            if (srcFile.isEmpty()) return;

            QString destFile = pluginDir + "/" + QFileInfo(srcFile).fileName();
            if (QFile::exists(destFile)) {
                statusLabel->setText("Error: " + QFileInfo(srcFile).fileName() + " already exists");
                return;
            }
            if (QFile::copy(srcFile, destFile)) {
                statusLabel->setText("Added: " + QFileInfo(srcFile).fileName() + " (restart to load)");
                populatePlugins();
            } else {
                statusLabel->setText("Error: failed to copy plugin file");
            }
        });

        // Remove — delete the plugin file
        connect(removeBtn, &QPushButton::clicked, this, [this, statusLabel, pluginDir]() {
            QListWidgetItem *item = pluginListWidget->currentItem();
            if (!item) return;
            QString filename = item->data(Qt::UserRole).toString();
            QString filepath = pluginDir + "/" + filename;

            if (QFile::remove(filepath)) {
                statusLabel->setText("Removed: " + filename);
                populatePlugins();
            } else {
                statusLabel->setText("Error: could not remove " + filename);
            }
        });

        // Refresh — rescan the plugins directory
        connect(refreshBtn, &QPushButton::clicked, this, [this, statusLabel]() {
            populatePlugins();
            statusLabel->setText("Plugin list refreshed");
        });

        // Open plugins folder
        connect(openDirBtn, &QPushButton::clicked, this, [pluginDir]() {
            QDir().mkpath(pluginDir);
            QDesktopServices::openUrl(QUrl::fromLocalFile(pluginDir));
        });

        return page;
    }

void PreferencesDialog::populatePlugins() {
        if (!pluginListWidget) return;
        pluginListWidget->clear();

        QString pluginDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/winamp/plugins";
        QDir dir(pluginDir);
        if (!dir.exists()) {
            dir.mkpath(".");
            return;
        }

        // List both .py (enabled) and .py.disabled (disabled) files
        QStringList filters;
        filters << "*.py" << "*.py.disabled";
        QStringList files = dir.entryList(filters, QDir::Files, QDir::Name);

        for (const QString &filename : files) {
            // Internal host script must never appear in the user plugin list
            if (filename == QLatin1String("winamp_plugin_host.py")
                || filename.startsWith(QLatin1String("winamp_plugin_host."))) {
                continue;
            }

            bool disabled = filename.endsWith(".disabled");
            QString displayName = filename;
            if (disabled) {
                displayName = filename.chopped(9); // strip .disabled
            }

            // Try to read a description from the first docstring or comment
            QString desc = "";
            QFile f(dir.absoluteFilePath(filename));
            if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                QTextStream in(&f);
                // Read first few lines looking for a comment or docstring
                for (int i = 0; i < 5 && !in.atEnd(); ++i) {
                    QString line = in.readLine().trimmed();
                    if (line.startsWith("#") && !line.startsWith("#!")) {
                        desc = line.mid(1).trimmed();
                        if (desc.startsWith("-")) desc = desc.mid(1).trimmed();
                        break;
                    }
                }
                f.close();
            }

            // Check if a .json config exists
            QString stem = QFileInfo(displayName).completeBaseName();
            bool hasConfig = QFile::exists(pluginDir + "/" + stem + ".json");

            QString label = displayName;
            if (!desc.isEmpty()) label += "  —  " + desc;
            if (disabled) label += "  [DISABLED]";
            if (hasConfig) label += "  [⚙]";

            QListWidgetItem *item = new QListWidgetItem(label);
            item->setData(Qt::UserRole, filename); // store real filename
            if (disabled) item->setForeground(AppTheme::current().faded());
            pluginListWidget->addItem(item);
        }
    }

void PreferencesDialog::populateSkins() {
        const QSignalBlocker quiet(skinListWidget);
        skinListWidget->clear();
        const QVector<SkinEntry> skins = availableSkins();
        const int active = activeSkinIndex(skins, savedSkin());
        bool haveBento = false;
        for (int i = 0; i < skins.size(); ++i) {
            const SkinEntry &skin = skins[i];
            if (i == 0 || skins[i - 1].modern != skin.modern) {
                auto *heading = new QListWidgetItem(skin.modern ? "Modern skins" : "Classic skins", skinListWidget);
                heading->setFlags(Qt::NoItemFlags);
            }
            auto *item = new QListWidgetItem(skin.name, skinListWidget);
            item->setData(Qt::UserRole, skin.path);
            haveBento |= skin.modern && skin.name.contains("Bento", Qt::CaseInsensitive);
            if (i == active) {
                skinListWidget->setCurrentItem(item);
                showSkinPreview(item);
            }
        }
        skinHint->setVisible(!haveBento);
    }
