#include "video_widget.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QDir>
#include <QFileInfo>

VideoWidget::VideoWidget(QWidget *parent)
    : CarModuleWidget(parent)
    , m_currentIndex(-1)
    , m_isPlaying(false)
    , m_isPaused(false)
    , m_fullView(false)
    , m_userSeeking(false)
    , m_durationSec(0)
    , m_positionSec(0)
{
    m_player = new QProcess(this);
    connect(m_player, SIGNAL(readyReadStandardOutput()), this, SLOT(onMplayerOutput()));
    connect(m_player, SIGNAL(finished(int, QProcess::ExitStatus)), this, SLOT(onMplayerFinished(int, QProcess::ExitStatus)));

    m_queryTimer = new QTimer(this);
    connect(m_queryTimer, SIGNAL(timeout()), this, SLOT(onQueryTimer()));

    setupUi();
    scanVideoFiles();
}

VideoWidget::~VideoWidget()
{
    stopPlayback();
}

void VideoWidget::onModuleDeactivated()
{
    // 切换出视频页面时自动停止播放，避免 mplayer 窗口覆盖其他页面
    if (m_isPlaying) {
        stopPlayback();
    }
}

void VideoWidget::setupUi()
{
    QHBoxLayout *rootLay = new QHBoxLayout(this);
    rootLay->setContentsMargins(10, 8, 10, 8);
    rootLay->setSpacing(10);

    // 左侧：视频播放画布 + 控制条
    QFrame *playerCard = new QFrame(this);
    playerCard->setObjectName("CardFrame");
    QVBoxLayout *playerLay = new QVBoxLayout(playerCard);
    playerLay->setContentsMargins(10, 8, 10, 8);
    playerLay->setSpacing(6);

    QHBoxLayout *topInfo = new QHBoxLayout();
    m_titleLabel = new QLabel(QString::fromUtf8("车载视频播放器（mplayer 硬/软解嵌入）"), playerCard);
    m_titleLabel->setObjectName("TitleLabel");
    m_timeLabel = new QLabel("00:00 / 00:00", playerCard);
    m_timeLabel->setObjectName("SubLabel");
    topInfo->addWidget(m_titleLabel, 1);
    topInfo->addWidget(m_timeLabel);

    // 原生 X11 视频嵌入画布
    m_videoCanvas = new QWidget(playerCard);
    m_videoCanvas->setAttribute(Qt::WA_NativeWindow, true);
    m_videoCanvas->setStyleSheet("background-color: #05080F; border: 1px solid #223554; border-radius: 6px;");
    m_videoCanvas->setMinimumHeight(250);
    QVBoxLayout *canvasLay = new QVBoxLayout(m_videoCanvas);
    m_placeholderLabel = new QLabel(
        QString::fromUtf8("请将 .mp4 / .avi / .mkv 视频放入\n/home/root/video 或 U盘/TF卡，\n点击右侧列表即可嵌入播放"),
        m_videoCanvas);
    m_placeholderLabel->setAlignment(Qt::AlignCenter);
    m_placeholderLabel->setStyleSheet("color: #7D95B8; font-size: 14px; background: transparent; border: none;");
    canvasLay->addWidget(m_placeholderLabel);

    // 进度条
    m_progressSlider = new QSlider(Qt::Horizontal, playerCard);
    m_progressSlider->setRange(0, 100);
    connect(m_progressSlider, SIGNAL(sliderPressed()), this, SLOT(onSeekPressed()));
    connect(m_progressSlider, SIGNAL(sliderReleased()), this, SLOT(onSeekReleased()));

    // 底部控制按钮
    QHBoxLayout *ctrlLay = new QHBoxLayout();
    ctrlLay->setSpacing(8);
    QPushButton *btnBack = new QPushButton(QString::fromUtf8("快退10s"), playerCard);
    m_btnPlay = new QPushButton(QString::fromUtf8("播放"), playerCard);
    m_btnPlay->setObjectName("PrimaryBtn");
    QPushButton *btnFwd = new QPushButton(QString::fromUtf8("快进10s"), playerCard);
    QPushButton *btnStop = new QPushButton(QString::fromUtf8("停止"), playerCard);
    m_btnFull = new QPushButton(QString::fromUtf8("隐藏列表"), playerCard);

    btnBack->setMinimumHeight(38);
    m_btnPlay->setMinimumHeight(38);
    btnFwd->setMinimumHeight(38);
    btnStop->setMinimumHeight(38);
    m_btnFull->setMinimumHeight(38);

    connect(btnBack, SIGNAL(clicked()), this, SLOT(onSeekBack()));
    connect(m_btnPlay, SIGNAL(clicked()), this, SLOT(togglePlayPause()));
    connect(btnFwd, SIGNAL(clicked()), this, SLOT(onSeekForward()));
    connect(btnStop, SIGNAL(clicked()), this, SLOT(stopPlayback()));
    connect(m_btnFull, SIGNAL(clicked()), this, SLOT(onToggleFullView()));

    ctrlLay->addWidget(btnBack);
    ctrlLay->addWidget(m_btnPlay, 1);
    ctrlLay->addWidget(btnFwd);
    ctrlLay->addWidget(btnStop);
    ctrlLay->addWidget(m_btnFull);

    playerLay->addLayout(topInfo);
    playerLay->addWidget(m_videoCanvas, 1);
    playerLay->addWidget(m_progressSlider);
    playerLay->addLayout(ctrlLay);

    // 右侧：视频列表抽屉
    m_sidePanel = new QFrame(this);
    m_sidePanel->setObjectName("CardFrame");
    m_sidePanel->setFixedWidth(210);
    QVBoxLayout *sideLay = new QVBoxLayout(m_sidePanel);
    sideLay->setContentsMargins(10, 10, 10, 10);
    sideLay->setSpacing(8);

    QHBoxLayout *sideHdr = new QHBoxLayout();
    QLabel *sideTitle = new QLabel(QString::fromUtf8("视频列表"), m_sidePanel);
    sideTitle->setObjectName("TitleLabel");
    QPushButton *btnScan = new QPushButton(QString::fromUtf8("扫描"), m_sidePanel);
    btnScan->setMinimumHeight(32);
    connect(btnScan, SIGNAL(clicked()), this, SLOT(scanVideoFiles()));
    sideHdr->addWidget(sideTitle);
    sideHdr->addStretch();
    sideHdr->addWidget(btnScan);

    m_listWidget = new QListWidget(m_sidePanel);
    connect(m_listWidget, SIGNAL(itemClicked(QListWidgetItem*)), this, SLOT(onVideoItemClicked(QListWidgetItem*)));

    sideLay->addLayout(sideHdr);
    sideLay->addWidget(m_listWidget, 1);

    rootLay->addWidget(playerCard, 1);
    rootLay->addWidget(m_sidePanel);
}

