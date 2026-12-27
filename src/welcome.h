// welcome.h — the setup a new user sees before the player opens
#pragma once

#include <QDialog>
#include <QPixmap>
#include <QStringList>
#include <QVector>

class MediaIndex;
class QBoxLayout;
class QLabel;
class QListWidget;
class QProgressBar;
class QPushButton;
class QRadioButton;
class QStackedWidget;
class QToolButton;
class SkinCard;

// Four pages: a greeting, the skin and its color, the library folders, and a
// goodbye. It wears the chosen color itself. The library folders are set, and
// read, as soon as that page is left. The skin is for the caller to apply.
class WelcomeWindow : public QDialog {
    Q_OBJECT
public:
    enum Page { Hello, Look, Music, Done };

    // `skin` and `color` are what the player has now.
    WelcomeWindow(MediaIndex *index, const QString &skin, const QString &color, QWidget *parent = nullptr);

    // True once "Next" was pressed below the skins. Before that, the player keeps what it has.
    bool lookChosen() const { return m_lookChosen; }
    QString skin() const;
    // Empty for the skin's own color
    QString color() const;

    QStringList folders() const;
    void addFolder(const QString &folder);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QWidget *createHello();
    QWidget *createLook();
    QWidget *createMusic();
    QWidget *createDone();
    void go(int page);
    void next();
    void setColor(const QString &id);
    static bool hasColor(const QString &skin);
    void restyle();
    void updateFolders();
    void updateScan(int done, int total);
    SkinCard *addCard(const QString &skin, const QString &name, const QString &text, const QPixmap &picture);

    MediaIndex *m_index;
    QStackedWidget *m_pages;
    QPushButton *m_back, *m_next;
    QWidget *m_dots;
    QVector<SkinCard *> m_cards;
    QBoxLayout *m_lookLayout = nullptr;
    QVector<QBoxLayout *> m_pairs;      // the smaller cards, two in a row
    QWidget *m_palette = nullptr;
    QLabel *m_colorName = nullptr;
    QVector<QToolButton *> m_swatches;
    QToolButton *m_custom = nullptr;
    QListWidget *m_folderList = nullptr;
    QPushButton *m_removeFolder = nullptr;
    QLabel *m_folderHint = nullptr;
    QLabel *m_scanText = nullptr;
    QProgressBar *m_scanBar = nullptr;
    QString m_soberDir, m_ownColor, m_color, m_headingFont;
    bool m_lookChosen = false;
};
