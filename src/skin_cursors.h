// skin_cursors.h — mouse cursors of classic skins (.cur files, still or animated)
#pragma once

#include <QByteArray>
#include <QCursor>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVector>
#include <QWidget>

struct CursorFrame {
    QImage image;
    QPoint hotspot;
    int msecs = 0; // how long an animation shows this frame
};

// Reads a Windows cursor. Skins give animated cursors (RIFF ACON, normally .ani)
// the .cur extension too, so the contents decide. Empty when it cannot be read.
QVector<CursorFrame> decodeCursorFile(const QByteArray &data);

class SkinCursors : public QObject {
    Q_OBJECT
public:
    static SkinCursors &instance();

    // Take the cursors of the classic skin in this folder. An empty path drops them.
    void load(const QString &skinDir);

    // Give a widget the cursor of a skin area, such as "VOLBAL" or "PTBAR". An area
    // without its own file uses the one of the area around it. With no file at all,
    // or an empty area, the widget gets the desktop's own cursor of this shape.
    void set(QWidget *widget, const char *area, Qt::CursorShape shape = Qt::ArrowCursor);

    // The file that an area resolves to in this skin, or an empty string.
    QByteArray fileFor(QByteArray area) const;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Animation {
        QVector<QCursor> frames;
        QVector<int> msecs;
        int total = 0;
    };
    struct Use {
        QPointer<QWidget> widget;
        QByteArray area;
        Qt::CursorShape shape = Qt::ArrowCursor;
        QByteArray file;
        int frame = -1;
    };

    SkinCursors();
    void apply(Use &use);
    void animate();
    int frameNow(const Animation &cursor, int *untilNext) const;

    QHash<QByteArray, Animation> m_cursors;
    QVector<Use> m_uses;
    QElapsedTimer m_clock;
    QTimer m_timer;
};