void VideoWidget::scanVideoFiles()
{
    m_videoPaths.clear();
    m_listWidget->clear();

    QStringList filters;
    filters << "*.mp4" << "*.avi" << "*.mkv" << "*.mov" << "*.mpg" << "*.flv" << "*.wmv";

    QStringList dirs;
    dirs << "/home/root" << "/home/root/video" << "/mnt";

    QDir mediaRoot("/run/media");
    if (mediaRoot.exists()) {
        QStringList subs = mediaRoot.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (int i = 0; i < subs.size(); ++i) {
            dirs << mediaRoot.absoluteFilePath(subs.at(i));
        }
    }

    for (int d = 0; d < dirs.size(); ++d) {
        QDir dir(dirs.at(d));
        if (!dir.exists()) continue;
        QFileInfoList files = dir.entryInfoList(filters, QDir::Files | QDir::Readable, QDir::Name);
        for (int f = 0; f < files.size(); ++f) {
            QString path = files.at(f).absoluteFilePath();
            if (!m_videoPaths.contains(path)) {
                m_videoPaths << path;
                m_listWidget->addItem(files.at(f).fileName());
            }
        }
    }

    if (m_videoPaths.isEmpty()) {
        m_listWidget->addItem(QString::fromUtf8("(未检测到本地视频)"));
    }
}

void VideoWidget::onVideoItemClicked(QListWidgetItem *item)
{
    if (m_videoPaths.isEmpty()) return;
    playIndex(m_listWidget->row(item));
}

