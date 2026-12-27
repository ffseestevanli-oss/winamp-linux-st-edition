// ripper_panel.cpp — the Stream Ripper under the station list
#include "ripper_panel.h"
#include "constants.h"

#include <QBoxLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPainter>
#include <QRadioButton>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QTreeWidget>
#include <QUrl>

namespace {

QString defaultFolder() {
    const QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    return (music.isEmpty() ? QDir::homePath() : music) + QStringLiteral("/StreamRipper");
}

QString shortPath(const QString &path) {
    const QString home = QDir::homePath();
    return path == home || path.startsWith(home + '/') ? '~' + path.mid(home.size()) : path;
}

QString songsText(int count, const char *what) {
    return QStringLiteral("%1 %2%3").arg(count).arg(QLatin1String(what), QLatin1String(count == 1 ? "" : "s"));
}

// A label that gives way when there is no room, and shows the rest as a tip
class ShortLabel : public QLabel {
public:
    explicit ShortLabel(Qt::TextElideMode mode, QWidget *parent = nullptr) : QLabel(parent), m_mode(mode) {
        setTextFormat(Qt::PlainText);
        setMinimumWidth(1);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setPen(palette().color(QPalette::WindowText));
        p.setFont(font());
        const QString shown = fontMetrics().elidedText(text(), m_mode, width());
        p.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, shown);
        const QString tip = shown == text() ? QString() : text();
        if (toolTip() != tip) setToolTip(tip);
    }

private:
    Qt::TextElideMode m_mode;
};

} // namespace

QString RipperPanel::styleSheet() {
    return QStringLiteral(
        "#ripper { background: @list; border: 1px solid @line; }"
        "#ripper QLabel, #ripper QCheckBox, #ripper QRadioButton { color: @text; background: transparent; }"
        "#ripper #ripScroll, #ripper #ripOptions { background: transparent; }"
        "#ripper #ripName { font-size: 14px; font-weight: bold; }"
        "#ripper #ripClock { font-size: 16px; font-weight: bold; }"
        "#ripper QTreeView { border: none; border-top: 1px solid @line; }"
        "#ripper QLineEdit, #ripper QComboBox { background: @list; color: @text; border: 1px solid @line; padding: 2px 4px; }"
        "#ripper QComboBox QAbstractItemView { background: @list; color: @text; selection-background-color: @selection;"
        " selection-color: @picked; }"
        "#ripper QCheckBox::indicator, #ripper QRadioButton::indicator { width: 10px; height: 10px;"
        " border: 1px solid @text; background: @list; }"
        "#ripper QRadioButton::indicator { border-radius: 5px; }"
        "#ripper QCheckBox::indicator:checked { background: @text; }"
        "#ripper QRadioButton::indicator:checked { background: qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5,"
        " stop:0 @text, stop:0.55 @text, stop:0.7 @list, stop:1 @list); }"
        "#ripper QRadioButton:disabled { color: @faint; }"
        "#ripper QRadioButton::indicator:disabled { border-color: @faint; }"
        "#ripRecord, #ripStop { background: #b3200f; color: #ffffff; font-weight: bold; border: 1px solid #ff9a8a;"
        " padding: 3px 14px; }"
        "#ripRecord:hover, #ripStop:hover { background: #d12a16; }"
        "#ripRecord:pressed, #ripStop:pressed { background: #7a1408; }"
        "#ripRecord:disabled { background: #4a2a26; color: #c0a8a4; border-color: #7a5a55; }");
}

