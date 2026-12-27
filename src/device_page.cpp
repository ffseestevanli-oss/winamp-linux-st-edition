// device_page.cpp — the library's page for a phone on USB
#include "device_page.h"
#include "file_dialogs.h"

#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QElapsedTimer>
#include <QEvent>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMap>
#include <QMutex>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QSet>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QThread>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <thread>

namespace {

constexpr int kNarrow = 560;
std::atomic<int> s_readers{0};

// Data of the rows in the plan
enum Role {
    FateRole = Qt::UserRole, // of a row that has a chip
    KeyRole,                 // SyncPlan::key(), of a song that can be ticked
    ChipRole,                // the chip's text
};

QString sizeText(qint64 bytes) {
    return QLocale().formattedDataSize(bytes, bytes >= 1000000000 ? 1 : 0, QLocale::DataSizeSIFormat);
}

QString songsText(qint64 count) {
    return count == 1 ? QStringLiteral("1 song") : QStringLiteral("%1 songs").arg(QLocale().toString(count));
}

struct Look {
    const char *chip;
    QRgb color;
};

Look lookOf(SyncSong::Fate fate) {
    switch (fate) {
    case SyncSong::Add: return {"ADD", 0x3ddc3d};
    case SyncSong::Update: return {"UPDATE", 0xffd21f};
    case SyncSong::Rename: return {"RENAME", 0x6fbfff};
    case SyncSong::Remove: return {"DELETE", 0xff7a7a};
    case SyncSong::Keep: return {"KEEP", 0xc8c8c8};
    case SyncSong::Blocked: return {"LEFT ALONE", 0xa0a0b8};
    case SyncSong::Same: break;
    }
    return {"", 0};
}

// Rows with a tick box in the skin's colors. The style's own box takes its outline
// from the desktop, and cannot be seen on a dark list.
class TickDelegate : public QStyledItemDelegate {
public:
    TickDelegate(int extraHeight, QObject *parent) : QStyledItemDelegate(parent), m_extraHeight(extraHeight) {}

    void setColors(const LibraryColors &colors) { m_colors = colors; }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        QStyledItemDelegate::paint(p, option, index);
        const QVariant state = index.data(Qt::CheckStateRole);
        if (!state.isValid() || !m_colors.list.isValid()) return;
        QStyleOptionViewItem full = option;
        initStyleOption(&full, index);
        const QStyle *style = option.widget ? option.widget->style() : QApplication::style();
        const QRect area = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &full, option.widget);
        const int side = qMin(13, qMin(area.width(), area.height()));
        QRect box(0, 0, side, side);
        box.moveCenter(area.center());
        const bool selected = option.state & QStyle::State_Selected;
        const QColor back = selected ? m_colors.selection : m_colors.list;
        QColor ink = selected ? (m_colors.selectionText.isValid() ? m_colors.selectionText : m_colors.listText)
            : index.data(Qt::ForegroundRole).isValid() ? index.data(Qt::ForegroundRole).value<QBrush>().color() : m_colors.listText;
        if (!(option.state & QStyle::State_Enabled)) ink = AppTheme::mix(back, ink, 0.5);
        p->save();
        p->fillRect(area.adjusted(-1, -1, 1, 1), back);
        p->setPen(AppTheme::mix(back, ink, 0.7));
        p->drawRect(box.adjusted(0, 0, -1, -1));
        if (state.toInt() == Qt::PartiallyChecked) {
            p->fillRect(box.adjusted(3, side / 2 - 1, -3, -(side / 2 - 1)), ink);
        } else if (state.toInt() == Qt::Checked) {
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(QPen(ink, 2));
            const QPointF at = box.topLeft();
            p->drawPolyline(QPolygonF({at + QPointF(0.22, 0.52) * side, at + QPointF(0.42, 0.72) * side, at + QPointF(0.78, 0.28) * side}));
        }
        p->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        return QStyledItemDelegate::sizeHint(option, index) + QSize(0, m_extraHeight);
    }

private:
    int m_extraHeight;
    LibraryColors m_colors;
};

// Draws what happens to a song as a small colored label.
class ChipDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        QStyledItemDelegate::paint(p, option, index);
        const QString text = index.data(ChipRole).toString();
        if (text.isEmpty()) return;
        const QColor color = QColor(lookOf(SyncSong::Fate(index.data(FateRole).toInt())).color);
        p->save();
        const QFont font = chipFont(option.font);
        p->setFont(font);
        const int height = qMin(QFontMetrics(font).height() + 2, option.rect.height() - 2);
        QRect chip(option.rect.x() + 3, 0, QFontMetrics(font).horizontalAdvance(text) + 10, height);
        chip.moveTop(option.rect.center().y() - height / 2);
        p->setClipRect(option.rect);
        p->fillRect(chip, color);
        p->setPen(Qt::black);
        p->drawText(chip, Qt::AlignCenter, text);
        p->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(qMax(size.height(), option.fontMetrics.height() + 6));
        return size;
    }

    static QFont chipFont(QFont font) {
        font.setBold(true);
        if (font.pixelSize() > 0) font.setPixelSize(qMax(9, font.pixelSize() - 1));
        return font;
    }
};

