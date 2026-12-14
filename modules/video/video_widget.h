#ifndef VIDEO_WIDGET_H
#define VIDEO_WIDGET_H

#include "car_module.h"
#include <QProcess>
#include <QTimer>
#include <QWidget>
#include <QFrame>
#include <QLabel>
#include <QSlider>
#include <QPushButton>
#include <QListWidget>
#include <QStringList>

class VideoWidget : public CarModuleWidget
{
    Q_OBJECT
public:
    explicit VideoWidget(QWidget *parent = 0);
    ~VideoWidget();

    QString moduleId() const { return "video"; }
    QString moduleTitle() const { return QString::fromUtf8("视频"); }
    QString moduleSubtitle() const { return QString::fromUtf8("车载高清影音播放"); }

    void onModuleDeactivated();

public slots:
    void scanVideoFiles();
    void playIndex(int index);
    void togglePlayPause();
    void stopPlayback();
    void seekRelative(int deltaSec);

private slots:
    void onVideoItemClicked(QListWidgetItem *item);
    void onSeekBack();
    void onSeekForward();
    void onToggleFullView();
    void onMplayerOutput();
    void onMplayerFinished(int exitCode, QProcess::ExitStatus status);
    void onQueryTimer();
    void onSeekPressed();
    void onSeekReleased();

private:
    void setupUi();
    void sendMplayerCmd(const QString &cmd);
    QString formatSeconds(int sec) const;

    QWidget *m_videoCanvas;
    QLabel *m_placeholderLabel;
    QFrame *m_sidePanel;
    QListWidget *m_listWidget;
    QLabel *m_titleLabel;
    QLabel *m_timeLabel;
    QSlider *m_progressSlider;
    QPushButton *m_btnPlay;
    QPushButton *m_btnFull;

    QStringList m_videoPaths;
    int m_currentIndex;
    bool m_isPlaying;
    bool m_isPaused;
    bool m_fullView;
    bool m_userSeeking;
    int m_durationSec;
    int m_positionSec;

    QProcess *m_player;
    QTimer *m_queryTimer;
};

#endif // VIDEO_WIDGET_H