RipperPanel::RipperPanel(QWidget *parent)
    : QWidget(parent), m_ripper(new StreamRipper(this)), m_probe(new StationStream(this)) {
    setObjectName("ripper");
    setAttribute(Qt::WA_StyledBackground);

    m_lamp = new QLabel;
    m_name = new ShortLabel(Qt::ElideRight);
    m_name->setObjectName("ripName");
    m_line = new ShortLabel(Qt::ElideRight);
    m_clock = new QLabel;
    m_clock->setObjectName("ripClock");
    m_clock->setAlignment(Qt::AlignRight);
    m_size = new QLabel;
    m_size->setAlignment(Qt::AlignRight);
    m_record = new QPushButton("Record");
    m_record->setObjectName("ripRecord");
    m_stop = new QPushButton("Stop");
    m_stop->setObjectName("ripStop");
    m_open = new SkinButton("Open folder");
    m_play = new SkinButton("Play recording");
    m_again = new SkinButton("New recording");
    m_finished = new QWidget;
    auto *finished = new QHBoxLayout(m_finished);
    finished->setContentsMargins(0, 0, 0, 0);
    finished->setSpacing(4);
    for (QPushButton *button : {m_open, m_play, m_again}) finished->addWidget(button);

    auto *words = new QVBoxLayout;
    words->setSpacing(1);
    words->addWidget(m_name);
    words->addWidget(m_line);
    auto *numbers = new QVBoxLayout;
    numbers->setSpacing(0);
    numbers->addWidget(m_clock);
    numbers->addWidget(m_size);
    auto *top = new QHBoxLayout;
    top->setSpacing(8);
    top->addWidget(m_lamp);
    top->addLayout(words, 1);
    top->addLayout(numbers);
    top->addWidget(m_record);
    top->addWidget(m_stop);
    m_head = new QHBoxLayout;
    m_head->setSpacing(6);
    m_head->addLayout(top, 1);
    m_head->addWidget(m_finished);

    const QSettings settings(configPath(), QSettings::IniFormat);
    m_folder = new QLineEdit(shortPath(settings.value("StreamRipper/folder", defaultFolder()).toString()));
    m_folder->setMinimumWidth(120);
    m_tail = new ShortLabel(Qt::ElideRight);
    m_browse = new SkinButton("Browse...");
    m_songs = new QRadioButton("One file per song");
    m_long = new QRadioButton("One long file");
    m_keep = new QCheckBox("Keep cut-off songs");
    m_keep->setToolTip("The first and the last song, which began before the recording or went on after it");
    m_listen = new QCheckBox("Play the station while recording");
    m_until = new QComboBox;
    m_until->addItem("when I press Stop", 0);
    m_until->addItem("after 30 minutes", 1800);
    m_until->addItem("after 1 hour", 3600);
    m_until->addItem("after 2 hours", 7200);
    (settings.value("StreamRipper/perSong", true).toBool() ? m_songs : m_long)->setChecked(true);
    m_keep->setChecked(settings.value("StreamRipper/keepCut", true).toBool());
    m_listen->setChecked(settings.value("StreamRipper/listen", true).toBool());
    m_until->setCurrentIndex(qMax(0, m_until->findData(settings.value("StreamRipper/seconds", 0).toInt())));
    m_saveTo = new QLabel("Save to");
    m_saveAs = new QLabel("Save as");
    m_stopLabel = new QLabel("Stop");

    m_options = new QWidget;
    m_grid = new QGridLayout(m_options);
    m_grid->setContentsMargins(0, 0, 0, 0);
    m_grid->setHorizontalSpacing(10);
    m_grid->setVerticalSpacing(6);
    // Scrolls in a window that is too low for all of them.
    m_scroll = new QScrollArea;
    m_scroll->setObjectName("ripScroll");
    m_options->setObjectName("ripOptions");
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setWidget(m_options);

    m_files = new QTreeWidget;
    m_files->setColumnCount(3);
    m_files->setHeaderHidden(true);
    m_files->setRootIsDecorated(false);
    m_files->setUniformRowHeights(true);
    m_files->setSelectionMode(QAbstractItemView::NoSelection);
    m_files->setFocusPolicy(Qt::NoFocus);
    m_files->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_files->header()->setStretchLastSection(false);
    m_files->header()->setMinimumSectionSize(20);
    m_files->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_path = new ShortLabel(Qt::ElideMiddle);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 7, 8, 7);
    layout->setSpacing(7);
    layout->addLayout(m_head);
    layout->addWidget(m_scroll);
    layout->addWidget(m_files);
    layout->addWidget(m_path);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    for (QPushButton *button : findChildren<QPushButton *>()) button->setFocusPolicy(Qt::NoFocus);

    m_probeSoon.setSingleShot(true);
    m_probeSoon.setInterval(700);
    connect(&m_probeSoon, &QTimer::timeout, this, &RipperPanel::probe);
    connect(m_probe, &StationStream::opened, this, [this](const QString &type, bool titles) {
        m_probe->close();
        m_silent = !titles || type.contains(QLatin1String("ogg")) || type.contains(QLatin1String("flac"));
        refresh();
    });

    connect(m_record, &QPushButton::clicked, this, &RipperPanel::record);
    connect(m_stop, &QPushButton::clicked, m_ripper, &StreamRipper::stop);
    connect(m_again, &QPushButton::clicked, m_ripper, &StreamRipper::clear);
    connect(m_browse, &QPushButton::clicked, this, &RipperPanel::browse);
    connect(m_open, &QPushButton::clicked, this, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_ripper->folder()));
    });
    connect(m_play, &QPushButton::clicked, this, [this] {
        QStringList files;
        for (const StreamRipper::File &file : m_ripper->files()) {
            if (file.state == StreamRipper::File::Saved) files << file.path;
        }
        if (!files.isEmpty()) emit playRequested(files);
    });
    connect(m_folder, &QLineEdit::editingFinished, this, [this] {
        m_folder->setText(shortPath(folder()));
        save();
    });
    for (QAbstractButton *button : std::initializer_list<QAbstractButton *>{m_songs, m_keep, m_listen})
        connect(button, &QAbstractButton::clicked, this, [this] { save(); refresh(); });
    connect(m_long, &QAbstractButton::clicked, this, [this] { save(); refresh(); });
    connect(m_until, QOverload<int>::of(&QComboBox::activated), this, [this] { save(); });
    connect(m_ripper, &StreamRipper::changed, this, &RipperPanel::refresh);
    connect(m_ripper, &StreamRipper::ticked, this, &RipperPanel::refreshTime);
    arrange();
    refresh();
}

