// avs.cpp — Advanced Visualization Studio: engine process, presets and widgets
#include "app_theme.h"
#include "avs.h"
#include "finger_scroll.h"

#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDirIterator>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRandomGenerator>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include "constants.h"
#include "file_dialogs.h"
#include "on_screen.h"

namespace {

constexpr int FrameMs = 20;
constexpr int SilentAfterMs = 400;
constexpr int IdleAfterMs = 1500;    // paused or stopped
constexpr int StuckAfterMs = 5000;
constexpr int MostFailures = 8;
constexpr int NameMs = 4000;
constexpr const char *kAvsDirKey = "dialogs/avsDir";

QString helperDir() {
    const QString bin = QCoreApplication::applicationDirPath();
    for (const char *place : {"/avs", "/../libexec/winamp/avs"})
        if (QFileInfo(bin + place + "/winamp-avs").isExecutable()) return QDir::cleanPath(bin + place);
    return {};
}

bool hasPictures(const QString &dir) {
    return !QDir(dir).entryList({"*.bmp", "*.jpg", "*.jpeg", "*.png", "*.gif"}, QDir::Files).isEmpty();
}

// Winamp kept every picture in Plugins/avs and the presets in folders below
// it. People may pick either one, so look upwards for the pictures.
QString pictureDir(const QString &presetDir, const QString &top) {
    const QString last = QFileInfo(top).absolutePath();
    for (QString dir = presetDir;; dir = QFileInfo(dir).absolutePath()) {
        if (hasPictures(dir)) return dir;
        if (dir == last || dir == QFileInfo(dir).absolutePath()) return top;
    }
}

} // namespace

QString AvsPreset::name() const { return QFileInfo(path).completeBaseName(); }

// ---- Engine ----

AvsPlayer::AvsPlayer(QObject *parent) : QObject(parent) {
    QSettings settings(configPath(), QSettings::IniFormat);
    extraFolders = settings.value("avs/folders").toStringList();
    seconds = qBound(0, settings.value("avs/changeSeconds", 30).toInt(), 3600);
    shuffled = settings.value("avs/random", true).toBool();
    detailLevel = qBound(0, settings.value("avs/detail", 1).toInt(), 2);
    if (installed()) {
        loadPresets();
        const QString last = settings.value("avs/preset").toString();
        for (int i = 0; i < list.size(); ++i)
            if (list[i].path == last || (index < 0 && list[i].name() == QFileInfo(last).completeBaseName())) index = i;
        if (index < 0 && !list.isEmpty()) index = QRandomGenerator::global()->bounded(int(list.size()));
    }
    timer.setInterval(FrameMs);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, &AvsPlayer::tick);
}

AvsPlayer::~AvsPlayer() {
    QProcess *last = process;
    stop();
    if (last) last->waitForFinished(1000);
}

bool AvsPlayer::installed() { return !helperDir().isEmpty(); }

QString AvsPlayer::userPresetDir() { return QDir::homePath() + "/.winamp/avs"; }

void AvsPlayer::save(const char *key, const QVariant &value) const {
    QSettings(configPath(), QSettings::IniFormat).setValue(QLatin1String(key), value);
}

