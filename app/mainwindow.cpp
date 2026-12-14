#include "mainwindow.h"
#include "music_widget.h"
#include "navigation_widget.h"
#include "video_widget.h"
#include "vehicle_widget.h"
#include "camera_widget.h"
#include "radar_security_widget.h"
#include "thermal_widget.h"

#include <QHBoxLayout>
#include <QFrame>
#include <QPushButton>
#include <QDateTime>
#include <QApplication>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_lastStackIndex(0)
{
    setWindowTitle(QString::fromUtf8("ELF 1 智能车载中控系统"));
    setFixedSize(800, 480);

    setupShellUi();
    loadDefaultModules();

    m_clockTimer = new QTimer(this);
    connect(m_clockTimer, SIGNAL(timeout()), this, SLOT(onClockTick()));
    m_clockTimer->start(1000);
    onClockTick();
}

MainWindow::~MainWindow()
{
}

void MainWindow::setupShellUi()
{
    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    QVBoxLayout *outerLay = new QVBoxLayout(central);
    outerLay->setContentsMargins(0, 0, 0, 0);
    outerLay->setSpacing(0);

    // 顶部状态栏 (40px)
    QFrame *topBar = new QFrame(central);
    topBar->setObjectName("TopBar");
    topBar->setFixedHeight(40);
    QHBoxLayout *topLay = new QHBoxLayout(topBar);
    topLay->setContentsMargins(14, 0, 10, 0);
    topLay->setSpacing(12);

    m_topTitleLabel = new QLabel(QString::fromUtf8("ELF 1 智能座舱 · 首页"), topBar);
    m_topTitleLabel->setStyleSheet("font-size: 14px; font-weight: bold; color: #FFFFFF; background: transparent;");

    m_topAlarmBtn = new QPushButton(topBar);
    m_topAlarmBtn->setFixedHeight(28);
    m_topAlarmBtn->hide();
    connect(m_topAlarmBtn, SIGNAL(clicked()), this, SLOT(onAlarmBadgeClicked()));

    m_topEnvLabel = new QLabel(QString::fromUtf8("--°C | --%"), topBar);
    m_topEnvLabel->setStyleSheet("font-size: 12px; color: #38BDF8; background: transparent;");

    m_topClockLabel = new QLabel("12:00", topBar);
    m_topClockLabel->setStyleSheet("font-size: 14px; font-weight: bold; color: #E2E8F0; background: transparent;");

    QPushButton *btnExit = new QPushButton(QString::fromUtf8("退出"), topBar);
    btnExit->setObjectName("DangerBtn");
    btnExit->setFixedSize(56, 26);
    connect(btnExit, SIGNAL(clicked()), qApp, SLOT(quit()));

    topLay->addWidget(m_topTitleLabel);
    topLay->addStretch();
    topLay->addWidget(m_topAlarmBtn);
    topLay->addWidget(m_topEnvLabel);
    topLay->addWidget(m_topClockLabel);
    topLay->addWidget(btnExit);

    // 主体区域：左侧触控 Dock (82px) + 右侧模块堆叠容器 (718x440)
    QHBoxLayout *bodyLay = new QHBoxLayout();
    bodyLay->setContentsMargins(0, 0, 0, 0);
    bodyLay->setSpacing(0);

    QFrame *dockBar = new QFrame(central);
    dockBar->setObjectName("DockBar");
    dockBar->setFixedWidth(82);
    m_dockLayout = new QVBoxLayout(dockBar);
    m_dockLayout->setContentsMargins(6, 4, 6, 4);
    m_dockLayout->setSpacing(3);

    m_dockGroup = new QButtonGroup(this);
    m_dockGroup->setExclusive(true);
    connect(m_dockGroup, SIGNAL(buttonClicked(int)), this, SLOT(onDockClicked(int)));

    // 固定 0 号位：首页
    QPushButton *btnHome = new QPushButton(QString::fromUtf8("HOME\n首页"), dockBar);
    btnHome->setObjectName("DockBtn");
    btnHome->setCheckable(true);
    btnHome->setChecked(true);
    btnHome->setMinimumHeight(46);
    m_dockGroup->addButton(btnHome, 0);
    m_dockLayout->addWidget(btnHome);

    m_stack = new QStackedWidget(central);
    m_homeWidget = new HomeWidget(m_stack);
    connect(m_homeWidget, SIGNAL(openModuleRequested(QString)), this, SLOT(switchToModule(QString)));
    m_stack->addWidget(m_homeWidget); // stack index 0

    bodyLay->addWidget(dockBar);
    bodyLay->addWidget(m_stack, 1);

    outerLay->addWidget(topBar);
    outerLay->addLayout(bodyLay, 1);
}

