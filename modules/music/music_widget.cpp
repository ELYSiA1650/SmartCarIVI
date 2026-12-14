#include "music_widget.h"
#include "hal_hardware.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QPainter>
#include <QDir>
#include <QFileInfo>
#include <QRegExp>
#include <QtMath>
#include <cstdlib>

VinylVisualizer::VinylVisualizer(QWidget *parent)
    : QWidget(parent)
    , m_playing(false)
    , m_angle(0)
{
    setMinimumSize(170, 170);
    for (int i = 0; i < 12; ++i) m_bars[i] = 8 + (i % 4) * 5;
    m_timer = new QTimer(this);
    connect(m_timer, SIGNAL(timeout()), this, SLOT(onAnimTick()));
}

void VinylVisualizer::setPlaying(bool playing)
{
    m_playing = playing;
    if (m_playing) {
        if (!m_timer->isActive()) m_timer->start(60);
    } else {
        m_timer->stop();
        update();
    }
}

void VinylVisualizer::setTrackTitle(const QString &title)
{
    m_title = title;
    update();
}

void VinylVisualizer::onAnimTick()
{
    m_angle = (m_angle + 4) % 360;
    for (int i = 0; i < 12; ++i) {
        int target = 10 + (qrand() % 38);
        m_bars[i] = (m_bars[i] * 2 + target) / 3;
    }
    update();
}

void VinylVisualizer::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    int w = width();
    int h = height();
    int discAreaH = h - 46;
    int radius = qMin(w, discAreaH) / 2 - 8;
    if (radius < 30) radius = 30;
    QPointF center(w / 2.0, discAreaH / 2.0 + 4);

    // 外发光圆环
    p.setPen(QPen(m_playing ? QColor("#2F8BFF") : QColor("#2A4166"), 3));
    p.setBrush(QColor("#0B1320"));
    p.drawEllipse(center, radius, radius);

    // 旋转唱片纹路
    p.save();
    p.translate(center);
    p.rotate(m_angle);
    for (int r = radius - 10; r > radius / 3; r -= 8) {
        p.setPen(QPen(QColor("#1D2E48"), 1));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(0, 0), r, r);
    }
    // 唱片高光扇形
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(78, 161, 255, 50));
    p.drawPie(QRectF(-radius + 4, -radius + 4, (radius - 4) * 2, (radius - 4) * 2), 20 * 16, 45 * 16);
    p.drawPie(QRectF(-radius + 4, -radius + 4, (radius - 4) * 2, (radius - 4) * 2), 200 * 16, 45 * 16);

    // 中心标签
    int innerR = radius / 3;
    p.setBrush(QColor("#1877F2"));
    p.drawEllipse(QPointF(0, 0), innerR, innerR);
    p.setBrush(QColor("#0E1624"));
    p.drawEllipse(QPointF(0, 0), innerR / 3, innerR / 3);
    p.restore();

    // 底部频谱柱
    int barCount = 12;
    int barW = qMax(6, (w - 36) / barCount - 4);
    int startX = (w - (barCount * (barW + 4) - 4)) / 2;
    int baseY = h - 4;
    for (int i = 0; i < barCount; ++i) {
        int bh = m_playing ? m_bars[i] : 6;
        if (bh > 38) bh = 38;
        QColor c = m_playing ? QColor("#38BDF8") : QColor("#2E4466");
        p.setBrush(c);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(startX + i * (barW + 4), baseY - bh, barW, bh, 3, 3);
    }
}

MusicWidget::MusicWidget(QWidget *parent)
    : CarModuleWidget(parent)
    , m_currentIndex(-1)
    , m_isPlaying(false)
    , m_isPaused(false)
    , m_demoMode(false)
    , m_userSeeking(false)
    , m_durationSec(0)
    , m_positionSec(0)
    , m_playMode(ModeLoopAll)
{
    m_player = new QProcess(this);
    connect(m_player, SIGNAL(readyReadStandardOutput()), this, SLOT(onMplayerOutput()));
    connect(m_player, SIGNAL(finished(int, QProcess::ExitStatus)), this, SLOT(onMplayerFinished(int, QProcess::ExitStatus)));

    m_queryTimer = new QTimer(this);
    connect(m_queryTimer, SIGNAL(timeout()), this, SLOT(onQueryTimer()));

    setupUi();
    HalHardware::instance().initAudioMixer();
    scanMusicFiles();
}

MusicWidget::~MusicWidget()
{
    stopPlayback();
}