QString RipperPanel::folder() const {
    QString path = m_folder->text().trimmed();
    if (path == QLatin1String("~") || path.startsWith(QLatin1String("~/"))) path = QDir::homePath() + path.mid(1);
    // A name alone would land wherever the player was started.
    if (path.isEmpty()) path = defaultFolder();
    return QDir::cleanPath(QDir(QDir::homePath()).absoluteFilePath(path));
}

void RipperPanel::save() const {
    QSettings settings(configPath(), QSettings::IniFormat);
    settings.setValue("StreamRipper/folder", folder());
    settings.setValue("StreamRipper/perSong", m_songs->isChecked());
    settings.setValue("StreamRipper/keepCut", m_keep->isChecked());
    settings.setValue("StreamRipper/listen", m_listen->isChecked());
    settings.setValue("StreamRipper/seconds", m_until->currentData().toInt());
}

void RipperPanel::browse() {
    QString from = folder();
    while (!QDir(from).exists() && from != QDir::rootPath()) from = QFileInfo(from).path();
    const QString chosen = QFileDialog::getExistingDirectory(this, "Save recordings to", from);
    if (chosen.isEmpty()) return;
    m_folder->setText(shortPath(chosen));
    save();
}

void RipperPanel::setStation(const StreamRipper::Station &station, const QString &format) {
    if (station.url == m_station.url && station.name == m_station.name) return;
    m_station = station;
    m_format = format;
    m_silent = false;
    m_probed.clear();
    m_probe->close();
    // Another station means that the last recording has been seen.
    if (!station.url.isEmpty() && m_ripper->state() == StreamRipper::Done) m_ripper->clear();
    if (isVisible() && !station.url.isEmpty()) m_probeSoon.start();
    refresh();
}

void RipperPanel::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (m_probed.isEmpty() && !m_station.url.isEmpty()) m_probeSoon.start();
}

void RipperPanel::probe() {
    if (!isVisible() || m_ripper->state() != StreamRipper::Idle || m_station.url.isEmpty()) return;
    m_probed = m_station.url;
    m_probe->open(QUrl(m_station.url));
}

void RipperPanel::record() {
    if (m_station.url.isEmpty()) return;
    m_probeSoon.stop();
    m_probe->close();
    save();
    StreamRipper::Options options;
    options.folder = folder();
    options.perSong = m_songs->isChecked();
    options.keepCut = m_keep->isChecked();
    options.seconds = m_until->currentData().toInt();
    m_ripper->start(m_station, options);
    if (m_listen->isChecked()) emit listenRequested(m_station.url, m_station.name);
}

void RipperPanel::setButtonLook(const SkinButtonLook &look) {
    for (SkinButton *button : {m_browse, m_open, m_play, m_again}) button->setLook(look);
    refresh();
}

void RipperPanel::setCompact(bool on) {
    if (on == m_compact) return;
    m_compact = on;
    arrange();
    refresh();
}