void VideoWidget::playIndex(int index)
{
    if (m_videoPaths.isEmpty()) return;
    if (index < 0 || index >= m_videoPaths.size()) index = 0;

    stopPlayback();
    m_currentIndex = index;
    m_listWidget->setCurrentRow(index);

    QString path = m_videoPaths.at(index);
    m_titleLabel->setText(QFileInfo(path).fileName());
    m_placeholderLabel->hide();

    int w = qMax(320, m_videoCanvas->width());
    int h = qMax(200, m_videoCanvas->height());

    QStringList args;
    args << "-slave" << "-quiet"
         << "-framedrop"
         << "-wid" << QString::number(static_cast<unsigned long long>(m_videoCanvas->winId()))
         << "-zoom"
         << "-x" << QString::number(w)
         << "-y" << QString::number(h)
         << path;

    m_player->start("mplayer", args);
    if (!m_player->waitForStarted(1500)) {
        m_placeholderLabel->setText(QString::fromUtf8("启动 mplayer 失败，请确认开发板已安装 mplayer"));
        m_placeholderLabel->show();
        return;
    }

    m_isPlaying = true;
    m_isPaused = false;
    m_durationSec = 0;
    m_positionSec = 0;
    m_btnPlay->setText(QString::fromUtf8("暂停"));
    m_queryTimer->start(500);
    sendMplayerCmd("get_time_length");
}

void VideoWidget::togglePlayPause()
{
    if (!m_isPlaying) {
        if (!m_videoPaths.isEmpty()) {
            playIndex(m_currentIndex < 0 ? 0 : m_currentIndex);
        }
        return;
    }
    m_isPaused = !m_isPaused;
    sendMplayerCmd("pause");
    m_btnPlay->setText(m_isPaused ? QString::fromUtf8("继续") : QString::fromUtf8("暂停"));
}

void VideoWidget::stopPlayback()
{
    m_queryTimer->stop();
    if (m_player->state() != QProcess::NotRunning) {
        sendMplayerCmd("quit");
        if (!m_player->waitForFinished(400)) {
            m_player->kill();
            m_player->waitForFinished(300);
        }
    }
    m_isPlaying = false;
    m_isPaused = false;
    m_btnPlay->setText(QString::fromUtf8("播放"));
    m_progressSlider->setValue(0);
    m_timeLabel->setText("00:00 / 00:00");
    m_placeholderLabel->show();
}

void VideoWidget::seekRelative(int deltaSec)
{
    if (m_isPlaying && m_player->state() == QProcess::Running) {
        sendMplayerCmd(QString("seek %1 0").arg(deltaSec));
    }
}

void VideoWidget::onSeekBack() { seekRelative(-10); }
void VideoWidget::onSeekForward() { seekRelative(10); }

void VideoWidget::onToggleFullView()
{
    m_fullView = !m_fullView;
    m_sidePanel->setVisible(!m_fullView);
    m_btnFull->setText(m_fullView ? QString::fromUtf8("显示列表") : QString::fromUtf8("隐藏列表"));
}

void VideoWidget::sendMplayerCmd(const QString &cmd)
{
    if (m_player->state() == QProcess::Running) {
        m_player->write((cmd + "\n").toUtf8());
    }
}

void VideoWidget::onQueryTimer()
{
    if (!m_isPlaying || m_isPaused) return;
    if (m_durationSec <= 0) sendMplayerCmd("get_time_length");
    sendMplayerCmd("get_time_pos");
}

void VideoWidget::onMplayerOutput()
{
    while (m_player->canReadLine()) {
        QString line = QString::fromUtf8(m_player->readLine()).trimmed();
        if (line.startsWith("ANS_LENGTH=")) {
            int len = static_cast<int>(line.mid(11).toDouble());
            if (len > 0) {
                m_durationSec = len;
                m_progressSlider->setRange(0, m_durationSec);
            }
        } else if (line.startsWith("ANS_TIME_POSITION=")) {
            m_positionSec = static_cast<int>(line.mid(18).toDouble());
            if (!m_userSeeking) {
                m_progressSlider->setValue(m_positionSec);
            }
            m_timeLabel->setText(formatSeconds(m_positionSec) + " / " + formatSeconds(m_durationSec));
        }
    }
}

void VideoWidget::onMplayerFinished(int, QProcess::ExitStatus)
{
    m_queryTimer->stop();
    m_isPlaying = false;
    m_isPaused = false;
    m_btnPlay->setText(QString::fromUtf8("播放"));
    m_placeholderLabel->show();
}

void VideoWidget::onSeekPressed() { m_userSeeking = true; }

void VideoWidget::onSeekReleased()
{
    int target = m_progressSlider->value();
    if (m_isPlaying) {
        sendMplayerCmd(QString("seek %1 2").arg(target));
    }
    m_userSeeking = false;
}

QString VideoWidget::formatSeconds(int sec) const
{
    if (sec < 0) sec = 0;
    int m = sec / 60;
    int s = sec % 60;
    return QString("%1:%2").arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
}
