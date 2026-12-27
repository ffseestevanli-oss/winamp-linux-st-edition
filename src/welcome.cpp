#include "welcome.h"
#include "app_theme.h"
#include "file_dialogs.h"
#include "media_index.h"
#include "modern_skin.h"
#include "skin_color.h"
#include "skin_list.h"

#include <QButtonGroup>
#include <QFontDatabase>
#include <QLabel>
#include <QLayout>
#include <QListWidget>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QScroller>
#include <QStackedWidget>
#include <QToolButton>

namespace {
// Below these widths, things stand on top of each other.
constexpr int kNarrow = 600, kNarrowPair = 740;
constexpr QRgb kDark = 0xff121214;

const QString kSober = QLatin1String(kDefaultSkin);
const QString kParty = QStringLiteral("builtin:Steventechno-Party");
const QString kRetroParty = QStringLiteral("builtin:Steventechno-Retro-Party");
const QString kRetroSober = QStringLiteral("builtin:Steventechno-Retro-Sober");

// Left to right, then on to the next line
class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget *parent, int gap) : QLayout(parent), m_gap(gap) { setContentsMargins(0, 0, 0, 0); }
    ~FlowLayout() override { qDeleteAll(m_items); }
    void addItem(QLayoutItem *item) override { m_items.append(item); }
    int count() const override { return m_items.size(); }
    QLayoutItem *itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem *takeAt(int i) override { return i >= 0 && i < m_items.size() ? m_items.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return place(QRect(0, 0, width, 0), false); }
    QSize minimumSize() const override {
        QSize size;
        for (const QLayoutItem *item : m_items) size = size.expandedTo(item->minimumSize());
        return size;
    }
    QSize sizeHint() const override { return minimumSize(); }
    void setGeometry(const QRect &rect) override {
        QLayout::setGeometry(rect);
        place(rect, true);
    }

private:
    int place(const QRect &rect, bool move) const {
        int x = rect.x(), y = rect.y(), line = 0;
        for (QLayoutItem *item : m_items) {
            const QSize size = item->sizeHint();
            if (x > rect.x() && x + size.width() > rect.x() + rect.width()) {
                x = rect.x();
                y += line + m_gap;
                line = 0;
            }
            if (move) item->setGeometry(QRect(QPoint(x, y), size));
            x += size.width() + m_gap;
            line = qMax(line, size.height());
        }
        return y + line - rect.y();
    }

    QVector<QLayoutItem *> m_items;
    int m_gap;
};

// A round color, with a ring while it is the chosen one or has the focus
class Swatch : public QToolButton {
public:
    Swatch(const QString &id, const QString &name, QWidget *parent) : QToolButton(parent), id(id) {
        setFixedSize(28, 28);
        setCheckable(true);
        setToolTip(name);
        setAccessibleName(name);
        setCursor(Qt::PointingHandCursor);
    }
    const QString id;

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool ring = isChecked() || hasFocus() || underMouse();
        if (ring) {
            QColor line = palette().color(QPalette::WindowText);
            if (!isChecked()) line.setAlpha(110);
            p.setPen(QPen(line, 2));
            p.drawEllipse(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5));
        }
        p.drawPixmap(4, 4, SkinAccent::fromId(id).sample(20, devicePixelRatioF(), isChecked()));
    }
};

// Where the setup is: one dot for each page
class Dots : public QWidget {
public:
    Dots(QStackedWidget *pages, QWidget *parent) : QWidget(parent), m_pages(pages) {
        setFixedSize(pages->count() * 16, 12);
    }
    QColor accent;

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        for (int i = 0; i < m_pages->count(); ++i) {
            const bool here = i == m_pages->currentIndex();
            p.setBrush(here ? accent
                            : AppTheme::mix(palette().color(QPalette::Window), palette().color(QPalette::WindowText), .3));
            p.drawEllipse(QPointF(i * 16 + 6, 6), here ? 5 : 3.5, here ? 5 : 3.5);
        }
    }

private:
    QStackedWidget *m_pages;
};

QLabel *text(const QString &words, const char *name = nullptr) {
    auto *label = new QLabel(words);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    if (name) label->setObjectName(QLatin1String(name));
    return label;
}