void MusicWidget::setupUi()
{
    QHBoxLayout *rootLayout = new QHBoxLayout(this);
    rootLayout->setContentsMargins(10, 8, 10, 8);
    rootLayout->setSpacing(10);

    // 左侧：唱片动画 + 播放控制面板
    QFrame *leftCard = new QFrame(this);
    leftCard->setObjectName("CardFrame");
    QVBoxLayout *leftLay = new QVBoxLayout(leftCard);
    leftLay->setContentsMargins(12, 10, 12, 10);
    leftLay->setSpacing(8);

    m_titleLabel = new QLabel(QString::fromUtf8("未播放音频"), leftCard);
    m_titleLabel->setObjectName("TitleLabel");
    m_titleLabel->setAlignment(Qt::AlignCenter);

    m_sourceLabel = new QLabel(QString::fromUtf8("自动扫描 /home/root、U盘与TF卡"), leftCard);
    m_sourceLabel->setObjectName("SubLabel");
    m_sourceLabel->setAlignment(Qt::AlignCenter);

    m_visualizer = new VinylVisualizer(leftCard);

    // 进度条
    QHBoxLayout *progLay = new QHBoxLayout();
    m_timeCurLabel = new QLabel("00:00", leftCard);
    m_timeCurLabel->setObjectName("SubLabel");
    m_timeTotalLabel = new QLabel("00:00", leftCard);
    m_timeTotalLabel->setObjectName("SubLabel");
    m_progressSlider = new QSlider(Qt::Horizontal, leftCard);
    m_progressSlider->setRange(0, 100);
    connect(m_progressSlider, SIGNAL(sliderPressed()), this, SLOT(onSeekPressed()));
    connect(m_progressSlider, SIGNAL(sliderReleased()), this, SLOT(onSeekReleased()));
    progLay->addWidget(m_timeCurLabel);
    progLay->addWidget(m_progressSlider, 1);
    progLay->addWidget(m_timeTotalLabel);

    // 播放控制按钮组
    QHBoxLayout *ctrlLay = new QHBoxLayout();
    ctrlLay->setSpacing(8);
    QPushButton *btnPrev = new QPushButton(QString::fromUtf8("上一首"), leftCard);
    m_btnPlay = new QPushButton(QString::fromUtf8("播放"), leftCard);
    m_btnPlay->setObjectName("PrimaryBtn");
    QPushButton *btnNext = new QPushButton(QString::fromUtf8("下一首"), leftCard);
    m_btnMode = new QPushButton(QString::fromUtf8("列表循环"), leftCard);
    btnPrev->setMinimumHeight(40);
    m_btnPlay->setMinimumHeight(40);
    btnNext->setMinimumHeight(40);
    m_btnMode->setMinimumHeight(40);

    connect(btnPrev, SIGNAL(clicked()), this, SLOT(playPrev()));
    connect(m_btnPlay, SIGNAL(clicked()), this, SLOT(togglePlayPause()));
    connect(btnNext, SIGNAL(clicked()), this, SLOT(playNext()));
    connect(m_btnMode, SIGNAL(clicked()), this, SLOT(onCyclePlayMode()));

    ctrlLay->addWidget(btnPrev);
    ctrlLay->addWidget(m_btnPlay, 1);
    ctrlLay->addWidget(btnNext);
    ctrlLay->addWidget(m_btnMode);

    // 硬件音量条
    QHBoxLayout *volLay = new QHBoxLayout();
    m_volLabel = new QLabel(QString::fromUtf8("音量 75%"), leftCard);
    m_volLabel->setObjectName("SubLabel");
    m_volLabel->setFixedWidth(72);
    m_volSlider = new QSlider(Qt::Horizontal, leftCard);
    m_volSlider->setRange(0, 100);
    m_volSlider->setValue(HalHardware::instance().audioVolume());
    connect(m_volSlider, SIGNAL(valueChanged(int)), this, SLOT(onVolumeChanged(int)));
    volLay->addWidget(m_volLabel);
    volLay->addWidget(m_volSlider, 1);

    leftLay->addWidget(m_titleLabel);
    leftLay->addWidget(m_sourceLabel);
    leftLay->addWidget(m_visualizer, 1);
    leftLay->addLayout(progLay);
    leftLay->addLayout(ctrlLay);
    leftLay->addLayout(volLay);

    // 右侧：歌单列表卡片
    QFrame *rightCard = new QFrame(this);
    rightCard->setObjectName("CardFrame");
    rightCard->setFixedWidth(250);
    QVBoxLayout *rightLay = new QVBoxLayout(rightCard);
    rightLay->setContentsMargins(10, 10, 10, 10);
    rightLay->setSpacing(8);

    QHBoxLayout *listHeader = new QHBoxLayout();
    QLabel *listTitle = new QLabel(QString::fromUtf8("播放列表"), rightCard);
    listTitle->setObjectName("TitleLabel");
    QPushButton *btnScan = new QPushButton(QString::fromUtf8("刷新"), rightCard);
    btnScan->setMinimumHeight(34);
    connect(btnScan, SIGNAL(clicked()), this, SLOT(scanMusicFiles()));
    listHeader->addWidget(listTitle);
    listHeader->addStretch();
    listHeader->addWidget(btnScan);

    m_listWidget = new QListWidget(rightCard);
    connect(m_listWidget, SIGNAL(itemClicked(QListWidgetItem*)), this, SLOT(onItemDoubleClicked(QListWidgetItem*)));

    rightLay->addLayout(listHeader);
    rightLay->addWidget(m_listWidget, 1);

    rootLayout->addWidget(leftCard, 1);
    rootLayout->addWidget(rightCard);
}