void AvsPlayer::scan(const QString &dir, const QString &group) {
    const QString top = QDir(dir).absolutePath();
    const int first = list.size();
    QDirIterator files(top, {"*.avs"}, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
    QHash<QString, QString> pictures;
    while (files.hasNext()) {
        AvsPreset preset;
        preset.path = files.next();
        const QString place = files.fileInfo().absolutePath();
        if (!group.isEmpty()) {
            const QString below = QDir(top).relativeFilePath(place);
            preset.group = below == "." ? group : group + "/" + below;
        }
        if (!pictures.contains(place)) pictures.insert(place, pictureDir(place, top));
        preset.root = pictures.value(place);
        list.append(preset);
    }
    std::sort(list.begin() + first, list.end(), [](const AvsPreset &a, const AvsPreset &b) {
        const int order = a.group.compare(b.group, Qt::CaseInsensitive);
        return order ? order < 0 : a.name().compare(b.name(), Qt::CaseInsensitive) < 0;
    });
}

void AvsPlayer::loadPresets() {
    const QString playingNow = index >= 0 && index < list.size() ? list[index].path : QString();
    list.clear();
    history.clear();
    scan(helperDir() + "/presets", {});
    scan(helperDir() + "/steventechno", QStringLiteral("Steventechno"));
    if (QFileInfo(userPresetDir()).isDir()) scan(userPresetDir(), tr("My presets"));
    for (const QString &dir : std::as_const(extraFolders))
        if (QFileInfo(dir).isDir()) scan(dir, QFileInfo(dir).fileName());
    index = -1;
    for (int i = 0; i < list.size() && index < 0; ++i)
        if (list[i].path == playingNow) index = i;
}

int AvsPlayer::addFolder(const QString &dir) {
    const QString path = QDir(dir).absolutePath();
    const int before = list.size();
    const bool known = extraFolders.contains(path) || path == userPresetDir();
    if (!known) extraFolders.append(path);
    loadPresets();
    int found = 0;
    for (const auto &preset : std::as_const(list)) found += preset.path.startsWith(path + "/");
    if (!found && !known) extraFolders.removeAll(path);
    save("avs/folders", extraFolders);
    if (index < 0 && !list.isEmpty()) play(0);
    if (found || before != list.size()) emit presetsChanged();
    return found;
}

void AvsPlayer::removeFolder(const QString &dir) {
    if (!extraFolders.removeAll(dir)) return;
    save("avs/folders", extraFolders);
    loadPresets();
    if (index < 0 && !list.isEmpty()) play(0);
    emit presetsChanged();
}

QString AvsPlayer::currentName() const {
    return index >= 0 && index < list.size() ? list[index].name() : QString();
}

void AvsPlayer::setChangeSeconds(int value) {
    seconds = value;
    shownFor.start();
    save("avs/changeSeconds", value);
}

void AvsPlayer::setRandomOrder(bool on) {
    shuffled = on;
    save("avs/random", on);
}

void AvsPlayer::setDetail(int level) {
    detailLevel = qBound(0, level, 2);
    save("avs/detail", detailLevel);
}

void AvsPlayer::play(int preset) {
    if (preset < 0 || preset >= list.size()) return;
    if (index >= 0 && index != preset) {
        history.append(index);
        if (history.size() > 200) history.removeFirst();
    }
    index = preset;
    sendPreset = true;
    shownFor.start();
    save("avs/preset", list[index].path);
    emit presetChanged();
}

void AvsPlayer::step(int by) {
    const int count = list.size();
    for (int i = 1; i <= count; ++i) {
        const int candidate = ((index + by * i) % count + count) % count;
        if (!broken.contains(list[candidate].path)) return play(candidate);
    }
}

void AvsPlayer::nextPreset() { step(1); }

void AvsPlayer::previousPreset() {
    if (history.isEmpty()) return step(-1);
    const int last = history.takeLast();
    play(last);
    history.removeLast(); // play() remembered the one we are leaving
}

void AvsPlayer::randomPreset() {
    if (list.size() < 2) return;
    int pick = QRandomGenerator::global()->bounded(int(list.size()) - 1);
    if (pick >= index) ++pick;
    if (broken.contains(list[pick].path)) return step(1);
    play(pick);
}

void AvsPlayer::setEnabled(bool enable) {
    enable = enable && installed() && !list.isEmpty();
    if (active == enable) return;
    active = enable;
    failures = 0;
    trouble.clear();
    if (active) {
        shownFor.start();
    } else {
        timer.stop();
        stop();
        pixels = {};
    }
    emit enabledChanged();
    emit frameChanged();
}

void AvsPlayer::addView(QWidget *view) { views.append(view); }

// The engine works on the processor, so it draws a picture of moderate size
// and the view enlarges it. Winamp's own AVS had a pixel doubling option.
QSize AvsPlayer::renderSize() const {
    QSizeF size = isOnScreen(skinWindow) ? skinDisplay : QSize();
    for (const auto &view : views) {
        if (!isOnScreen(view)) continue;
        const QSizeF seen = QSizeF(view->size()) * view->devicePixelRatioF();
        if (seen.width() * seen.height() > size.width() * size.height()) size = seen;
    }
    if (size.width() < 8 || size.height() < 8) return {};
    const double most[] = {320. * 240, 640. * 480, 1024. * 768};
    const double shrink = std::min(1., std::sqrt(most[detailLevel] / (size.width() * size.height())));
    return QSize(qBound(8, int(size.width() * shrink), Avs::maxWidth) & ~3,
                 qBound(8, int(size.height() * shrink), Avs::maxHeight) & ~1);
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
void AvsPlayer::feed(const QAudioBuffer &buffer) {
    if (!active || !buffer.isValid() || renderSize().isEmpty()) return;
    const auto format = buffer.format();
    const int stride = format.bytesPerFrame();
    const int count = buffer.frameCount();
    if (stride <= 0 || count <= 0 || format.sampleRate() <= 0) return;
    const char *data = buffer.constData<char>();
    const int second = format.channelCount() > 1 ? format.bytesPerSample() : 0;
    // Short blocks need the end of the one before to fill a waveform.
    const int keep = qBound(0, Avs::samples - count, int(left.size()));
    left = left.mid(left.size() - keep);
    right = right.mid(right.size() - keep);
    left.reserve(keep + count);
    right.reserve(keep + count);
    for (int i = 0; i < count; ++i, data += stride) {
        left.append(format.normalizedSampleValue(data));
        right.append(format.normalizedSampleValue(data + second));
    }
    rate = format.sampleRate();
    heard.start();
    if (!timer.isActive()) timer.start();
}
#endif

// Nothing plays, or nobody can see the picture. The engine waits for the next
// request without using the processor.
bool AvsPlayer::idle() const {
    return !heard.isValid() || heard.elapsed() > IdleAfterMs || !trouble.isEmpty() || index < 0
        || renderSize().isEmpty();
}

void AvsPlayer::tick() {
    if (pending) {
        if (sent.elapsed() > StuckAfterMs) presetFailed();
        return;
    }
    if (idle()) return timer.stop(); // feed() starts it again
    const QSize size = renderSize();
    if (seconds > 0 && shownFor.elapsed() > seconds * 1000) shuffled ? randomPreset() : nextPreset();
    const AvsPreset &preset = list[index];
    if (!process || processRoot != preset.root) start();
    if (process->state() != QProcess::Running) return;

    Avs::Request request{};
    request.rate = rate;
    request.width = size.width();
    request.height = size.height();
    if (heard.elapsed() < SilentAfterMs && !left.isEmpty()) {
        // A block can last several frames. Follow it at the speed of the music.
        const int count = qMin(Avs::samples, int(left.size()));
        const int from = qBound(0, int(heard.elapsed() * rate / 1000), int(left.size()) - count);
        std::copy_n(left.constData() + from, count, request.left);
        std::copy_n(right.constData() + from, count, request.right);
    }
    const QByteArray path = sendPreset ? QFile::encodeName(preset.path) : QByteArray();
    if (path.size() > Avs::maxPath) return presetFailed();
    request.pathBytes = path.size();
    sendPreset = false;
    pending = true;
    sent.start();
    process->write(reinterpret_cast<const char *>(&request), sizeof request);
    process->write(path);
}

void AvsPlayer::start() {
    stop();
    processRoot = list[index].root;
    process = new QProcess(this);
    process->setStandardErrorFile(QProcess::nullDevice());
    connect(process, &QProcess::readyReadStandardOutput, this, &AvsPlayer::readReply);
    connect(process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        trouble = tr("AVS could not start. Its engine does not run on this computer.");
        pixels = {};
        emit frameChanged();
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            &AvsPlayer::presetFailed);
    process->start(helperDir() + "/winamp-avs", {processRoot});
}

void AvsPlayer::stop() {
    if (process) {
        // This can run in one of its own signals.
        process->disconnect(this);
        process->kill();
        process->deleteLater();
        process = nullptr;
    }
    incoming.clear();
    pending = false;
    sendPreset = true;
}

void AvsPlayer::readReply() {
    incoming += process->readAllStandardOutput();
    Avs::Reply reply;
    if (incoming.size() < int(sizeof reply)) return;
    memcpy(&reply, incoming.constData(), sizeof reply);
    if (reply.status != Avs::Ok || reply.width > Avs::maxWidth || reply.height > Avs::maxHeight)
        return presetFailed();
    const int bytes = int(reply.width * reply.height * 4);
    if (incoming.size() < int(sizeof reply) + bytes) return;
    if (pixels.size() != QSize(reply.width, reply.height))
        pixels = QImage(reply.width, reply.height, QImage::Format_RGB32);
    // The engine leaves the top byte at zero. Qt expects 0xff there, and would
    // otherwise show the desktop through the picture in a translucent window.
    const char *source = incoming.constData() + sizeof reply;
    QRgb *target = reinterpret_cast<QRgb *>(pixels.bits());
    for (int i = 0; i < bytes / 4; ++i) {
        QRgb pixel;
        memcpy(&pixel, source + i * 4, 4);
        target[i] = pixel | 0xff000000;
    }
    incoming.clear();
    pending = false;
    failures = 0;
    emit frameChanged();
}

// A preset can crash or hang the engine. Leave it out from now on and go to
// another one with a new engine.
void AvsPlayer::presetFailed() {
    stop();
    if (index >= 0) broken.insert(list[index].path);
    if (++failures >= MostFailures || broken.size() >= list.size()) {
        trouble = tr("AVS stopped working. Turn it off and on to try again.");
        broken.clear();
        pixels = {};
        emit frameChanged();
        return;
    }
    step(1);
}

// ---- Menu and dialogs ----

void AvsPlayer::fillMenu(QMenu *menu, QWidget *dialogParent) {
    menu->addAction(tr("Next preset"), this, &AvsPlayer::nextPreset);
    menu->addAction(tr("Previous preset"), this, &AvsPlayer::previousPreset);
    menu->addAction(tr("Random preset"), this, &AvsPlayer::randomPreset);
    menu->addSeparator();
    QPointer<QWidget> owner = dialogParent;
    menu->addAction(tr("Choose a preset..."), this, [this, owner] { browse(owner); });
    menu->addAction(tr("Add a preset folder..."), this, [this, owner] { chooseFolder(owner); });
    menu->addSeparator();
    QMenu *change = menu->addMenu(tr("Change the preset"));
    for (const int value : {0, 10, 20, 30, 60, 120, 300}) {
        const QString text = !value ? tr("Never") : value < 60 ? tr("Every %1 seconds").arg(value)
                                    : value == 60 ? tr("Every minute") : tr("Every %1 minutes").arg(value / 60);
        QAction *item = change->addAction(text, this, [this, value] { setChangeSeconds(value); });
        item->setCheckable(true);
        item->setChecked(seconds == value);
    }
    QAction *order = menu->addAction(tr("Random order"));
    order->setCheckable(true);
    order->setChecked(shuffled);
    connect(order, &QAction::toggled, this, &AvsPlayer::setRandomOrder);
    QMenu *level = menu->addMenu(tr("Detail"));
    const QStringList names{tr("Low"), tr("Normal"), tr("High")};
    for (int i = 0; i < names.size(); ++i) {
        QAction *item = level->addAction(names[i], this, [this, i] { setDetail(i); });
        item->setCheckable(true);
        item->setChecked(detailLevel == i);
    }
}

void AvsPlayer::browse(QWidget *parent) {
    if (!browser) {
        browser = new AvsBrowser(this, parent);
        browser->setAttribute(Qt::WA_DeleteOnClose);
    }
    browser->show();
    browser->raise();
    browser->activateWindow();
}

void AvsPlayer::chooseFolder(QWidget *parent) {
    const QString dir = waOpenDirectory(parent, tr("Folder with AVS presets"), kAvsDirKey);
    if (dir.isEmpty()) return;
    if (!addFolder(dir))
        QMessageBox::information(parent, tr("AVS presets"), tr("There are no .avs presets in this folder."));
}

// ---- Picture ----

AvsDisplay::AvsDisplay(AvsPlayer *player, QWidget *parent) : QWidget(parent), avs(player) {
    setAttribute(Qt::WA_OpaquePaintEvent);
    avs->addView(this);
    connect(avs, &AvsPlayer::frameChanged, this, QOverload<>::of(&QWidget::update));
    connect(avs, &AvsPlayer::presetChanged, this, [this] {
        named.start();
        update();
    });
    named.start();
}

void AvsDisplay::paintEvent(QPaintEvent *) {
    QPainter p(this);
    const QImage &frame = avs->frame();
    if (frame.isNull()) {
        p.fillRect(rect(), Qt::black);
        p.setPen(QColor(170, 170, 180));
        p.drawText(rect().adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap,
                   avs->problem().isEmpty() ? tr("AVS starts when music plays") : avs->problem());
        return;
    }
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(rect(), frame);
    if (showsNames && named.elapsed() < NameMs) {
        QFont font = p.font();
        font.setPixelSize(18);
        p.setFont(font);
        const QRect line = rect().adjusted(16, 12, -16, -12);
        const QString text = p.fontMetrics().elidedText(avs->currentName(), Qt::ElideRight, line.width());
        p.setPen(Qt::black);
        p.drawText(line.translated(1, 1), Qt::AlignLeft | Qt::AlignBottom, text);
        p.setPen(Qt::white);
        p.drawText(line, Qt::AlignLeft | Qt::AlignBottom, text);
    }
}

// Keep clicks here: the player below would start to drag its window.
void AvsDisplay::mousePressEvent(QMouseEvent *event) { event->accept(); }

void AvsDisplay::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) emit fullScreenRequested();
}