void MainWindow::loadDefaultModules()
{
    // 依次导入 7 个已独立封装的模块
    MusicWidget *music = new MusicWidget(m_stack);
    NavigationWidget *nav = new NavigationWidget(m_stack);
    VideoWidget *video = new VideoWidget(m_stack);
    VehicleWidget *vehicle = new VehicleWidget(m_stack);
    CameraWidget *camera = new CameraWidget(m_stack);
    RadarSecurityWidget *radar = new RadarSecurityWidget(m_stack);
    ThermalWidget *thermal = new ThermalWidget(m_stack);

    registerModule(music, "MUS");
    registerModule(nav, "NAV");
    registerModule(video, "VID");
    registerModule(vehicle, "CAR");
    registerModule(camera, "CAM");
    registerModule(radar, "RAD");
    registerModule(thermal, "ALM");

    m_dockLayout->addStretch();

    // 模块间轻量数据联动（首页、状态栏、倒车影像距离HUD、红外安防、高温火警）
    connect(vehicle, SIGNAL(envUpdated(float, float, bool)), m_homeWidget, SLOT(updateEnv(float, float, bool)));
    connect(vehicle, SIGNAL(envUpdated(float, float, bool)), this, SLOT(onEnvUpdated(float, float, bool)));
    connect(thermal, SIGNAL(envReadingUpdated(float, float, bool)), m_homeWidget, SLOT(updateEnv(float, float, bool)));
    connect(thermal, SIGNAL(envReadingUpdated(float, float, bool)), this, SLOT(onEnvUpdated(float, float, bool)));
    connect(thermal, SIGNAL(globalAlarmChanged(int, float, QString)), this, SLOT(onGlobalAlarmChanged(int, float, QString)));
    connect(radar, SIGNAL(filteredDistanceUpdated(float, bool)), camera, SLOT(updateRadarDistance(float, bool)));
    connect(radar, SIGNAL(pirAlertTriggered(bool, QString)), this, SLOT(onPirAlertTriggered(bool, QString)));
    connect(music, SIGNAL(trackInfoChanged(QString, bool)), m_homeWidget, SLOT(updateMusicSummary(QString, bool)));
}

void MainWindow::registerModule(CarModuleWidget *module, const QString &shortTag)
{
    int idx = m_stack->addWidget(module);
    m_modules.append(module);
    m_moduleStackIndex.insert(module->moduleId(), idx);

    QPushButton *btn = new QPushButton(shortTag + "\n" + module->moduleTitle());
    btn->setObjectName("DockBtn");
    btn->setCheckable(true);
    btn->setMinimumHeight(46);
    m_dockGroup->addButton(btn, idx);
    m_dockLayout->addWidget(btn);
}

void MainWindow::switchToHome()
{
    onDockClicked(0);
}

void MainWindow::switchToModule(const QString &moduleId)
{
    if (m_moduleStackIndex.contains(moduleId)) {
        onDockClicked(m_moduleStackIndex.value(moduleId));
    }
}

void MainWindow::onDockClicked(int idx)
{
    if (idx < 0 || idx >= m_stack->count()) return;

    if (m_lastStackIndex != idx && m_lastStackIndex > 0) {
        CarModuleWidget *oldMod = qobject_cast<CarModuleWidget *>(m_stack->widget(m_lastStackIndex));
        if (oldMod) oldMod->onModuleDeactivated();
    }

    m_stack->setCurrentIndex(idx);
    if (QAbstractButton *b = m_dockGroup->button(idx)) {
        b->setChecked(true);
    }

    if (idx == 0) {
        m_topTitleLabel->setText(QString::fromUtf8("ELF 1 智能座舱 · 首页"));
    } else {
        CarModuleWidget *newMod = qobject_cast<CarModuleWidget *>(m_stack->widget(idx));
        if (newMod) {
            newMod->onModuleActivated();
            m_topTitleLabel->setText(QString::fromUtf8("ELF 1 智能座舱 · %1").arg(newMod->moduleTitle()));
        }
    }
    m_lastStackIndex = idx;
}

void MainWindow::onClockTick()
{
    m_topClockLabel->setText(QDateTime::currentDateTime().toString("HH:mm:ss"));
}

void MainWindow::onEnvUpdated(float tempC, float humPct, bool)
{
    m_topEnvLabel->setText(QString::fromUtf8("%1°C | %2%")
                               .arg(tempC, 0, 'f', 1)
                               .arg(humPct, 0, 'f', 0));
}

void MainWindow::onGlobalAlarmChanged(int level, float tempC, const QString &)
{
    if (level == ThermalMonitor::LevelFire) {
        m_topAlarmBtn->setText(QString::fromUtf8("火警! %1°C 点击处理").arg(tempC, 0, 'f', 1));
        m_topAlarmBtn->setStyleSheet("QPushButton { background-color: #DC2626; color: #FFFFFF; border: 1px solid #FCA5A5; border-radius: 6px; padding: 2px 10px; font-weight: bold; }");
        m_topAlarmBtn->show();
        // 紧急火警自动切至温控报警界面，提醒驾驶员立刻处置
        switchToModule("thermal_alarm");
    } else if (level == ThermalMonitor::LevelHighTemp) {
        m_topAlarmBtn->setText(QString::fromUtf8("高温预警 %1°C").arg(tempC, 0, 'f', 1));
        m_topAlarmBtn->setStyleSheet("QPushButton { background-color: #D97706; color: #FFFFFF; border: 1px solid #FDE68A; border-radius: 6px; padding: 2px 10px; font-weight: bold; }");
        m_topAlarmBtn->show();
    } else {
        m_topAlarmBtn->hide();
    }
}

void MainWindow::onPirAlertTriggered(bool humanDetected, const QString &summary)
{
    if (humanDetected) {
        m_topAlarmBtn->setText(QString::fromUtf8("安防: 有人靠近"));
        m_topAlarmBtn->setStyleSheet("QPushButton { background-color: #B91C1C; color: #FFFFFF; border: 1px solid #FCA5A5; border-radius: 6px; padding: 2px 10px; font-weight: bold; }");
        m_topAlarmBtn->setToolTip(summary);
        m_topAlarmBtn->show();
    } else if (m_topAlarmBtn->text().startsWith(QString::fromUtf8("安防"))) {
        m_topAlarmBtn->hide();
    }
}

void MainWindow::onAlarmBadgeClicked()
{
    if (m_topAlarmBtn->text().startsWith(QString::fromUtf8("安防"))) {
        switchToModule("security_radar");
    } else {
        switchToModule("thermal_alarm");
    }
}