QString deepest(const QString &path) { return path.mid(path.lastIndexOf(QLatin1Char('/')) + 1); }
QString above(const QString &path) { return path.left(qMax(0, path.lastIndexOf(QLatin1Char('/')))); }
QString topOf(const QString &path) { return path.section(QLatin1Char('/'), 0, 0); }

QString shown(QString path) { return path.replace(QLatin1Char('/'), QStringLiteral(" / ")); }

QString diagnosis(const PhoneListing *listing, const QString &usbDevices) {
    QStringList lines{QStringLiteral("Phones in File transfer mode")};
    const QVector<UsbPhone> phones = usbDevices.isEmpty() ? Phone::connected() : Phone::connected(usbDevices);
    for (const UsbPhone &phone : phones) lines << QStringLiteral("  %1, on USB port %2").arg(phone.name, phone.port);
    if (phones.isEmpty())
        lines << QStringLiteral("  None. The phone is not plugged in, or it only charges.");
    lines << QString() << QStringLiteral("How Winamp reads a phone");
#ifdef QT_DBUS_LIB
    lines << QStringLiteral("  Through KDE's phone service: this build can");
#else
    lines << QStringLiteral("  Through KDE's phone service: this build cannot");
#endif
    const QString helper = Phone::helperPath();
    lines << QStringLiteral("  By itself: ") + (helper.isEmpty() ? QStringLiteral("winamp-mtp is not installed") : helper);
    if (listing) {
        lines << QString() << QStringLiteral("The last scan");
        if (listing->log.isEmpty()) lines << QStringLiteral("  The phone has not been read yet");
        for (const QString &line : listing->log) lines << QStringLiteral("  ") + line;
    }
    return lines.join(QLatin1Char('\n'));
}

void showDiagnosis(QWidget *parent, const QString &text, const LibraryColors &colors) {
    QDialog dialog(parent);
    if (colors.list.isValid())
        dialog.setStyleSheet(QStringLiteral("QDialog { background: %1; } QPlainTextEdit { background: %2; color: %3; border: 1px solid %4; }")
                                 .arg(colors.window.name(), colors.list.name(), colors.listText.name(), colors.line.name()));
    dialog.setWindowTitle(QStringLiteral("Diagnose the phone connection"));
    auto *report = new QPlainTextEdit(text);
    report->setReadOnly(true);
    auto *copy = new SkinButton(QStringLiteral("Copy"));
    auto *close = new SkinButton(QStringLiteral("Close"));
    close->setDefault(true);
    for (SkinButton *button : {copy, close}) button->setLook(colors.button);
    auto *buttons = new QHBoxLayout;
    buttons->addStretch(1);
    buttons->addWidget(copy);
    buttons->addWidget(close);
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(report, 1);
    layout->addLayout(buttons);
    QObject::connect(copy, &QPushButton::clicked, &dialog, [text] { QApplication::clipboard()->setText(text); });
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.resize(520, 300);
    dialog.exec();
}

// What the Devices row shows while no phone is there
class NoPhonePage : public QWidget {
public:
    explicit NoPhonePage(const QString &usbDevices) {
        auto *title = new QLabel(QStringLiteral("No phone connected"));
        QFont big = title->font();
        big.setBold(true);
        title->setFont(big);
        auto *steps = new QLabel(QStringLiteral(
            "1.  Plug the phone in with a USB cable and unlock it.\n"
            "2.  On the phone, set the USB mode to File transfer.\n"
            "3.  Close any file manager window that shows the phone.\n\n"
            "Winamp looks for a phone every few seconds and opens it here."));
        steps->setWordWrap(true);
        m_diagnose = new SkinButton(QStringLiteral("Diagnose..."));
        connect(m_diagnose, &QPushButton::clicked, this,
                [this, usbDevices] { showDiagnosis(this, diagnosis(nullptr, usbDevices), m_colors); });
        auto *text = new QVBoxLayout;
        text->setSpacing(10);
        text->addStretch(1);
        text->addWidget(title);
        text->addWidget(steps);
        text->addWidget(m_diagnose, 0, Qt::AlignLeft);
        text->addStretch(1);
        auto *layout = new QHBoxLayout(this);
        layout->addStretch(1);
        layout->addLayout(text, 6);
        layout->addStretch(1);
    }
    void setColors(const LibraryColors &colors) {
        m_colors = colors;
        m_diagnose->setLook(colors.button);
    }

private:
    LibraryColors m_colors;
    SkinButton *m_diagnose;
};

} // namespace