void AvsDisplay::contextMenuEvent(QContextMenuEvent *event) {
    QMenu menu;
    menu.setStyleSheet(waMenuStyle());
    avs->fillMenu(&menu, window());
    menu.addSeparator();
    menu.addAction(tr("Full screen"), this, &AvsDisplay::fullScreenRequested);
    menu.exec(event->globalPos());
}

// ---- Buttons ----

AvsBar::AvsBar(AvsPlayer *player, QWidget *parent) : QWidget(parent), avs(player) {
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(4);
    const auto button = [&](const QString &text, const QString &tip) {
        auto *b = new QPushButton(text, this);
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        row->addWidget(b);
        return b;
    };
    toggle = button({}, {});
    previous = button(tr("Previous"), tr("Previous preset"));
    next = button(tr("Next"), tr("Next preset"));
    random = button(tr("Random"), tr("Random preset"));
    choose = button(tr("Presets..."), tr("Choose a preset or add a folder with more"));
    name = new QLabel(this);
    name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    row->addWidget(name, 1);
    full = button(tr("Full screen"), tr("Full screen, also with a double-click on the picture"));
    connect(toggle, &QPushButton::clicked, this, &AvsBar::toggled);
    connect(previous, &QPushButton::clicked, avs, &AvsPlayer::previousPreset);
    connect(next, &QPushButton::clicked, avs, &AvsPlayer::nextPreset);
    connect(random, &QPushButton::clicked, avs, &AvsPlayer::randomPreset);
    connect(choose, &QPushButton::clicked, this, [this] { avs->browse(window()); });
    connect(full, &QPushButton::clicked, this, &AvsBar::fullScreenRequested);
    row->addStretch(); // keeps the first button on the left when it is alone
    connect(avs, &AvsPlayer::presetChanged, this, &AvsBar::refresh);
    connect(avs, &AvsPlayer::enabledChanged, this, &AvsBar::refresh);
    refresh();
}

