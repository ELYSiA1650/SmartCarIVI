#include "home_widget.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QPushButton>
#include <QDateTime>

HomeWidget::HomeWidget(QWidget *parent)
    : QWidget(parent)
{
    setupUi();

    m_clockTimer = new QTimer(this);
    connect(m_clockTimer, SIGNAL(timeout()), this, SLOT(onClockTick()));
    m_clockTimer->start(1000);
    onClockTick();
}

void HomeWidget::setupUi()
{
    QVBoxLayout *rootLay = new QVBoxLayout(this);
    rootLay->setContentsMargins(12, 10, 12, 10);
    rootLay->setSpacing(10);

    // 上半部分：时间大卡片 + 车内环境/媒体摘要卡
    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->setSpacing(10);

    QFrame *clockCard = new QFrame(this);
    clockCard->setObjectName("CardFrame");
    clockCard->setStyleSheet("QFrame#CardFrame { background-color: #132540; border: 1px solid #284C7A; border-radius: 14px; }");
    QVBoxLayout *clockLay = new QVBoxLayout(clockCard);
    clockLay->setContentsMargins(16, 12, 16, 12);
    clockLay->setSpacing(4);

    m_bigTimeLabel = new QLabel("12:00", clockCard);
    m_bigTimeLabel->setStyleSheet("font-size: 40px; font-weight: bold; color: #FFFFFF; background: transparent;");
    m_dateLabel = new QLabel(QString::fromUtf8("2026年12月09日  星期三"), clockCard);
    m_dateLabel->setStyleSheet("font-size: 13px; color: #93C5FD; background: transparent;");
    QLabel *brandLbl = new QLabel(QString::fromUtf8("ELF 1 智能车载中控系统 · 模块化架构"), clockCard);
    brandLbl->setStyleSheet("font-size: 11px; color: #64748B; background: transparent;");

    clockLay->addWidget(m_bigTimeLabel);
    clockLay->addWidget(m_dateLabel);
    clockLay->addStretch();
    clockLay->addWidget(brandLbl);

    QFrame *infoCard = new QFrame(this);
    infoCard->setObjectName("CardFrame");
    QVBoxLayout *infoLay = new QVBoxLayout(infoCard);
    infoLay->setContentsMargins(14, 12, 14, 12);
    infoLay->setSpacing(8);

    QLabel *infoTitle = new QLabel(QString::fromUtf8("实时驾驶概览"), infoCard);
    infoTitle->setObjectName("TitleLabel");
    m_envSummaryLabel = new QLabel(QString::fromUtf8("车内环境：-- °C  |  湿度 --%"), infoCard);
    m_envSummaryLabel->setStyleSheet("font-size: 13px; color: #38BDF8; background: transparent;");
    m_musicSummaryLabel = new QLabel(QString::fromUtf8("当前媒体：未播放"), infoCard);
    m_musicSummaryLabel->setStyleSheet("font-size: 13px; color: #CBD5E1; background: transparent;");
    QLabel *extTip = new QLabel(QString::fromUtf8("硬件状态：已就绪（支持后续接入 GPS / 摄像头 / 4G）"), infoCard);
    extTip->setStyleSheet("font-size: 11px; color: #64748B; background: transparent;");

    infoLay->addWidget(infoTitle);
    infoLay->addWidget(m_envSummaryLabel);
    infoLay->addWidget(m_musicSummaryLabel);
    infoLay->addStretch();
    infoLay->addWidget(extTip);

    topRow->addWidget(clockCard, 1);
    topRow->addWidget(infoCard, 1);

    // 下半部分：4 个大触控功能入口卡片
    QGridLayout *grid = new QGridLayout();
    grid->setSpacing(10);

    QPushButton *btnMusic = new QPushButton(QString::fromUtf8("车载音乐\n本地 / U盘音频播放"), this);
    QPushButton *btnNav = new QPushButton(QString::fromUtf8("电子导航\n离线矢量地图与模拟导航"), this);
    QPushButton *btnVideo = new QPushButton(QString::fromUtf8("影音视频\nmplayer 高清嵌入播放"), this);
    QPushButton *btnVehicle = new QPushButton(QString::fromUtf8("车控仪表\nLED车灯 · 蜂鸣器 · 背光 · 温湿度"), this);

    QString cardBase =
        "QPushButton { text-align: left; padding: 14px 16px; border-radius: 12px; font-size: 15px; font-weight: bold; }";
    btnMusic->setStyleSheet(cardBase + "QPushButton { background-color: #1A2F4F; border: 1px solid #3B82F6; }");
    btnNav->setStyleSheet(cardBase + "QPushButton { background-color: #133540; border: 1px solid #06B6D4; }");
    btnVideo->setStyleSheet(cardBase + "QPushButton { background-color: #2B204A; border: 1px solid #8B5CF6; }");
    btnVehicle->setStyleSheet(cardBase + "QPushButton { background-color: #14362C; border: 1px solid #10B981; }");

    btnMusic->setMinimumHeight(96);
    btnNav->setMinimumHeight(96);
    btnVideo->setMinimumHeight(96);
    btnVehicle->setMinimumHeight(96);

    connect(btnMusic, SIGNAL(clicked()), this, SLOT(onCardMusic()));
    connect(btnNav, SIGNAL(clicked()), this, SLOT(onCardNav()));
    connect(btnVideo, SIGNAL(clicked()), this, SLOT(onCardVideo()));
    connect(btnVehicle, SIGNAL(clicked()), this, SLOT(onCardVehicle()));

    grid->addWidget(btnMusic, 0, 0);
    grid->addWidget(btnNav, 0, 1);
    grid->addWidget(btnVideo, 1, 0);
    grid->addWidget(btnVehicle, 1, 1);

    rootLay->addLayout(topRow, 2);
    rootLay->addLayout(grid, 3);
}

void HomeWidget::onClockTick()
{
    QDateTime now = QDateTime::currentDateTime();
    m_bigTimeLabel->setText(now.toString("HH:mm:ss"));
    m_dateLabel->setText(now.toString(QString::fromUtf8("yyyy年MM月dd日  ddd")));
}

void HomeWidget::updateEnv(float tempC, float humPct, bool hwValid)
{
    QString tag = hwValid ? QString::fromUtf8("AHT20") : QString::fromUtf8("模拟");
    m_envSummaryLabel->setText(QString::fromUtf8("车内环境：%1°C  |  湿度 %2% (%3)")
                                   .arg(tempC, 0, 'f', 1)
                                   .arg(humPct, 0, 'f', 1)
                                   .arg(tag));
}

void HomeWidget::updateMusicSummary(const QString &track, bool playing)
{
    QString state = playing ? QString::fromUtf8("播放中") : QString::fromUtf8("已暂停");
    m_musicSummaryLabel->setText(QString::fromUtf8("当前媒体：%1 (%2)").arg(track).arg(state));
}

void HomeWidget::onCardMusic() { emit openModuleRequested("music"); }
void HomeWidget::onCardNav() { emit openModuleRequested("navigation"); }
void HomeWidget::onCardVideo() { emit openModuleRequested("video"); }
void HomeWidget::onCardVehicle() { emit openModuleRequested("vehicle"); }