QPixmap skinPicture(const QString &skin, const char *file = "screenshot.png") {
    return skinImage({resolveSkinForLoad(skin)}, QLatin1String(file));
}

// Everything in a page can be reached on a small screen too.
QScrollArea *scrolling(QWidget *content) {
    auto *area = new QScrollArea;
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidget(content);
    QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
    return area;
}
} // namespace

// One skin to choose: its picture, name and description. A click anywhere counts.
class SkinCard : public QFrame {
public:
    SkinCard(const QString &skin, const QString &name, const QString &words, const QPixmap &picture)
        : skin(skin), radio(new QRadioButton(name)), m_picture(new QLabel), m_source(picture) {
        setCursor(Qt::PointingHandCursor);
        m_picture->setAlignment(Qt::AlignCenter);
        radio->setObjectName("cardName");
        radio->setAccessibleDescription(words);
        row = new QBoxLayout(QBoxLayout::LeftToRight, this);
        row->setContentsMargins(12, 12, 12, 12);
        row->setSpacing(14);
        row->addWidget(m_picture, 0, Qt::AlignTop | Qt::AlignLeft);
        side = new QVBoxLayout;
        side->setSpacing(6);
        side->addWidget(radio);
        side->addWidget(text(words, "faded"));
        row->addLayout(side, 1);
        QObject::connect(radio, &QRadioButton::toggled, this, [this] { update(); });
    }

    void setPicture(const QPixmap &picture) {
        m_source = picture;
        setPictureWidth(m_width);
    }
    void setPictureWidth(int width) {
        m_width = width;
        if (m_source.isNull() || width <= 0) return;
        const double ratio = devicePixelRatioF();
        QPixmap small = m_source.scaledToWidth(qRound(width * ratio), Qt::SmoothTransformation);
        small.setDevicePixelRatio(ratio);
        m_picture->setPixmap(small);
    }

    const QString skin;
    QColor accent; // the style sheet keeps the palette from following it
    QRadioButton *radio;
    QBoxLayout *row;
    QVBoxLayout *side;

protected:
    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && rect().contains(event->pos())) radio->setChecked(true);
    }
    void paintEvent(QPaintEvent *) override {
        const QPalette &pal = palette();
        const bool on = radio->isChecked();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor base = pal.color(QPalette::Base);
        p.setBrush(on ? AppTheme::mix(base, accent, .1) : base);
        p.setPen(QPen(on ? accent : AppTheme::mix(base, pal.color(QPalette::Text), .2), on ? 2 : 1));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 8, 8);
    }

private:
    QLabel *m_picture;
    QPixmap m_source;
    int m_width = 0;
};