void AvsBar::setCompact(bool on) {
    previous->setText(on ? QString(QChar(0x2039)) : tr("Previous"));
    next->setText(on ? QString(QChar(0x203a)) : tr("Next"));
    choose->setText(on ? tr("Presets") : tr("Presets..."));
    full->setText(on ? tr("Full") : tr("Full screen"));
    if (on) setStyleSheet(styleSheet() + "QPushButton {padding:4px 6px; min-height:28px;}");
    for (QPushButton *arrow : {previous, next}) arrow->setStyleSheet(on ? "min-width:20px;" : "");
    refresh();
}

void AvsBar::refresh() {
    const bool on = avs->enabled();
    toggle->setText(on ? tr("Spectrum") : tr("AVS"));
    toggle->setToolTip(on ? tr("Show the spectrum instead") : tr("Advanced Visualization Studio"));
    // Leave out what matters least when the pane is narrow.
    toggle->ensurePolished();
    int room = width() - toggle->sizeHint().width();
    for (QPushButton *b : {next, choose, full, previous, random}) {
        b->ensurePolished();
        room -= b->sizeHint().width() + 4;
        b->setVisible(on && room >= 0);
    }
    name->setVisible(on && room >= 60);
    name->setText(name->fontMetrics().elidedText(avs->currentName(), Qt::ElideRight, qMax(0, room - 12)));
    name->setToolTip(avs->currentName());
}

