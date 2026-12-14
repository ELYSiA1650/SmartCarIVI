#ifndef MUSIC_WIDGET_H
#define MUSIC_WIDGET_H

#include "car_module.h"
#include <QProcess>
#include <QTimer>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QStringList>

class VinylVisualizer : public QWidget
{
    Q_OBJECT
public:
    explicit VinylVisualizer(QWidget *parent = 0);
    void setPlaying(bool playing);
    void setTrackTitle(const QString &title);

protected:
    void paintEvent(QPaintEvent *event);

private slots:
    void onAnimTick();

private:
    bool m_playing;
    int m_angle;
    int m_bars[12];
    QString m_title;
    QTimer *m_timer;
};

class MusicWidget : public CarModuleWidget
{
    Q_OBJECT
public:
    explicit MusicWidget(QWidget *parent = 0);
    ~MusicWidget();

    QString moduleId() const { return "music"; }
    QString moduleTitle() const { return QString::fromUtf8("音乐"); }
    QString moduleSubtitle() const { return QString::fromUtf8("车载音频播放器"); }

    QString currentTrackName() const;
    bool isPlaying() const { return m_isPlaying && !m_isPaused; }

signals:
    void trackInfoChanged(const QString &trackName, bool playing);

public slots:
    void scanMusicFiles();
    void playIndex(int index);
    void togglePlayPause();
    void playPrev();
    void playNext();
    void stopPlayback();

private slots:
    void onItemDoubleClicked(QListWidgetItem *item);
    void onMplayerOutput();
    void onMplayerFinished(int exitCode, QProcess::ExitStatus status);
    void onQueryTimer();
    void onSeekPressed();
    void onSeekReleased();
    void onVolumeChanged(int value);
    void onCyclePlayMode();

private:
    enum PlayMode { ModeLoopAll = 0, ModeSingle = 1, ModeShuffle = 2 };

    void setupUi();
    void sendMplayerCmd(const QString &cmd);
    QString formatSeconds(int sec) const;
    void startDemoMode();

    QListWidget *m_listWidget;
    VinylVisualizer *m_visualizer;
    QLabel *m_titleLabel;
    QLabel *m_sourceLabel;
    QLabel *m_timeCurLabel;
    QLabel *m_timeTotalLabel;
    QLabel *m_volLabel;
    QSlider *m_progressSlider;
    QSlider *m_volSlider;
    QPushButton *m_btnPlay;
    QPushButton *m_btnMode;

    QStringList m_filePaths;
    int m_currentIndex;
    bool m_isPlaying;
    bool m_isPaused;
    bool m_demoMode;
    bool m_userSeeking;
    int m_durationSec;
    int m_positionSec;
    PlayMode m_playMode;

    QProcess *m_player;
    QTimer *m_queryTimer;
};

#endif // MUSIC_WIDGET_H