// How full the phone is: music, everything else, and what is free
class StorageBar : public QWidget {
public:
    explicit StorageBar(QWidget *parent = nullptr) : QWidget(parent) {
        setFixedHeight(12);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    void setColors(const LibraryColors &colors) {
        m_colors = colors;
        update();
    }
    void setShares(double music, double other) {
        m_music = music;
        m_other = other;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override {
        if (!m_colors.list.isValid()) return;
        QPainter p(this);
        const bool skinned = !m_colors.meter.isEmpty();
        QRectF area = rect();
        const QColor other = AppTheme::mix(m_colors.list, m_colors.listText, skinned ? 0.35 : 0.45);
        if (skinned) {
            p.setRenderHint(QPainter::Antialiasing);
            QPainterPath round;
            round.addRoundedRect(area.adjusted(0, 2, 0, -2), 4, 4);
            p.setClipPath(round);
            p.fillRect(area, AppTheme::mix(m_colors.list, m_colors.listText, 0.12));
        } else {
            p.fillRect(area, m_colors.line);
            area.adjust(1, 1, -1, -1);
            p.fillRect(area, m_colors.list);
        }
        const double music = area.width() * m_music;
        QBrush brush(m_colors.listText);
        if (skinned) {
            // The colors run along the whole music part, however short it is.
            QLinearGradient run(area.x(), 0, area.x() + qMax(music, 1.0), 0);
            const int count = int(m_colors.meter.size());
            for (int i = 0; i < count; ++i) run.setColorAt(count > 1 ? double(i) / (count - 1) : 0, m_colors.meter.at(i));
            brush = run;
        }
        p.fillRect(QRectF(area.x(), area.y(), music, area.height()), brush);
        p.fillRect(QRectF(area.x() + music, area.y(), area.width() * m_other, area.height()), other);
    }

private:
    LibraryColors m_colors;
    double m_music = 0, m_other = 0;
};

QStringList syncCandidates(const QStringList &libraryFolders, const QStringList &phoneFolders) {
    QSet<QString> onPhone;
    for (const QString &name : phoneFolders) onPhone.insert(SyncPlan::key(name));
    QStringList out;
    for (const QString &path : libraryFolders) {
        const QDir dir(path);
        QStringList inside;
        bool known = false;
        for (const QString &name : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase)) {
            inside << dir.absoluteFilePath(name);
            known = known || onPhone.contains(SyncPlan::key(name));
        }
        // One library folder usually holds a few big folders. Someone who named
        // several has already picked the big ones.
        const bool itself = onPhone.contains(SyncPlan::key(dir.dirName())) || (!known && libraryFolders.size() > 1);
        if (itself || inside.isEmpty()) out << dir.absolutePath();
        else out += inside;
    }
    out.removeDuplicates();
    return out;
}

struct DevicePage::Job {
    std::atomic<bool> cancelled{false};
    std::atomic<int> songs{0};
    std::atomic<bool> readingPhone{false};
    std::atomic<bool> done{false};
    // Written before `done` is set, read after
    bool phoneToo = false;
    PhoneListing listing;
    SyncRecord record;
    QVector<SyncFolder> folders;
};

DevicePage::DevicePage(const UsbPhone &phone, MediaIndex *index, const QString &recordFile, QWidget *parent)
    : QWidget(parent), m_phone(phone), m_index(index), m_recordFile(recordFile) {
    m_record.load(recordFile);

    m_name = new QLabel(phone.name);
    QFont bold = m_name->font();
    bold.setBold(true);
    m_name->setFont(bold);
    m_name->setTextFormat(Qt::PlainText);
    m_link = new QLabel;
    m_bar = new StorageBar;
    m_music = new QLabel;
    m_free = new QLabel;
    m_free->setAlignment(Qt::AlignRight);
    auto *names = new QVBoxLayout;
    names->setSpacing(1);
    names->addWidget(m_name);
    names->addWidget(m_link);
    auto *numbers = new QHBoxLayout;
    numbers->addWidget(m_music, 1);
    numbers->addWidget(m_free);
    auto *storage = new QVBoxLayout;
    storage->setSpacing(1);
    storage->addWidget(m_bar);
    storage->addLayout(numbers);
    m_head = new QBoxLayout(QBoxLayout::LeftToRight);
    m_head->addLayout(names, 2);
    m_head->addLayout(storage, 5);

    m_folderPane = new QWidget;
    m_folderList = new QTreeWidget;
    m_folderList->setHeaderLabel(QStringLiteral("Keep on the phone"));
    m_folderList->setRootIsDecorated(false);
    m_folderList->setSelectionMode(QAbstractItemView::NoSelection);
    m_folderList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_folderList->setItemDelegate(new TickDelegate(6, m_folderList));
    m_addFolder = new SkinButton(QStringLiteral("Add folder..."));
    auto *folderLayout = new QVBoxLayout(m_folderPane);
    folderLayout->setContentsMargins(0, 0, 0, 0);
    folderLayout->setSpacing(4);
    folderLayout->addWidget(m_folderList, 1);
    folderLayout->addWidget(m_addFolder);

    m_noticeBox = new QWidget;
    m_noticeText = new QLabel;
    m_noticeText->setWordWrap(true);
    m_noticeText->setTextFormat(Qt::PlainText);
    m_find = new SkinButton(QStringLiteral("Find folder..."));
    m_again = new SkinButton(QStringLiteral("Check again"));
    m_stop = new SkinButton(QStringLiteral("Stop"));
    auto *noticeButtons = new QHBoxLayout;
    noticeButtons->addWidget(m_find);
    noticeButtons->addWidget(m_again);
    noticeButtons->addWidget(m_stop);
    m_noticeLayout = new QBoxLayout(QBoxLayout::LeftToRight, m_noticeBox);
    m_noticeLayout->setContentsMargins(0, 0, 0, 0);
    m_noticeLayout->addWidget(m_noticeText, 1);
    m_noticeLayout->addLayout(noticeButtons);

    m_tree = new QTreeWidget;
    m_tree->setColumnCount(3);
    m_tree->setHeaderLabels({QStringLiteral("On the phone after a sync"), QStringLiteral("What happens"), QStringLiteral("Size")});
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionsMovable(false);
    m_tree->setIndentation(14);
    m_tree->setUniformRowHeights(true);
    m_tree->setAllColumnsShowFocus(true);
    m_tree->headerItem()->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
    m_tree->setItemDelegateForColumn(0, new TickDelegate(0, m_tree));
    m_tree->setItemDelegateForColumn(1, new ChipDelegate(m_tree));
    m_planPane = new QWidget;
    auto *planLayout = new QVBoxLayout(m_planPane);
    planLayout->setContentsMargins(0, 0, 0, 0);
    planLayout->setSpacing(4);
    planLayout->addWidget(m_noticeBox);
    planLayout->addWidget(m_tree, 1);

    auto *body = new QHBoxLayout;
    body->setSpacing(6);
    body->addWidget(m_folderPane);
    body->addWidget(m_planPane, 1);

    m_status = new QLabel;
    m_status->setWordWrap(true);
    m_foldersToggle = new SkinButton(QStringLiteral("Folders"));
    m_foldersToggle->setCheckable(true);
    m_diagnose = new SkinButton(QStringLiteral("Diagnose..."));
    m_scan = new SkinButton(QStringLiteral("Scan"));
    m_scan->setToolTip(QStringLiteral("Read the phone and the folders again"));
    m_sync = new SkinButton(QStringLiteral("Sync"));
    m_sync->setEnabled(false);
    m_sync->setToolTip(QStringLiteral("Not in this build. It only shows what a sync would do."));
    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(4);
    buttons->addWidget(m_foldersToggle);
    buttons->addStretch(1);
    for (SkinButton *button : {m_diagnose, m_scan, m_sync}) buttons->addWidget(button);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 2, 0, 0);
    layout->setSpacing(5);
    layout->addLayout(m_head);
    layout->addLayout(body, 1);
    layout->addWidget(m_status);
    layout->addLayout(buttons);