void RipperPanel::arrange() {
    while (QLayoutItem *item = m_grid->takeAt(0)) {
        if (QLayout *row = item->layout()) {
            while (QLayoutItem *inner = row->takeAt(0)) delete inner;
        }
        delete item;
    }
    m_head->setDirection(m_compact ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    m_options->setMinimumWidth(0);
    const auto row = [](std::initializer_list<QWidget *> widgets, int stretch = -1) {
        auto *box = new QHBoxLayout;
        box->setSpacing(12);
        int i = 0;
        for (QWidget *widget : widgets) box->addWidget(widget, i++ == stretch ? 1 : 0);
        if (stretch < 0) box->addStretch(1);
        return box;
    };
    int line = 0;
    m_grid->addWidget(m_saveTo, line, 0);
    m_folder->setMaximumWidth(m_compact ? QWIDGETSIZE_MAX : 210);
    if (m_compact) {
        m_grid->addLayout(row({m_folder, m_browse}, 0), line++, 1);
        m_grid->addWidget(m_saveAs, line, 0);
        m_grid->addWidget(m_songs, line++, 1);
        m_grid->addWidget(m_long, line++, 1);
        m_grid->addWidget(m_keep, line++, 1);
        m_grid->addWidget(m_stopLabel, line, 0);
        m_grid->addLayout(row({m_until}), line++, 1);
        m_grid->addWidget(m_listen, line++, 1);
    } else {
        auto *where = new QHBoxLayout;
        where->setSpacing(4);
        where->addWidget(m_folder, 2);
        where->addWidget(m_tail, 3);
        where->addWidget(m_browse);
        m_grid->addLayout(where, line++, 1);
        m_grid->addWidget(m_saveAs, line, 0);
        m_grid->addLayout(row({m_songs, m_long, m_keep}), line++, 1);
        m_grid->addWidget(m_stopLabel, line, 0);
        m_grid->addLayout(row({m_until, m_listen}), line++, 1);
    }
    m_grid->setColumnStretch(1, 1);
    m_tail->setVisible(!m_compact);
    // A narrow window shows the panel in place of the stations, see RadioView::fitRipper().
    setSizePolicy(QSizePolicy::Preferred, m_compact ? QSizePolicy::Expanding : QSizePolicy::Fixed);
    fitOptions();
}

void RipperPanel::fitOptions() {
    m_scroll->setMinimumHeight(m_compact ? 0 : m_options->sizeHint().height());
}

QString RipperPanel::clockText(double seconds) {
    const int s = int(seconds);
    return QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'));
}

QPixmap RipperPanel::lamp(int side) const {
    const qreal scale = devicePixelRatioF();
    QPixmap pixmap(QSize(side, side) * scale);
    pixmap.setDevicePixelRatio(scale);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const StreamRipper::State state = m_ripper->state();
    const bool away = state == StreamRipper::Lost || state == StreamRipper::Connecting;
    const QColor fill = away ? QColor(0xff, 0xd2, 0x3a) : m_ripper->isLive() ? QColor(0xff, 0x3b, 0x24) : QColor(0x6a, 0x22, 0x1a);
    p.setBrush(fill);
    p.setPen(QPen(fill.lighter(150), side >= 12 ? 1.5 : 1));
    p.drawEllipse(QRectF(1, 1, side - 2, side - 2));
    return pixmap;
}

void RipperPanel::refresh() {
    using R = StreamRipper;
    const R::State state = m_ripper->state();
    const bool live = m_ripper->isLive();
    const bool idle = state == R::Idle;
    const bool chosen = !m_station.url.isEmpty();
    m_lamp->setPixmap(lamp(15));
    m_record->setVisible(idle);
    m_record->setEnabled(chosen);
    m_stop->setVisible(live);
    m_clock->setVisible(live);
    m_size->setVisible(live);
    m_finished->setVisible(state == R::Done);
    m_scroll->setVisible(idle);
    m_files->setVisible(!idle);
    m_path->setVisible(!idle && !m_ripper->folder().isEmpty());

    if (idle) {
        m_name->setText(chosen ? "Record " + m_station.name : QStringLiteral("Stream Ripper"));
        m_line->setText(!m_ripper->error().isEmpty() ? m_ripper->error()
                        : !chosen ? QStringLiteral("Choose a station to record")
                        : m_silent ? QStringLiteral("This station sends no song titles, so it becomes one long file")
                        : (m_format.isEmpty() ? QStringLiteral("Saved") : m_format + ", saved") + " exactly as the station sends it");
        m_songs->setEnabled(!m_silent);
        m_keep->setVisible(!m_silent && m_songs->isChecked());
        m_long->setText(m_silent ? "One long file" : "One long file with a song list");
        m_tail->setText(chosen ? QStringLiteral("/%1/Date_Time/").arg(R::safeName(m_station.name)) : QString());
    } else {
        const QString name = m_ripper->station().name;
        m_name->setText(state == R::Done ? "Saved " + name : name);
        int whole = 0, cut = 0, leftOut = 0, failed = 0;
        for (const R::File &file : m_ripper->files()) {
            if (file.state == R::File::Failed) ++failed;
            else if (file.state == R::File::LeftOut) ++leftOut;
            else if (file.cut) ++cut;
            else ++whole;
        }
        QString line;
        switch (state) {
        case R::Connecting: line = "Connecting..."; break;
        case R::Lost: line = "Connection lost. Trying again, and everything so far is saved."; break;
        case R::Saving: line = "Writing the tags..."; break;
        case R::Recording:
            line = !m_ripper->nowPlaying().isEmpty() ? "Now: " + m_ripper->nowPlaying()
                 : m_ripper->hasTitles() ? QStringLiteral("Waiting for the song title")
                                         : QStringLiteral("No song titles from this station");
            break;
        default:
            if (m_ripper->perSong()) {
                line = songsText(whole, "whole song");
                if (cut > 0) line += QStringLiteral(" and %1 cut off").arg(cut);
                if (leftOut > 0) line += QStringLiteral(", left out %1 cut off").arg(leftOut);
                line += ". ";
            }
            line += clockText(m_ripper->seconds()) + ", "
                  + QLocale().formattedDataSize(m_ripper->bytes(), 1, QLocale::DataSizeSIFormat);
            if (failed > 0) line = songsText(failed, "file") + " could not be finished. " + line;
            if (!m_ripper->error().isEmpty()) line = m_ripper->error() + ". " + line;
        }
        m_line->setText(line);
        if (!m_ripper->folder().isEmpty()) m_path->setText("In " + shortPath(m_ripper->folder()) + '/');
        m_play->setEnabled(whole + cut > 0);
    }
    fitOptions();
    fillFiles();
    refreshTime();
}

void RipperPanel::refreshTime() {
    m_clock->setText(clockText(m_ripper->seconds()));
    m_size->setText(QLocale().formattedDataSize(m_ripper->bytes(), 1, QLocale::DataSizeSIFormat));
    if (m_ripper->isLive() && !m_ripper->files().isEmpty() && m_files->topLevelItemCount() > 0) {
        const int s = int(m_ripper->files().last().seconds);
        m_files->topLevelItem(0)->setText(1, QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0')));
    }
    emit changed();
}

void RipperPanel::fillFiles() {
    using R = StreamRipper;
    const QVector<R::File> &files = m_ripper->files();
    const bool cue = !m_ripper->isLive() && !m_ripper->cueFile().isEmpty() && !files.isEmpty();
    const int count = files.size() + (cue ? 1 : 0);
    while (m_files->topLevelItemCount() > count) delete m_files->takeTopLevelItem(count);
    while (m_files->topLevelItemCount() < count) {
        auto *item = new QTreeWidgetItem(m_files);
        item->setFlags(Qt::ItemIsEnabled);
        item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    }
    const QFontMetrics text(m_files->font());
    m_files->setColumnWidth(1, text.horizontalAdvance(QStringLiteral("000:00")) + 10);
    m_files->setColumnWidth(2, text.horizontalAdvance(QStringLiteral("Left out, cut off")) + 22);
    // At most five rows, and the list scrolls from there.
    const int row = count > 0 ? m_files->sizeHintForRow(0) : text.height() + 4;
    m_files->setMinimumHeight(row * (m_compact ? 1 : 3) + 4); // in a low window
    m_files->setMaximumHeight(m_compact ? QWIDGETSIZE_MAX : row * 5 + 4);
    for (int i = 0; i < files.size(); ++i) {
        // The newest song is on top while it records.
        const R::File &file = files[m_ripper->isLive() ? files.size() - 1 - i : i];
        const QString title = !m_ripper->perSong() ? m_ripper->station().name
            : QStringLiteral("%1 %2").arg(file.number, 2, 10, QLatin1Char('0')).arg(file.title.isEmpty() ? m_ripper->station().name : file.title);
        const bool ready = file.state == R::File::Saved || file.state == R::File::Failed;
        static const char *const states[] = {"Recording", "Saving", "Saved", "Left out", "Not finished"};
        QTreeWidgetItem *item = m_files->topLevelItem(i);
        item->setText(0, ready ? QFileInfo(file.path).fileName() : title);
        item->setToolTip(0, item->text(0));
        const int s = int(file.seconds);
        item->setText(1, QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0')));
        item->setText(2, QStringLiteral("   ") + QLatin1String(states[file.state]) + (file.cut ? ", cut off" : ""));
    }
    if (cue) {
        QTreeWidgetItem *item = m_files->topLevelItem(count - 1);
        item->setText(0, QFileInfo(m_ripper->cueFile()).fileName());
        item->setText(1, QString());
        item->setText(2, QStringLiteral("   ") + songsText(m_ripper->cueSongs(), "song"));
    }
}