WelcomeWindow::WelcomeWindow(MediaIndex *index, const QString &skin, const QString &color, QWidget *parent)
    : QDialog(parent), m_index(index), m_soberDir(resolveSkinForLoad(kSober)) {
    setWindowTitle(QStringLiteral("Welcome to Winamp"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    ModernSkinEngine sober;
    if (!m_soberDir.isEmpty() && sober.loadSkin(m_soberDir)) m_ownColor = sober.layout.defaultAccent();
    m_color = SkinAccent::fromId(color).isValid() ? color : m_ownColor;
    m_headingFont = QFontDatabase::applicationFontFamilies(QFontDatabase::addApplicationFont(
        m_soberDir + "/fonts/SteventechnoDisplay-Bold.ttf")).value(0);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_pages = new QStackedWidget;
    m_pages->addWidget(createHello());
    m_pages->addWidget(createLook());
    m_pages->addWidget(createMusic());
    m_pages->addWidget(createDone());
    layout->addWidget(m_pages, 1);

    auto *bar = new QHBoxLayout;
    bar->setContentsMargins(20, 12, 20, 16);
    bar->setSpacing(10);
    m_dots = new Dots(m_pages, this);
    m_back = new QPushButton("Back");
    m_next = new QPushButton;
    m_back->setAutoDefault(false);
    m_next->setDefault(true);
    m_next->setObjectName("next");
    for (QPushButton *button : {m_back, m_next}) button->setMinimumSize(96, 34);
    bar->addWidget(m_dots);
    bar->addStretch();
    bar->addWidget(m_back);
    bar->addWidget(m_next);
    layout->addLayout(bar);
    connect(m_back, &QPushButton::clicked, this, [this] { go(m_pages->currentIndex() - 1); });
    connect(m_next, &QPushButton::clicked, this, &WelcomeWindow::next);

    connect(m_index, &MediaIndex::scanProgress, this, &WelcomeWindow::updateScan);
    connect(m_index, &MediaIndex::scanFinished, this, [this] { updateScan(0, 0); });

    // The skin in use, or the first one there is
    SkinCard *chosen = m_cards.value(0);
    for (SkinCard *card : std::as_const(m_cards))
        if (card->skin == currentSkinPath(skin)) chosen = card;
    if (chosen) chosen->radio->setChecked(true);
    if (m_palette) m_palette->setVisible(hasColor(this->skin()));
    setColor(m_color);

    setMinimumSize(300, 320);
    const QScreen *display = screen();
    resize(QSize(760, 640).boundedTo(display ? display->availableSize() - QSize(0, 40) : QSize(760, 640)));
    go(Hello);
}

QWidget *WelcomeWindow::createHello() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 12);
    layout->setSpacing(14);
    auto *icon = new QLabel;
    icon->setPixmap(windowIcon().pixmap(QSize(112, 112), devicePixelRatioF()));
    icon->setAlignment(Qt::AlignCenter);
    auto *title = text("Welcome to Winamp!", "bigTitle");
    auto *words = text("It's Winamp, ported to Linux, tweaked by Steventechno.", "lead");
    auto *steps = text("Choose how it looks, show it where your music is, and you're ready to play.", "faded");
    layout->addStretch();
    layout->addWidget(icon);
    for (QLabel *label : {title, words, steps}) {
        label->setAlignment(Qt::AlignCenter);
        layout->addWidget(label);
    }
    layout->addStretch();
    return scrolling(page);
}

SkinCard *WelcomeWindow::addCard(const QString &skin, const QString &name, const QString &words,
                                 const QPixmap &picture) {
    auto *card = new SkinCard(skin, name, words, picture);
    m_cards.append(card);
    return card;
}