void MusicWidget::scanMusicFiles()
{
    m_filePaths.clear();
    m_listWidget->clear();

    QStringList filters;
    filters << "*.mp3" << "*.wav" << "*.ogg" << "*.flac" << "*.aac";

    QStringList searchDirs;
    searchDirs << "/home/root"
               << "/home/root/music"
               << "/mnt";

    // 自动扫描挂载的 U 盘和 TF 卡目录
    QDir mediaRoot("/run/media");
    if (mediaRoot.exists()) {
        QStringList subs = mediaRoot.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (int i = 0; i < subs.size(); ++i) {
            searchDirs << mediaRoot.absoluteFilePath(subs.at(i));
        }
    }

    for (int d = 0; d < searchDirs.size(); ++d) {
        QDir dir(searchDirs.at(d));
        if (!dir.exists()) continue;
        QFileInfoList files = dir.entryInfoList(filters, QDir::Files | QDir::Readable, QDir::Name);
        for (int f = 0; f < files.size(); ++f) {
            QString absPath = files.at(f).absoluteFilePath();
            if (!m_filePaths.contains(absPath)) {
                m_filePaths << absPath;
                m_listWidget->addItem(files.at(f).fileName());
            }
        }
    }

    if (m_filePaths.isEmpty()) {
        m_listWidget->addItem(QString::fromUtf8("[演示曲目] 车载轻音乐 - 巡航时光"));
        m_listWidget->addItem(QString::fromUtf8("[演示曲目] 城市夜色 - Lo-Fi"));
        m_sourceLabel->setText(QString::fromUtf8("未发现本地音频，可点击播放演示模式或插入U盘"));
    } else {
        m_sourceLabel->setText(QString::fromUtf8("已发现 %1 首音频文件").arg(m_filePaths.size()));
    }
}

QString MusicWidget::currentTrackName() const
{
    if (m_currentIndex >= 0 && m_currentIndex < m_listWidget->count()) {
        return m_listWidget->item(m_currentIndex)->text();
    }
    return QString::fromUtf8("未播放");
}

void MusicWidget::onItemDoubleClicked(QListWidgetItem *item)
{
    int row = m_listWidget->row(item);
    playIndex(row);
}

void MusicWidget::playIndex(int index)
{
    if (m_listWidget->count() == 0) return;
    if (index < 0) index = m_listWidget->count() - 1;
    if (index >= m_listWidget->count()) index = 0;

    stopPlayback();
    m_currentIndex = index;
    m_listWidget->setCurrentRow(index);
    QString trackName = m_listWidget->item(index)->text();
    m_titleLabel->setText(trackName);
    m_visualizer->setTrackTitle(trackName);

    if (m_filePaths.isEmpty()) {
        startDemoMode();
        return;
    }

    QString filePath = m_filePaths.at(index);
    m_demoMode = false;
    m_durationSec = 0;
    m_positionSec = 0;
    m_progressSlider->setValue(0);
    m_timeCurLabel->setText("00:00");
    m_timeTotalLabel->setText("00:00");

    QStringList args;
    args << "-slave" << "-quiet" << "-novideo" << filePath;
    m_player->start("mplayer", args);

    if (!m_player->waitForStarted(1200)) {
        // 如果环境无 mplayer，则平滑切换至演示播放模式
        startDemoMode();
        m_sourceLabel->setText(QString::fromUtf8("当前环境未安装 mplayer，已切换演示模式"));
        return;
    }

    m_isPlaying = true;
    m_isPaused = false;
    m_btnPlay->setText(QString::fromUtf8("暂停"));
    m_sourceLabel->setText(QFileInfo(filePath).absolutePath());
    m_visualizer->setPlaying(true);
    m_queryTimer->start(500);
    sendMplayerCmd("get_time_length");
    emit trackInfoChanged(trackName, true);
}

void MusicWidget::startDemoMode()
{
    m_demoMode = true;
    m_isPlaying = true;
    m_isPaused = false;
    m_durationSec = 180;
    m_positionSec = 0;
    m_progressSlider->setRange(0, m_durationSec);
    m_progressSlider->setValue(0);
    m_timeCurLabel->setText("00:00");
    m_timeTotalLabel->setText("03:00");
    m_btnPlay->setText(QString::fromUtf8("暂停"));
    m_visualizer->setPlaying(true);
    m_queryTimer->start(1000);
    emit trackInfoChanged(currentTrackName(), true);
}