    m_timer = new QTimer(this);
    m_timer->setInterval(150);
    connect(m_timer, &QTimer::timeout, this, &DevicePage::look);
    connect(m_scan, &QPushButton::clicked, this, [this] { scan(true); });
    connect(m_again, &QPushButton::clicked, this, [this] { scan(false); });
    connect(m_stop, &QPushButton::clicked, this, &DevicePage::stop);
    connect(m_find, &QPushButton::clicked, this, &DevicePage::findFolder);
    connect(m_addFolder, &QPushButton::clicked, this, &DevicePage::addFolder);
    connect(m_diagnose, &QPushButton::clicked, this, &DevicePage::diagnose);
    connect(m_foldersToggle, &QPushButton::toggled, this, [this](bool on) {
        m_showFolders = on;
        arrange();
    });
    connect(m_folderList, &QTreeWidget::itemChanged, this, &DevicePage::folderTicked);
    connect(m_tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int column) {
        if (m_filling || column != 0) return;
        const QString key = item->data(0, KeyRole).toString();
        if (!key.isEmpty()) m_ticks.insert(key, item->checkState(0) == Qt::Checked);
        updateChip(item);
        updateTotals();
    });
    updateTotals();
    showNotice(Notice::None, {}, {});
    arrange();
}

DevicePage::~DevicePage() {
    if (m_job) m_job->cancelled = true;
}

void DevicePage::waitForReaders(int ms) {
    QElapsedTimer waited;
    waited.start();
    while (s_readers > 0 && waited.elapsed() < ms) QThread::msleep(10);
}

void DevicePage::setPhone(const UsbPhone &phone) {
    if (phone == m_phone) return;
    m_phone = phone;
    m_wanted = true;
    if (isVisible()) scan(true);
}

void DevicePage::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (m_wanted) scan(true);
}

void DevicePage::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    arrange();
    if ((event->oldSize().width() < kNarrow) != (width() < kNarrow)) updateTotals();
}

// A narrow page has the folders or the songs, not both.
void DevicePage::arrange() {
    const bool narrow = width() < kNarrow;
    const auto direction = narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    m_head->setDirection(direction);
    m_noticeLayout->setDirection(direction);
    m_foldersToggle->setVisible(narrow);
    m_folderPane->setVisible(!narrow || m_showFolders);
    m_planPane->setVisible(!narrow || !m_showFolders);
    m_folderPane->setMinimumWidth(0);
    if (narrow) m_folderPane->setMaximumWidth(QWIDGETSIZE_MAX);
    else m_folderPane->setFixedWidth(qBound(150, width() / 4, 230));
    const QFontMetrics text(m_tree->font());
    const int chip = QFontMetrics(ChipDelegate::chipFont(m_tree->font())).horizontalAdvance(QStringLiteral("LEFT ALONE")) + 18;
    m_tree->headerItem()->setText(0, narrow ? QStringLiteral("After a sync") : QStringLiteral("On the phone after a sync"));
    m_tree->headerItem()->setText(1, narrow ? QString() : QStringLiteral("What happens"));
    m_tree->setColumnWidth(1, narrow ? chip : qMax(chip, text.horizontalAdvance(QStringLiteral("What happens")) + 14));
    m_tree->setColumnHidden(2, narrow);
    m_tree->setColumnWidth(2, text.horizontalAdvance(QStringLiteral("999.9 MB")) + 14);
}