QWidget *WelcomeWindow::createLook() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    m_lookLayout = layout;
    layout->setSpacing(10);
    layout->addWidget(text("Choose your Winamp!", "title"));
    layout->addWidget(text("You can change it any time under Skins in the right-click menu.", "faded"));

    // Skins that are not installed are left out.
    if (!m_soberDir.isEmpty()) {
        SkinCard *sober = addCard(kSober, "Steventechno Sober",
                                  "Frosted glass in calm greys, with one color of your choice.", QPixmap());
        m_palette = new QWidget;
        auto *box = new QVBoxLayout(m_palette);
        box->setContentsMargins(0, 2, 0, 0);
        box->setSpacing(2);
        m_colorName = text(QString());
        box->addWidget(m_colorName);
        // Plain colors, their pastel versions, and the rest
        FlowLayout *flow = nullptr;
        const auto startRow = [&] {
            auto *row = new QWidget;
            flow = new FlowLayout(row, 2);
            box->addWidget(row);
        };
        const auto add = [&](const SkinAccent::Choice &choice, const QString &name) {
            auto *swatch = new Swatch(choice.id, name, flow->parentWidget());
            flow->addWidget(swatch);
            m_swatches.append(swatch);
            connect(swatch, &QToolButton::clicked, this, [this, id = choice.id] { setColor(id); });
        };
        startRow();
        for (const auto &choice : SkinAccent::solids()) add(choice, choice.name);
        startRow();
        for (const auto &choice : SkinAccent::pastels()) add(choice, "Pastel " + choice.name.toLower());
        startRow();
        for (const auto &choice : SkinAccent::blends()) add(choice, choice.name);
        m_custom = new QToolButton;
        m_custom->setText("Custom...");
        m_custom->setObjectName("custom");
        m_custom->setFixedHeight(28);
        m_custom->setCursor(Qt::PointingHandCursor);
        flow->addWidget(m_custom);
        connect(m_custom, &QToolButton::clicked, this, [this] {
            auto *dialog = new SkinColorDialog(m_color, this);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(dialog, &SkinColorDialog::colorChosen, this, &WelcomeWindow::setColor);
            dialog->open();
        });
        QSizePolicy stay = m_palette->sizePolicy();
        stay.setRetainSizeWhenHidden(true);
        m_palette->setSizePolicy(stay);
        sober->side->addWidget(m_palette);
        layout->addWidget(sober);
    }

    // The rest stand two in a row.
    const auto addSmall = [&](const QString &skin, const char *name, const char *words, const QPixmap &picture) {
        if (m_pairs.isEmpty() || m_pairs.last()->count() == 2) {
            m_pairs.append(new QBoxLayout(QBoxLayout::LeftToRight));
            m_pairs.last()->setSpacing(10);
            layout->addLayout(m_pairs.last());
        }
        m_pairs.last()->addWidget(addCard(skin, name, words, picture), 1);
    };
    if (!resolveSkinForLoad(kParty).isEmpty())
        addSmall(kParty, "Steventechno Party", "Frosted glass, rainbow edges and colorful buttons.", skinPicture(kParty));
    if (!resolveSkinForLoad(kRetroParty).isEmpty())
        addSmall(kRetroParty, "Steventechno Retro Party", "Glossy rainbow buttons, laid out like Winamp's Bento.",
                 skinPicture(kRetroParty));
    if (!resolveSkinForLoad(kRetroSober).isEmpty())
        addSmall(kRetroSober, "Steventechno Retro Sober", "The same in greys, with the color you choose.", QPixmap());
    const QString classic = defaultClassicSkinDir();
    if (!classic.isEmpty())
        addSmall(classic, "Winamp Classic", "The one you remember, with separate windows that snap together.",
                 classicSkinPicture(classic));
    layout->addStretch();

    auto *group = new QButtonGroup(this);
    for (SkinCard *card : std::as_const(m_cards)) {
        card->side->addStretch();
        group->addButton(card->radio);
        connect(card->radio, &QRadioButton::toggled, this, [this](bool on) {
            if (!on) return;
            if (m_palette) m_palette->setVisible(hasColor(skin()));
            restyle();
        });
    }
    return scrolling(page);
}

QWidget *WelcomeWindow::createMusic() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 6);
    layout->setSpacing(10);
    layout->addWidget(text("Set your Library folders", "title"));
    layout->addWidget(text("Your library shows the music in these folders, and in every folder inside them.", "faded"));
    m_folderList = new QListWidget;
    m_folderList->setMinimumHeight(90);
    m_folderList->setTextElideMode(Qt::ElideMiddle);
    m_folderList->setAccessibleName("Library folders");
    layout->addWidget(m_folderList, 1);
    m_folderHint = text(QString(), "faded");
    layout->addWidget(m_folderHint);
    auto *row = new QHBoxLayout;
    auto *add = new QPushButton("Add folder...");
    m_removeFolder = new QPushButton("Remove");
    for (QPushButton *button : {add, m_removeFolder}) {
        button->setAutoDefault(false);
        button->setMinimumHeight(34);
        row->addWidget(button);
    }
    row->addStretch();
    layout->addLayout(row);
    connect(add, &QPushButton::clicked, this, [this] {
        addFolder(waOpenDirectory(this, "Add a music folder"));
    });
    connect(m_removeFolder, &QPushButton::clicked, this, [this] {
        delete m_folderList->currentItem();
        updateFolders();
    });
    connect(m_folderList, &QListWidget::currentRowChanged, this, &WelcomeWindow::updateFolders);
    for (const QString &folder : m_index->folders())
        if (QDir(folder).exists()) addFolder(folder);
    updateFolders();
    return page;
}