void MusicWidget::togglePlayPause()
{
    if (!m_isPlaying) {
        playIndex(m_currentIndex < 0 ? 0 : m_currentIndex);
        return;
    }

    m_isPaused = !m_isPaused;
    if (!m_demoMode && m_player->state() == QProcess::Running) {
        sendMplayerCmd("pause");
    }
    m_btnPlay->setText(m_isPaused ? QString::fromUtf8("继续") : QString::fromUtf8("暂停"));
    m_visualizer->setPlaying(!m_isPaused);
    emit trackInfoChanged(currentTrackName(), !m_isPaused);
}

void MusicWidget::playPrev()
{
    if (m_listWidget->count() == 0) return;
    playIndex(m_currentIndex - 1);
}

void MusicWidget::playNext()
{
    int count = m_listWidget->count();
    if (count == 0) return;
    if (m_playMode == ModeShuffle && count > 1) {
        int nextIdx = qrand() % count;
        if (nextIdx == m_currentIndex) nextIdx = (nextIdx + 1) % count;
        playIndex(nextIdx);
    } else if (m_playMode == ModeSingle) {
        playIndex(m_currentIndex < 0 ? 0 : m_currentIndex);
    } else {
        playIndex(m_currentIndex + 1);
    }
}

void MusicWidget::stopPlayback()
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
    m_demoMode = false;
    m_btnPlay->setText(QString::fromUtf8("播放"));
    m_visualizer->setPlaying(false);
    emit trackInfoChanged(currentTrackName(), false);
}

void MusicWidget::sendMplayerCmd(const QString &cmd)
{
    if (m_player->state() == QProcess::Running) {
        QByteArray bytes = (cmd + "\n").toUtf8();
        m_player->write(bytes);
    }
}

void MusicWidget::onQueryTimer()
{
    if (!m_isPlaying || m_isPaused) return;

    if (m_demoMode) {
        m_positionSec++;
        if (m_positionSec >= m_durationSec) {
            playNext();
            return;
        }
        if (!m_userSeeking) {
            m_progressSlider->setValue(m_positionSec);
            m_timeCurLabel->setText(formatSeconds(m_positionSec));
        }
        return;
    }

    if (m_durationSec <= 0) {
        sendMplayerCmd("get_time_length");
    }
    sendMplayerCmd("get_time_pos");
}

void MusicWidget::onMplayerOutput()
{
    while (m_player->canReadLine()) {
        QString line = QString::fromUtf8(m_player->readLine()).trimmed();
        if (line.startsWith("ANS_LENGTH=")) {
            double len = line.mid(11).toDouble();
            if (len > 0) {
                m_durationSec = static_cast<int>(len);
                m_progressSlider->setRange(0, m_durationSec);
                m_timeTotalLabel->setText(formatSeconds(m_durationSec));
            }
        } else if (line.startsWith("ANS_TIME_POSITION=")) {
            double pos = line.mid(18).toDouble();
            m_positionSec = static_cast<int>(pos);
            if (!m_userSeeking) {
                m_progressSlider->setValue(m_positionSec);
                m_timeCurLabel->setText(formatSeconds(m_positionSec));
            }
        }
    }
}

void MusicWidget::onMplayerFinished(int, QProcess::ExitStatus status)
{
    if (m_isPlaying && !m_demoMode && status == QProcess::NormalExit) {
        m_isPlaying = false;
        playNext();
    }
}

void MusicWidget::onSeekPressed()
{
    m_userSeeking = true;
}

void MusicWidget::onSeekReleased()
{
    int target = m_progressSlider->value();
    m_positionSec = target;
    m_timeCurLabel->setText(formatSeconds(target));
    if (!m_demoMode && m_player->state() == QProcess::Running) {
        sendMplayerCmd(QString("seek %1 2").arg(target));
    }
    m_userSeeking = false;
}

void MusicWidget::onVolumeChanged(int value)
{
    m_volLabel->setText(QString::fromUtf8("音量 %1%").arg(value));
    HalHardware::instance().setAudioVolume(value);
}

void MusicWidget::onCyclePlayMode()
{
    m_playMode = static_cast<PlayMode>((static_cast<int>(m_playMode) + 1) % 3);
    if (m_playMode == ModeLoopAll) {
        m_btnMode->setText(QString::fromUtf8("列表循环"));
    } else if (m_playMode == ModeSingle) {
        m_btnMode->setText(QString::fromUtf8("单曲循环"));
    } else {
        m_btnMode->setText(QString::fromUtf8("随机播放"));
    }
}

QString MusicWidget::formatSeconds(int sec) const
{
    if (sec < 0) sec = 0;
    int m = sec / 60;
    int s = sec % 60;
    return QString("%1:%2").arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
}