void DevicePage::setColors(const LibraryColors &colors) {
    m_colors = colors;
    for (SkinButton *button : {m_addFolder, m_find, m_again, m_stop, m_foldersToggle, m_diagnose, m_scan, m_sync})
        button->setLook(colors.button);
    m_bar->setColors(colors);
    static_cast<TickDelegate *>(m_folderList->itemDelegate())->setColors(colors);
    static_cast<TickDelegate *>(m_tree->itemDelegateForColumn(0))->setColors(colors);
    fillFolders();
    fillPlan();
    arrange();
}

void DevicePage::scan(bool phoneToo) {
    stop();
    if (phoneToo) m_wanted = false;
    m_job = std::make_shared<Job>();
    m_job->phoneToo = phoneToo;
    m_job->readingPhone = phoneToo;
    m_job->listing = m_listing;
    m_job->record = m_record;
    ++s_readers;
    std::thread([job = m_job, phone = m_phone, library = m_index->folders()] {
        if (job->phoneToo) {
            Phone::ListOptions options;
            options.cancelled = &job->cancelled;
            options.progress = [&job](int songs) { job->songs = songs; };
            job->listing = Phone::list(phone, options);
            job->readingPhone = false;
        }
        if (job->listing.ok && !job->cancelled) {
            SyncRecord &record = job->record;
            QSet<QString> phoneTops, tops, listed; // folders with songs on the phone, and with synced songs
            for (auto it = job->listing.songs.cbegin(); it != job->listing.songs.cend(); ++it) {
                if (it.key().contains(QLatin1Char('/'))) phoneTops.insert(topOf(it.key()));
            }
            for (const QString &top : std::as_const(phoneTops)) tops.insert(SyncPlan::key(top));
            const QSet<QString> onPhone = tops;
            for (auto it = record.songs.cbegin(); it != record.songs.cend(); ++it) tops.insert(topOf(it.key()));

            const auto add = [&](const QString &path, bool on, bool wanted) {
                const bool known = tops.contains(SyncPlan::key(QDir(path).dirName()));
                SyncFolder folder = PhoneSync::scan(path, on, known, &job->cancelled);
                if (on || wanted || !folder.songs.isEmpty()) job->folders << folder;
                listed.insert(path);
            };
            for (const auto &folder : std::as_const(record.folders)) add(folder.first, folder.second, false);
            for (const QString &path : syncCandidates(library, phoneTops.values())) {
                // Not a folder that is listed already, or inside or around one
                const bool overlaps = std::any_of(listed.cbegin(), listed.cend(), [&](const QString &other) {
                    return path == other || path.startsWith(other + QLatin1Char('/')) || other.startsWith(path + QLatin1Char('/'));
                });
                // The first time, tick the folders that the phone has already.
                if (!overlaps)
                    add(path, !record.foldersChosen && onPhone.contains(SyncPlan::key(QDir(path).dirName())), false);
            }
        }
        job->done = true;
        --s_readers;
    }).detach();
    m_timer->start();
    look();
}

void DevicePage::stop() {
    if (!m_job) return;
    m_job->cancelled = true;
    m_job.reset();
    m_timer->stop();
    setReading(false);
    showNotice(Notice::Failed, QStringLiteral("Stopped."), QStringLiteral("Press Scan to read the phone again."));
}

void DevicePage::setReading(bool on) {
    for (QWidget *widget : {static_cast<QWidget *>(m_scan), static_cast<QWidget *>(m_addFolder), static_cast<QWidget *>(m_folderList)})
        widget->setEnabled(!on);
}

void DevicePage::look() {
    if (!m_job) return;
    if (!m_job->done) {
        const int songs = m_job->songs;
        showNotice(Notice::Reading, m_job->readingPhone ? QStringLiteral("Reading the phone...") : QStringLiteral("Reading the folders on this PC..."),
                   m_job->readingPhone && songs ? songsText(songs) + QStringLiteral(" so far.") : QString());
        setReading(true);
        return;
    }
    const std::shared_ptr<Job> job = std::move(m_job);
    m_job.reset();
    m_timer->stop();
    setReading(false);
    m_listing = job->listing;
    if (m_listing.ok) {
        m_folders = job->folders;
        if (!m_record.foldersChosen) {
            m_record.foldersChosen = true;
            m_record.save(m_recordFile);
        }
    }
    if (!m_listing.name.isEmpty()) {
        m_name->setText(m_listing.name);
        emit named(m_listing.name);
    }
    compare();
}

void DevicePage::compare() {
    m_plan = m_listing.ok ? PhoneSync::compare(m_folders, m_listing.songs, m_record) : SyncPlan();
    if (m_listing.ok) {
        PhoneSync::remember(m_plan, m_folders, &m_record);
        m_record.folders.clear();
        for (const SyncFolder &folder : std::as_const(m_folders)) m_record.folders.append({folder.path, folder.on});
        m_record.save(m_recordFile);
    }
    fillFolders();
    fillPlan();
}