QWidget *WelcomeWindow::createDone() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 12);
    layout->setSpacing(14);
    auto *icon = new QLabel;
    icon->setPixmap(windowIcon().pixmap(QSize(112, 112), devicePixelRatioF()));
    icon->setAlignment(Qt::AlignCenter);
    m_scanText = text(QString(), "faded");
    m_scanBar = new QProgressBar;
    m_scanBar->setTextVisible(false);
    m_scanBar->setFixedSize(220, 6);
    QSizePolicy stay = m_scanBar->sizePolicy();
    stay.setRetainSizeWhenHidden(true);
    m_scanBar->setSizePolicy(stay);
    layout->addStretch();
    layout->addWidget(icon);
    for (QLabel *label : {text("All Set!", "bigTitle"),
                          text("Enjoy whipping the Llama's ass again!", "lead"), m_scanText}) {
        label->setAlignment(Qt::AlignCenter);
        layout->addWidget(label);
    }
    layout->addWidget(m_scanBar, 0, Qt::AlignCenter);
    layout->addStretch();
    return scrolling(page);
}

QString WelcomeWindow::skin() const {
    for (const SkinCard *card : m_cards)
        if (card->radio->isChecked()) return card->skin;
    return QString();
}

QString WelcomeWindow::color() const { return m_color == m_ownColor ? QString() : m_color; }

QStringList WelcomeWindow::folders() const {
    QStringList out;
    for (int i = 0; i < m_folderList->count(); ++i)
        out << m_folderList->item(i)->data(Qt::UserRole).toString();
    return out;
}

void WelcomeWindow::addFolder(const QString &folder) {
    if (folder.isEmpty()) return;
    const QString path = QDir::cleanPath(folder);
    int row = folders().indexOf(path);
    if (row < 0) {
        auto *item = new QListWidgetItem(QDir::toNativeSeparators(path), m_folderList);
        item->setData(Qt::UserRole, path);
        item->setToolTip(path);
        row = m_folderList->count() - 1;
    }
    m_folderList->setCurrentRow(row);
    updateFolders();
}

void WelcomeWindow::updateFolders() {
    m_removeFolder->setEnabled(m_folderList->currentItem());
    m_folderHint->setText(m_folderList->count() ? "You can change this later with the Folders... button in the library."
                                                : "No folders yet. You can also add them later with the Folders... button in the library.");
}

void WelcomeWindow::next() {
    switch (m_pages->currentIndex()) {
    case Look:
        m_lookChosen = true;
        break;
    case Music:
        m_index->setFolders(folders()); // reads them, unless they are the same as before
        if (!m_index->isScanning() && !m_index->folders().isEmpty()) m_index->rescan();
        updateScan(0, 0);
        break;
    case Done:
        accept();
        return;
    }
    go(m_pages->currentIndex() + 1);
}

void WelcomeWindow::go(int page) {
    m_pages->setCurrentIndex(qBound(0, page, m_pages->count() - 1));
    page = m_pages->currentIndex();
    m_back->setVisible(page > Hello);
    m_next->setText(page == Hello ? "Let's go" : page == Done ? "Open Winamp" : "Next");
    m_next->setFocus();
    m_dots->setAccessibleName(QStringLiteral("Page %1 of %2").arg(page + 1).arg(m_pages->count()));
    m_dots->update();
}

void WelcomeWindow::updateScan(int done, int total) {
    const QLocale locale;
    const int songs = m_index->tracks().size();
    m_scanBar->setVisible(m_index->isScanning());
    m_scanBar->setRange(0, total); // 0 of 0 shows it as busy
    m_scanBar->setValue(done);
    if (m_index->isScanning())
        m_scanText->setText(total ? QStringLiteral("Reading your music, %1 of %2 files. It goes on while you listen.")
                                        .arg(locale.toString(done), locale.toString(total))
                                  : QStringLiteral("Looking for your music..."));
    else if (m_index->folders().isEmpty())
        m_scanText->setText("Your library is empty for now. Add your music with the Folders... button in the library.");
    else if (songs == 0)
        m_scanText->setText("There is no music in your library folders yet.");
    else
        m_scanText->setText(songs == 1 ? QStringLiteral("1 song is ready in your library.")
                                       : locale.toString(songs) + " songs are ready in your library.");
}