void AvsBar::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    refresh();
}

// ---- Window ----

AvsWindow::AvsWindow(AvsPlayer *player) : avs(player) {
    setWindowTitle(tr("Advanced Visualization Studio"));
    setAttribute(Qt::WA_DeleteOnClose);
    resize(640, 480);
    setMinimumSize(200, 150);
    auto *box = new QVBoxLayout(this);
    box->setContentsMargins(0, 0, 0, 0);
    auto *display = new AvsDisplay(avs, this);
    display->setShowsNames(true);
    box->addWidget(display);
    connect(display, &AvsDisplay::fullScreenRequested, this, &AvsWindow::toggleFullScreen);
}

void AvsWindow::openFullScreen() {
    closeAfterFullScreen = !isVisible();
    showFullScreen();
    raise();
    activateWindow();
}

void AvsWindow::toggleFullScreen() {
    if (!isFullScreen()) showFullScreen();
    else if (closeAfterFullScreen) close();
    else showNormal();
}

// The keys of Winamp's AVS: Space for a random preset, Y and U to step.
void AvsWindow::keyPressEvent(QKeyEvent *event) {
    switch (event->key()) {
    case Qt::Key_Space: avs->randomPreset(); break;
    case Qt::Key_Y: case Qt::Key_Left: case Qt::Key_Backspace: avs->previousPreset(); break;
    case Qt::Key_U: case Qt::Key_Right: avs->nextPreset(); break;
    case Qt::Key_R: avs->setRandomOrder(!avs->randomOrder()); break;
    case Qt::Key_L: avs->setChangeSeconds(avs->changeSeconds() ? 0 : 30); break;
    case Qt::Key_F: case Qt::Key_F11: toggleFullScreen(); break;
    case Qt::Key_Return: case Qt::Key_Enter:
        if (event->modifiers() & Qt::AltModifier) toggleFullScreen();
        break;
    case Qt::Key_Escape: isFullScreen() ? toggleFullScreen() : void(close()); break;
    default: QWidget::keyPressEvent(event);
    }
}

