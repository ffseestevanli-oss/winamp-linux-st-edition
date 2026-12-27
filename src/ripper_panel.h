// ripper_panel.h — the Stream Ripper under the station list
#pragma once

#include <QTimer>
#include <QWidget>
#include "skin_button.h"
#include "stream_ripper.h"

class QBoxLayout;
class QCheckBox;
class QComboBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QRadioButton;
class QScrollArea;
class QTreeWidget;

class RipperPanel : public QWidget {
    Q_OBJECT
    friend class TestRipper;
public:
    explicit RipperPanel(QWidget *parent = nullptr);

    StreamRipper *ripper() const { return m_ripper; }
    // The station that Record would take. An empty name means none is chosen.
    void setStation(const StreamRipper::Station &station, const QString &format);
    void setButtonLook(const SkinButtonLook &look);
    void setCompact(bool on);

    // The lamp: grey, red while recording, yellow while the station is away
    QPixmap lamp(int side) const;
    static QString clockText(double seconds);
    // The list, selection and line colors, for the style sheet of the library
    static QString styleSheet();

signals:
    void changed();                                    // the state or the time
    void listenRequested(const QString &url, const QString &name);
    void playRequested(const QStringList &files);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void record();
    void refresh();       // everything
    void refreshTime();
    void fillFiles();
    void arrange();
    void fitOptions();
    void probe();
    void save() const;
    void browse();
    QString folder() const;

    StreamRipper *m_ripper;
    StreamRipper::Station m_station;
    QString m_format;
    StationStream *m_probe;   // asks a chosen station whether it sends titles
    QTimer m_probeSoon;
    QString m_probed;         // the address that was asked
    bool m_silent = false;    // and it sends none
    bool m_compact = false;

    QBoxLayout *m_head;
    QLabel *m_lamp, *m_name, *m_line, *m_clock, *m_size, *m_tail, *m_path;
    QPushButton *m_record, *m_stop;
    SkinButton *m_browse, *m_open, *m_play, *m_again;
    QWidget *m_options, *m_finished;
    QScrollArea *m_scroll;
    QGridLayout *m_grid;
    QLabel *m_saveTo, *m_saveAs, *m_stopLabel;
    QLineEdit *m_folder;
    QRadioButton *m_songs, *m_long;
    QCheckBox *m_keep, *m_listen;
    QComboBox *m_until;
    QTreeWidget *m_files;
};