void WelcomeWindow::setColor(const QString &id) {
    const SkinAccent accent = SkinAccent::fromId(id);
    if (accent.isValid()) m_color = id;
    QString name = m_color;
    for (QToolButton *button : std::as_const(m_swatches)) {
        const bool on = static_cast<Swatch *>(button)->id == m_color;
        button->setChecked(on);
        if (on) name = button->toolTip();
    }
    if (m_colorName) m_colorName->setText("Color: " + name);

    // The picture is a screenshot. A second one, drawn in greys and pure red,
    // covers all of it that follows the color.
    for (SkinCard *card : std::as_const(m_cards)) {
        if (!hasColor(card->skin)) continue;
        QPixmap picture = skinPicture(card->skin);
        QImage colored = skinPicture(card->skin, "preview-accent.png").toImage();
        if (!picture.isNull() && !colored.isNull()) {
            SkinAccent::fromId(m_color).tint(colored, "x");
            QPainter(&picture).drawImage(picture.rect(), colored);
        }
        card->setPicture(picture);
    }
    restyle();
}

bool WelcomeWindow::hasColor(const QString &skin) { return skin == kSober || skin == kRetroSober; }

void WelcomeWindow::restyle() {
    AppTheme t;
    t.window = QColor(28, 28, 31);
    t.base = QColor(20, 20, 22);
    t.text = t.baseText = t.buttonText = QColor(236, 236, 240);
    t.button = QColor(56, 56, 61);
    const QString now = skin();
    t.accent = hasColor(now) ? SkinAccent::fromId(m_color).at(.5)
             : now == kParty || now == kRetroParty ? QColor(255, 79, 216) : QColor(0xf5, 0x9b, 0x1c);
    if (!t.accent.isValid()) t.accent = QColor(0x29, 0xa5, 0xd7);
    t.accentText = AppTheme::readable(QColor(kDark), t.accent);
    waApplyTheme(this, t);
    static_cast<Dots *>(m_dots)->accent = t.accent;
    m_dots->update();
    for (SkinCard *card : std::as_const(m_cards)) {
        card->accent = t.accent;
        card->update();
    }
    const QString heading = m_headingFont.isEmpty() ? QString() : QStringLiteral("font-family:\"%1\";").arg(m_headingFont);
    setStyleSheet(styleSheet() + t.fill(
        "QScrollArea, QScrollArea > QWidget > QWidget {background:transparent;}"
        "#bigTitle {" + heading + "font-size:30px; font-weight:bold;}"
        "#title {" + heading + "font-size:22px; font-weight:bold;}"
        "#lead {font-size:16px;}"
        "#cardName {color:@text; font-size:15px; font-weight:bold; spacing:8px;}"
        "QRadioButton::indicator {width:12px; height:12px; border:2px solid @faded; border-radius:8px; background:@base;}"
        "QRadioButton::indicator:checked {border-color:@accent; background:qradialgradient(cx:.5, cy:.5, radius:.5,"
        " fx:.5, fy:.5, stop:0 @accent, stop:.55 @accent, stop:.65 @base, stop:1 @base);}"
        "QRadioButton::indicator:focus, QRadioButton::indicator:hover {border-color:@accent;}"
        "#next {background:@accent; color:@accentText; border-color:@accent; font-weight:bold;}"
        "#next:hover, #next:focus {border-color:@text;}"
        "#custom {background:@button; color:@buttonText; border:1px solid @line; border-radius:4px; padding:0 8px;}"
        "#custom:hover, #custom:focus {border-color:@accent;}"
        "QProgressBar {background:@button; border:none; border-radius:3px;}"
        "QProgressBar::chunk {background:@accent; border-radius:3px;}"));
}

void WelcomeWindow::resizeEvent(QResizeEvent *event) {
    QDialog::resizeEvent(event);
    const bool narrow = width() < kNarrow;
    const int margin = narrow ? 10 : 20;
    m_lookLayout->setContentsMargins(margin, 18, margin, 6);
    for (QBoxLayout *pair : std::as_const(m_pairs))
        pair->setDirection(width() < kNarrowPair ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    for (SkinCard *card : std::as_const(m_cards)) {
        const bool sober = card->skin == kSober;
        card->row->setDirection(sober && narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        card->row->setSpacing(narrow ? 10 : 14);
        // Narrow: what the margins, the card's own and the scroll bar leave
        card->setPictureWidth(sober ? (narrow ? qMin(300, width() - 64) : 270)
                                    : narrow ? qBound(40, width() - 276, 112) : 98);
    }
}