void DevicePage::fillFolders() {
    const QSignalBlocker quiet(m_folderList);
    m_folderList->clear();
    for (const SyncFolder &folder : std::as_const(m_folders)) {
        QString about = QStringLiteral("%1, %2").arg(songsText(folder.songs.size()), sizeText(folder.bytes));
        if (folder.state == SyncFolder::Missing) about = QStringLiteral("Not found on this PC");
        if (folder.state == SyncFolder::Unreadable) about = QStringLiteral("Could not be read");
        auto *item = new QTreeWidgetItem(m_folderList);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setText(0, folder.name() + QLatin1Char('\n') + about);
        item->setToolTip(0, folder.path);
        item->setCheckState(0, folder.on ? Qt::Checked : Qt::Unchecked);
        if (m_colors.list.isValid() && (folder.on && folder.state != SyncFolder::Ready))
            item->setForeground(0, AppTheme::readable(QColor(0xff7a7a), m_colors.list));
    }
}

void DevicePage::folderTicked(QTreeWidgetItem *item) {
    const int row = m_folderList->indexOfTopLevelItem(item);
    if (row < 0 || row >= m_folders.size()) return;
    m_folders[row].on = item->checkState(0) == Qt::Checked;
    // Not from inside the list's own signal, because this fills the list again.
    QTimer::singleShot(0, this, &DevicePage::compare);
}

void DevicePage::updateChip(QTreeWidgetItem *item) {
    const QVariant fate = item->data(0, FateRole);
    if (!fate.isValid()) return;
    int looks = fate.toInt();
    QString chip = QString::fromLatin1(lookOf(SyncSong::Fate(looks)).chip);
    if (looks == SyncSong::Remove || looks == SyncSong::Keep) {
        const Qt::CheckState state = item->checkState(0);
        looks = state == Qt::Unchecked ? SyncSong::Keep : SyncSong::Remove;
        chip = QString::fromLatin1(lookOf(SyncSong::Fate(looks)).chip);
        if (state == Qt::PartiallyChecked) chip = QStringLiteral("DELETE SOME");
    }
    m_filling = true;
    item->setData(1, FateRole, looks);
    item->setData(1, ChipRole, chip);
    if (m_colors.list.isValid()) {
        const QColor tint = AppTheme::mix(QColor(lookOf(SyncSong::Fate(looks)).color), m_colors.listText.lightness() > 127 ? Qt::white : Qt::black, 0.2);
        item->setForeground(0, AppTheme::readable(tint, m_colors.list));
        item->setForeground(2, AppTheme::readable(tint, m_colors.list));
    }
    m_filling = false;
}

void DevicePage::fillPlan() {
    m_filling = true;
    QSet<QString> open; // rows that the person opened
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it) {
        if ((*it)->isExpanded() && (*it)->parent()) open.insert((*it)->parent()->text(0) + QLatin1Char('\n') + (*it)->text(0));
    }
    m_tree->clear();

    struct Row {
        SyncSong::Fate fate;
        QString folder, from; // of the songs, below the top folder
        QVector<SyncSong> songs;
    };
    struct Top {
        QString name;
        QVector<Row> rows;
        QHash<QString, int> rowOf;
        int same = 0;
        qint64 sameBytes = 0, bytes = 0;
    };
    QHash<QString, QString> names; // of the folders in the list, by key
    for (const SyncFolder &folder : std::as_const(m_folders)) names.insert(SyncPlan::key(folder.name()), folder.name());
    QMap<QString, Top> tops; // by key. The songs outside every folder come last.
    const QString outside(QChar(0xffff));
    for (const SyncSong &song : std::as_const(m_plan.songs)) {
        QString key = SyncPlan::key(topOf(song.path));
        const bool inFolder = song.path.contains(QLatin1Char('/')) && names.contains(key);
        if (!inFolder) key = outside;
        Top &top = tops[key];
        top.name = inFolder ? names.value(key) : QStringLiteral("Not in any of these folders");
        if (song.fate == SyncSong::Same) {
            ++top.same;
            top.sameBytes += song.size;
            top.bytes += song.size;
            continue;
        }
        if (song.fate != SyncSong::Remove) top.bytes += song.size;
        const auto below = [&](const QString &path) { return above(inFolder ? path.section(QLatin1Char('/'), 1) : path); };
        const QString folder = below(song.path), from = song.from.isEmpty() ? QString() : below(song.from);
        const QString id = QStringLiteral("%1\n%2\n%3").arg(int(song.fate)).arg(folder, from);
        if (!top.rowOf.contains(id)) {
            top.rowOf.insert(id, int(top.rows.size()));
            top.rows.append({song.fate, folder, from, {}});
        }
        top.rows[top.rowOf.value(id)].songs.append(song);
    }

    const QString arrow = QStringLiteral(" ") + QChar(0x2192) + QLatin1Char(' ');
    const auto addRow = [&](QTreeWidgetItem *parent, const QString &text, qint64 size) {
        auto *item = new QTreeWidgetItem(parent);
        item->setText(0, text);
        item->setToolTip(0, text);
        item->setText(2, sizeText(size));
        item->setData(2, Qt::TextAlignmentRole, int(Qt::AlignRight | Qt::AlignVCenter));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        return item;
    };
    const auto addSong = [&](QTreeWidgetItem *parent, const Row &row, const SyncSong &song, bool withFolder) {
        QString text = deepest(song.path);
        if (withFolder && !row.folder.isEmpty()) text = shown(row.folder) + QStringLiteral(" / ") + text;
        if (withFolder && !song.from.isEmpty()) {
            const QString old = deepest(song.from);
            text = (row.from == row.folder ? old : shown(row.from) + QStringLiteral(" / ") + old) + arrow + text;
        }
        QTreeWidgetItem *item = addRow(parent, text, song.size);
        item->setData(0, FateRole, int(song.fate));
        if (song.fate == SyncSong::Remove || song.fate == SyncSong::Keep) {
            const QString key = SyncPlan::key(song.path);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setData(0, KeyRole, key);
            item->setCheckState(0, m_ticks.value(key, song.fate == SyncSong::Remove) ? Qt::Checked : Qt::Unchecked);
        }
        return item;
    };
    QVector<QTreeWidgetItem *> chips;
    for (const Top &top : std::as_const(tops)) {
        QTreeWidgetItem *head = addRow(m_tree->invisibleRootItem(), top.name, top.bytes);
        QFont bold = m_tree->font();
        bold.setBold(true);
        head->setFont(0, bold);
        head->setExpanded(true);
        for (const Row &row : top.rows) {
            if (row.songs.size() == 1) {
                chips << addSong(head, row, row.songs.first(), true);
                continue;
            }
            qint64 size = 0;
            for (const SyncSong &song : row.songs) size += song.size;
            QString text = row.folder.isEmpty() ? songsText(row.songs.size())
                : QStringLiteral("%1 (%2)").arg(shown(row.folder), songsText(row.songs.size()));
            if (row.fate == SyncSong::Rename && row.from != row.folder) text = shown(row.from) + arrow + text;
            QTreeWidgetItem *group = addRow(head, text, size);
            group->setData(0, FateRole, int(row.fate));
            if (row.fate == SyncSong::Remove || row.fate == SyncSong::Keep)
                group->setFlags(group->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsAutoTristate);
            for (const SyncSong &song : row.songs) chips << addSong(group, row, song, false);
            chips << group;
            group->setExpanded(open.contains(top.name + QLatin1Char('\n') + text));
        }
        if (top.same)
            addRow(head, songsText(top.same).replace(QLatin1String(" song"), top.rows.isEmpty() ? QLatin1String(" song") : QLatin1String(" more song"))
                             + QStringLiteral(", nothing to change"), top.sameBytes);
    }
    m_filling = false;
    for (QTreeWidgetItem *item : std::as_const(chips)) updateChip(item);
    updateTotals();
}