// ---- Preset list ----

AvsBrowser::AvsBrowser(AvsPlayer *player, QWidget *parent) : QDialog(parent), avs(player) {
    setWindowTitle(tr("AVS presets"));
    waSizeWindow(this, QSize(460, 520), QSize(300, 240));
    auto *box = new QVBoxLayout(this);
    search = new QLineEdit(this);
    search->setPlaceholderText(tr("Search"));
    search->setClearButtonEnabled(true);
    tree = new QTreeWidget(this);
    tree->setHeaderHidden(true);
    tree->setUniformRowHeights(true);
    box->addWidget(search);
    box->addWidget(tree);
    auto *row = new QHBoxLayout;
    auto *add = new QPushButton(tr("Add folder..."), this);
    remove = new QPushButton(tr("Remove folder"), this);
    auto *done = new QPushButton(tr("Close"), this);
    for (QPushButton *b : {add, remove, done}) b->setAutoDefault(false);
    row->addWidget(add);
    row->addWidget(remove);
    row->addStretch();
    row->addWidget(done);
    box->addLayout(row);
    connect(search, &QLineEdit::textChanged, this, &AvsBrowser::filter);
    connect(add, &QPushButton::clicked, this, [this] { avs->chooseFolder(this); });
    connect(remove, &QPushButton::clicked, this, [this] {
        if (const auto *item = tree->currentItem()) avs->removeFolder(item->data(0, Qt::UserRole + 1).toString());
    });
    connect(done, &QPushButton::clicked, this, &QDialog::close);
    connect(tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        remove->setEnabled(item && !item->data(0, Qt::UserRole + 1).toString().isEmpty());
        const QVariant preset = item ? item->data(0, Qt::UserRole) : QVariant();
        if (preset.isValid() && preset.toInt() != avs->currentIndex()) avs->play(preset.toInt());
    });
    waApplyTheme(this, AppTheme::forSmallWindows());
    if (g_roomyMenus) setFingerScroll(tree, true);
    connect(avs, &AvsPlayer::presetsChanged, this, &AvsBrowser::fill);
    connect(avs, &AvsPlayer::presetChanged, this, &AvsBrowser::markCurrent);
    fill();
}