void DevicePage::updateTotals() {
    qint64 onPhone = 0, room = 0, copy = 0, count[8] = {};
    for (qint64 size : std::as_const(m_listing.songs)) onPhone += size;
    for (const SyncSong &song : std::as_const(m_plan.songs)) {
        int fate = song.fate;
        if (fate == SyncSong::Remove || fate == SyncSong::Keep)
            fate = m_ticks.value(SyncPlan::key(song.path), fate == SyncSong::Remove) ? SyncSong::Remove : SyncSong::Keep;
        ++count[fate];
        if (fate == SyncSong::Add || fate == SyncSong::Update) copy += song.size;
        if (fate == SyncSong::Add) room += song.size;
        if (fate == SyncSong::Remove) room -= song.size;
    }

    const bool sized = m_listing.ok && m_listing.capacity > 0;
    m_bar->setVisible(sized);
    m_free->setVisible(sized);
    m_music->setText(m_listing.ok ? QStringLiteral("Music ") + sizeText(onPhone) : QString());
    if (sized) {
        const qint64 other = qMax<qint64>(0, m_listing.capacity - m_listing.free - onPhone);
        if (width() >= kNarrow)
            m_music->setText(QStringLiteral("Music %1, other files %2").arg(sizeText(onPhone), sizeText(other)));
        m_free->setText(QStringLiteral("%1 free of %2").arg(sizeText(m_listing.free), sizeText(m_listing.capacity)));
        m_bar->setShares(double(onPhone) / double(m_listing.capacity), double(other) / double(m_listing.capacity));
    }
    m_link->setText(m_listing.ok ? QStringLiteral("USB, ") + songsText(m_listing.songs.size()) : QStringLiteral("USB, File transfer"));

    if (!m_listing.ok) {
        m_status->clear();
        if (!m_job && !m_listing.error.isEmpty())
            showNotice(Notice::Failed, QStringLiteral("Could not read the phone."),
                       m_listing.error + QStringLiteral(".\nUnlock it, check that its USB mode is File transfer, then press Scan."));
        return;
    }
    QStringList parts;
    if (count[SyncSong::Add]) parts << QStringLiteral("add %1").arg(QLocale().toString(count[SyncSong::Add]));
    if (count[SyncSong::Update]) parts << QStringLiteral("update %1").arg(QLocale().toString(count[SyncSong::Update]));
    if (count[SyncSong::Rename]) parts << QStringLiteral("rename %1").arg(QLocale().toString(count[SyncSong::Rename]));
    if (count[SyncSong::Remove]) parts << QStringLiteral("delete %1").arg(QLocale().toString(count[SyncSong::Remove]));
    QString status = parts.isEmpty() ? QStringLiteral("The phone matches the ticked folders.")
                                     : QStringLiteral("A sync would %1.").arg(parts.join(QStringLiteral(", ")));
    if (copy) status += QStringLiteral(" %1 to copy.").arg(sizeText(copy));
    if (count[SyncSong::Keep]) status += QStringLiteral(" %1 only on the phone, kept.").arg(songsText(count[SyncSong::Keep]));
    m_status->setText(status);
    if (m_job) return;

    if (!m_plan.twice.isEmpty()) {
        showNotice(Notice::Twice, QStringLiteral("Two ticked folders are called %1.").arg(m_plan.twice),
                   QStringLiteral("They would share one folder on the phone. Untick one of them."));
    } else if (!m_plan.blocked.isEmpty()) {
        showNotice(Notice::Blocked, m_plan.blocked.join(QStringLiteral(", ")) + QStringLiteral(" cannot be read on this PC."),
                   QStringLiteral("A drive may not be plugged in. Its songs on the phone are left alone, and nothing can sync until it is back or unticked."));
    } else if (m_listing.songs.isEmpty() && !m_record.songs.isEmpty()) {
        showNotice(Notice::Failed, QStringLiteral("The phone lists no music."),
                   QStringLiteral("It had some before. Unlock the phone and press Scan."));
    } else if (m_listing.capacity > 0 && room > m_listing.free) {
        showNotice(Notice::Full, QStringLiteral("This does not fit on the phone."),
                   QStringLiteral("It needs %1 and %2 is free.").arg(sizeText(room), sizeText(m_listing.free)));
    } else {
        QString text = QStringLiteral("This build shows what a sync would do and never changes the phone.");
        if (m_plan.unclear)
            text += QStringLiteral(" %1 left out, because the phone would give another song the same name.").arg(songsText(m_plan.unclear));
        showNotice(Notice::Preview, QStringLiteral("Preview only."), text);
    }
}

void DevicePage::showNotice(Notice notice, const QString &title, const QString &text) {
    m_notice = notice;
    m_noticeBox->setVisible(notice != Notice::None);
    m_noticeText->setText(text.isEmpty() ? title : title + QLatin1Char(' ') + text);
    m_find->setVisible(notice == Notice::Blocked);
    m_again->setVisible(notice == Notice::Blocked);
    m_stop->setVisible(notice == Notice::Reading);
}

void DevicePage::addFolder() {
    const QString path = waOpenDirectory(this, QStringLiteral("Add a folder to keep on the phone"));
    if (path.isEmpty()) return;
    for (int i = 0; i < m_folders.size(); ++i) {
        if (QDir(m_folders.at(i).path) != QDir(path)) continue;
        m_folders[i].on = true;
        compare();
        return;
    }
    m_record.folders.append({QDir(path).absolutePath(), true});
    scan(!m_listing.ok);
}

// Points the first missing folder at another place.
void DevicePage::findFolder() {
    for (int i = 0; i < m_folders.size(); ++i) {
        if (!m_folders.at(i).on || m_folders.at(i).state == SyncFolder::Ready) continue;
        const QString path = waOpenDirectory(this, QStringLiteral("Find the folder ") + m_folders.at(i).name());
        if (path.isEmpty()) return;
        for (auto &folder : m_record.folders) {
            if (folder.first == m_folders.at(i).path) folder.first = QDir(path).absolutePath();
        }
        scan(false);
        return;
    }
}

void DevicePage::diagnose() {
    showDiagnosis(this, diagnosis(&m_listing, qEnvironmentVariable("WINAMP_USB_DEVICES")), m_colors);
}

PhoneWatcher::PhoneWatcher(LibraryView *view, MediaIndex *index, const QString &recordFolder, QObject *parent)
    : QObject(parent), m_view(view), m_index(index), m_records(recordFolder),
      m_usbDevices(qEnvironmentVariable("WINAMP_USB_DEVICES")) {
    auto *none = new NoPhonePage(m_usbDevices);
    none->setColors(view->colors());
    connect(view, &LibraryView::colorsChanged, none, [none](const LibraryColors &colors) { none->setColors(colors); });
    view->setDevicesPage(none);
    auto *timer = new QTimer(this);
    timer->setInterval(3000);
    connect(timer, &QTimer::timeout, this, &PhoneWatcher::look);
    timer->start();
    QTimer::singleShot(0, this, &PhoneWatcher::look);
}

PhoneWatcher::~PhoneWatcher() {
    // Their threads must not outlive the program by much.
    for (DevicePage *page : std::as_const(m_pages)) page->stopReading();
    DevicePage::waitForReaders(3000);
}

void PhoneWatcher::look() {
    if (!m_view->isVisible()) return;
    const QVector<UsbPhone> phones = m_usbDevices.isEmpty() ? Phone::connected() : Phone::connected(m_usbDevices);
    QSet<QString> here;
    for (const UsbPhone &phone : phones) {
        const QString id = phone.key();
        if (here.contains(id)) continue; // two phones without a serial number
        here.insert(id);
        if (DevicePage *page = m_pages.value(id)) {
            page->setPhone(phone);
            continue;
        }
        auto *page = new DevicePage(phone, m_index, m_records + QLatin1Char('/') + id + QStringLiteral(".json"));
        page->setColors(m_view->colors());
        connect(m_view, &LibraryView::colorsChanged, page, &DevicePage::setColors);
        m_pages.insert(id, page);
        connect(page, &DevicePage::named, this, [this, id, page](const QString &name) { m_view->addDevice(id, name, page); });
        m_view->addDevice(id, phone.name, page);
    }
    for (const QString &id : m_pages.keys()) {
        if (here.contains(id)) continue;
        m_pages.remove(id);
        m_view->removeDevice(id);
    }
}