void AvsBrowser::fill() {
    const QSignalBlocker quiet(tree);
    tree->clear();
    QHash<QString, QTreeWidgetItem *> groups;
    const auto &presets = avs->presets();
    for (int i = 0; i < presets.size(); ++i) {
        const QString title = presets[i].group.isEmpty() ? tr("Winamp") : presets[i].group;
        QString folder;
        for (const QString &dir : avs->folders())
            if (presets[i].path.startsWith(dir + "/")) folder = dir;
        auto *&group = groups[title + "\n" + folder];
        if (!group) {
            group = new QTreeWidgetItem(tree, {title});
            group->setData(0, Qt::UserRole + 1, folder);
        }
        auto *item = new QTreeWidgetItem(group, {presets[i].name()});
        item->setData(0, Qt::UserRole, i);
        item->setData(0, Qt::UserRole + 1, folder);
    }
    for (auto *group : std::as_const(groups)) group->setText(0, QString("%1 (%2)").arg(group->text(0)).arg(group->childCount()));
    if (groups.size() == 1) tree->expandAll();
    remove->setEnabled(false);
    filter();
    markCurrent();
}

void AvsBrowser::filter() {
    const QString wanted = search->text().trimmed();
    for (int g = 0; g < tree->topLevelItemCount(); ++g) {
        auto *group = tree->topLevelItem(g);
        int shown = 0;
        for (int i = 0; i < group->childCount(); ++i) {
            const bool match = group->child(i)->text(0).contains(wanted, Qt::CaseInsensitive);
            group->child(i)->setHidden(!match);
            shown += match;
        }
        group->setHidden(!shown);
        if (!wanted.isEmpty()) group->setExpanded(true);
    }
}

void AvsBrowser::markCurrent() {
    for (QTreeWidgetItemIterator it(tree); *it; ++it) {
        const QVariant preset = (*it)->data(0, Qt::UserRole);
        if (!preset.isValid() || preset.toInt() != avs->currentIndex()) continue;
        tree->setCurrentItem(*it);
        tree->scrollToItem(*it);
        return;
    }
}
