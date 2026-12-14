#include "vehicle_widget.h"
#include "hal_hardware.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFrame>

VehicleWidget::VehicleWidget(QWidget *parent)
    : CarModuleWidget(parent)
    , m_hazardOn(false)
    , m_hazardBlinkState(false)
    , m_acTemp(23)
    , m_acOn(true)
{
    setupUi();

    m_sensorTimer = new QTimer(this);
    connect(m_sensorTimer, SIGNAL(timeout()), this, SLOT(onSensorTick()));
    m_sensorTimer->start(1500);

    m_hazardTimer = new QTimer(this);
    connect(m_hazardTimer, SIGNAL(timeout()), this, SLOT(onHazardTick()));

    onSensorTick();
}

VehicleWidget::~VehicleWidget()
{
    m_hazardTimer->stop();
    HalHardware::instance().setBuzzer(false);
    HalHardware::instance().setLed(3, false);
}

void VehicleWidget::setupUi()
{
    QHBoxLayout *rootLay = new QHBoxLayout(this);
    rootLay->setContentsMargins(10, 8, 10, 8);
    rootLay->setSpacing(10);

    // 左侧：虚拟仪表盘 + 模拟挡位/车速控制
    QFrame *clusterCard = new QFrame(this);
    clusterCard->setObjectName("CardFrame");
    clusterCard->setFixedWidth(270);
    QVBoxLayout *clusterLay = new QVBoxLayout(clusterCard);
    clusterLay->setContentsMargins(10, 8, 10, 8);
    clusterLay->setSpacing(6);

    QLabel *cTitle = new QLabel(QString::fromUtf8("数字仪表盘"), clusterCard);
    cTitle->setObjectName("TitleLabel");
    cTitle->setAlignment(Qt::AlignCenter);

    m_gauge = new SpeedometerWidget(clusterCard);

    // 挡位选择按钮 P / R / N / D
    QHBoxLayout *gearLay = new QHBoxLayout();
    gearLay->setSpacing(6);
    m_btnGearP = new QPushButton("P", clusterCard);
    m_btnGearR = new QPushButton("R", clusterCard);
    m_btnGearN = new QPushButton("N", clusterCard);
    m_btnGearD = new QPushButton("D", clusterCard);
    QPushButton *gBtns[4] = { m_btnGearP, m_btnGearR, m_btnGearN, m_btnGearD };
    for (int i = 0; i < 4; ++i) {
        gBtns[i]->setCheckable(true);
        gBtns[i]->setMinimumHeight(34);
        gearLay->addWidget(gBtns[i]);
    }
    m_btnGearP->setChecked(true);
    connect(m_btnGearP, SIGNAL(clicked()), this, SLOT(onSelectGearP()));
    connect(m_btnGearR, SIGNAL(clicked()), this, SLOT(onSelectGearR()));
    connect(m_btnGearN, SIGNAL(clicked()), this, SLOT(onSelectGearN()));
    connect(m_btnGearD, SIGNAL(clicked()), this, SLOT(onSelectGearD()));

    // 模拟油门车速滑块
    QHBoxLayout *spdLay = new QHBoxLayout();
    QLabel *spdLbl = new QLabel(QString::fromUtf8("车速模拟"), clusterCard);
    spdLbl->setObjectName("SubLabel");
    m_speedSlider = new QSlider(Qt::Horizontal, clusterCard);
    m_speedSlider->setRange(0, 160);
    m_speedSlider->setValue(0);
    connect(m_speedSlider, SIGNAL(valueChanged(int)), this, SLOT(onSpeedSliderChanged(int)));
    spdLay->addWidget(spdLbl);
    spdLay->addWidget(m_speedSlider, 1);

    m_cpuLabel = new QLabel(QString::fromUtf8("SoC 温度: -- °C"), clusterCard);
    m_cpuLabel->setObjectName("SubLabel");
    m_cpuLabel->setAlignment(Qt::AlignCenter);

    clusterLay->addWidget(cTitle);
    clusterLay->addWidget(m_gauge, 1);
    clusterLay->addLayout(gearLay);
    clusterLay->addLayout(spdLay);
    clusterLay->addWidget(m_cpuLabel);

    // 右侧：车灯/蜂鸣器硬件控制 + 背光 + AHT20 空调区
    QVBoxLayout *rightCol = new QVBoxLayout();
    rightCol->setSpacing(8);

    // 卡片 1：板载硬件车控（LED1~3 + PWM 蜂鸣器）
    QFrame *hwCard = new QFrame(this);
    hwCard->setObjectName("CardFrame");
    QVBoxLayout *hwLay = new QVBoxLayout(hwCard);
    hwLay->setContentsMargins(12, 8, 12, 10);
    hwLay->setSpacing(8);

    QLabel *hwTitle = new QLabel(QString::fromUtf8("车身灯光与报警（联动 ELF1 板载 LED / 蜂鸣器）"), hwCard);
    hwTitle->setObjectName("TitleLabel");

    QGridLayout *btnGrid = new QGridLayout();
    btnGrid->setSpacing(8);
    m_btnLowBeam = new QPushButton(QString::fromUtf8("近光灯 (LED2 绿)"), hwCard);
    m_btnBrakeLight = new QPushButton(QString::fromUtf8("警示/刹车灯 (LED1 红)"), hwCard);
    m_btnHazard = new QPushButton(QString::fromUtf8("双闪警示 (LED3 黄闪)"), hwCard);
    m_btnBuzzer = new QPushButton(QString::fromUtf8("蜂鸣器报警 (PWM)"), hwCard);

    QPushButton *hwBtns[4] = { m_btnLowBeam, m_btnBrakeLight, m_btnHazard, m_btnBuzzer };
    for (int i = 0; i < 4; ++i) {
        hwBtns[i]->setCheckable(true);
        hwBtns[i]->setMinimumHeight(44);
    }
    connect(m_btnLowBeam, SIGNAL(toggled(bool)), this, SLOT(onToggleLowBeam(bool)));
    connect(m_btnBrakeLight, SIGNAL(toggled(bool)), this, SLOT(onToggleBrakeLight(bool)));
    connect(m_btnHazard, SIGNAL(toggled(bool)), this, SLOT(onToggleHazard(bool)));
    connect(m_btnBuzzer, SIGNAL(toggled(bool)), this, SLOT(onToggleBuzzer(bool)));

    btnGrid->addWidget(m_btnLowBeam, 0, 0);
    btnGrid->addWidget(m_btnBrakeLight, 0, 1);
    btnGrid->addWidget(m_btnHazard, 1, 0);
    btnGrid->addWidget(m_btnBuzzer, 1, 1);

    hwLay->addWidget(hwTitle);
    hwLay->addLayout(btnGrid);

    // 卡片 2：LCD 背光调节
    QFrame *blCard = new QFrame(this);
    blCard->setObjectName("CardFrame");
    QVBoxLayout *blLay = new QVBoxLayout(blCard);
    blLay->setContentsMargins(12, 8, 12, 8);
    blLay->setSpacing(6);

    QHBoxLayout *blTop = new QHBoxLayout();
    int curBl = HalHardware::instance().getBacklight();
    int maxBl = HalHardware::instance().maxBacklight();
    m_blLabel = new QLabel(QString::fromUtf8("屏幕背光亮度：%1 / %2").arg(curBl).arg(maxBl), blCard);
    m_blLabel->setStyleSheet("font-size: 13px; font-weight: bold; background: transparent;");
    QPushButton *btnDay = new QPushButton(QString::fromUtf8("日间高亮"), blCard);
    QPushButton *btnNight = new QPushButton(QString::fromUtf8("夜间护眼"), blCard);
    btnDay->setMinimumHeight(32);
    btnNight->setMinimumHeight(32);
    connect(btnDay, SIGNAL(clicked()), this, SLOT(onDayMode()));
    connect(btnNight, SIGNAL(clicked()), this, SLOT(onNightMode()));

    blTop->addWidget(m_blLabel, 1);
    blTop->addWidget(btnDay);
    blTop->addWidget(btnNight);

    m_blSlider = new QSlider(Qt::Horizontal, blCard);
    m_blSlider->setRange(1, maxBl);
    m_blSlider->setValue(curBl);
    connect(m_blSlider, SIGNAL(valueChanged(int)), this, SLOT(onBacklightChanged(int)));

    blLay->addLayout(blTop);
    blLay->addWidget(m_blSlider);

    // 卡片 3：车内 AHT20 环境与空调面板
    QFrame *acCard = new QFrame(this);
    acCard->setObjectName("CardFrame");
    QVBoxLayout *acLay = new QVBoxLayout(acCard);
    acLay->setContentsMargins(12, 8, 12, 8);
    acLay->setSpacing(6);

    m_envLabel = new QLabel(QString::fromUtf8("车内温湿度 (AHT20): 读取中..."), acCard);
    m_envLabel->setStyleSheet("font-size: 13px; color: #38BDF8; font-weight: bold; background: transparent;");

    QHBoxLayout *acCtrl = new QHBoxLayout();
    acCtrl->setSpacing(8);
    m_btnAc = new QPushButton(QString::fromUtf8("A/C 已开启"), acCard);
    m_btnAc->setCheckable(true);
    m_btnAc->setChecked(true);
    m_btnAc->setMinimumHeight(40);
    QPushButton *btnDown = new QPushButton(" - ", acCard);
    QPushButton *btnUp = new QPushButton(" + ", acCard);
    btnDown->setFixedSize(48, 40);
    btnUp->setFixedSize(48, 40);
    m_acLabel = new QLabel(acCard);
    m_acLabel->setAlignment(Qt::AlignCenter);
    m_acLabel->setStyleSheet("font-size: 16px; font-weight: bold; color: #FFFFFF; background: transparent;");
    updateAcLabel();

    connect(m_btnAc, SIGNAL(toggled(bool)), this, SLOT(onToggleAc(bool)));
    connect(btnDown, SIGNAL(clicked()), this, SLOT(onAcTempDown()));
    connect(btnUp, SIGNAL(clicked()), this, SLOT(onAcTempUp()));

    acCtrl->addWidget(m_btnAc);
    acCtrl->addWidget(btnDown);
    acCtrl->addWidget(m_acLabel, 1);
    acCtrl->addWidget(btnUp);

    acLay->addWidget(m_envLabel);
    acLay->addLayout(acCtrl);

    rightCol->addWidget(hwCard);
    rightCol->addWidget(blCard);
    rightCol->addWidget(acCard);

    rootLay->addWidget(clusterCard);
    rootLay->addLayout(rightCol, 1);
}

void VehicleWidget::onSensorTick()
{
    EnvData env = HalHardware::instance().readAht20();
    QString tag = env.hardwareValid ? QString::fromUtf8("AHT20实测") : QString::fromUtf8("模拟");
    m_envLabel->setText(QString::fromUtf8("车内温度 %1°C  |  湿度 %2% (%3)")
                            .arg(env.temperatureC, 0, 'f', 1)
                            .arg(env.humidityPct, 0, 'f', 1)
                            .arg(tag));

    float cpuC = HalHardware::instance().readCpuTempC();
    m_cpuLabel->setText(QString::fromUtf8("处理器温度：%1 °C").arg(cpuC, 0, 'f', 1));
    emit envUpdated(env.temperatureC, env.humidityPct, env.hardwareValid);
}

void VehicleWidget::onSpeedSliderChanged(int val)
{
    m_gauge->setSpeedKmh(val);
    if (val > 0 && m_btnGearP->isChecked()) {
        onSelectGearD();
    }
}

void VehicleWidget::onSelectGearP()
{
    m_btnGearP->setChecked(true); m_btnGearR->setChecked(false);
    m_btnGearN->setChecked(false); m_btnGearD->setChecked(false);
    m_gauge->setGear("P");
    m_speedSlider->setValue(0);
}

void VehicleWidget::onSelectGearR()
{
    m_btnGearP->setChecked(false); m_btnGearR->setChecked(true);
    m_btnGearN->setChecked(false); m_btnGearD->setChecked(false);
    m_gauge->setGear("R");
    if (m_speedSlider->value() > 25) m_speedSlider->setValue(15);
}

void VehicleWidget::onSelectGearN()
{
    m_btnGearP->setChecked(false); m_btnGearR->setChecked(false);
    m_btnGearN->setChecked(true); m_btnGearD->setChecked(false);
    m_gauge->setGear("N");
}

void VehicleWidget::onSelectGearD()
{
    m_btnGearP->setChecked(false); m_btnGearR->setChecked(false);
    m_btnGearN->setChecked(false); m_btnGearD->setChecked(true);
    m_gauge->setGear("D");
}

void VehicleWidget::onToggleLowBeam(bool checked)
{
    HalHardware::instance().setLed(2, checked);
}

void VehicleWidget::onToggleBrakeLight(bool checked)
{
    HalHardware::instance().setLed(1, checked);
}

void VehicleWidget::onToggleHazard(bool checked)
{
    m_hazardOn = checked;
    if (checked) {
        m_hazardBlinkState = true;
        HalHardware::instance().setLed(3, true);
        m_hazardTimer->start(500);
    } else {
        m_hazardTimer->stop();
        HalHardware::instance().setLed(3, false);
    }
}

void VehicleWidget::onHazardTick()
{
    m_hazardBlinkState = !m_hazardBlinkState;
    HalHardware::instance().setLed(3, m_hazardBlinkState);
}

void VehicleWidget::onToggleBuzzer(bool checked)
{
    HalHardware::instance().setBuzzer(checked, 2200);
}

void VehicleWidget::onBacklightChanged(int level)
{
    HalHardware::instance().setBacklight(level);
    m_blLabel->setText(QString::fromUtf8("屏幕背光亮度：%1 / %2")
                           .arg(level)
                           .arg(HalHardware::instance().maxBacklight()));
}

void VehicleWidget::onDayMode()
{
    m_blSlider->setValue(HalHardware::instance().maxBacklight());
}

void VehicleWidget::onNightMode()
{
    m_blSlider->setValue(2);
}

void VehicleWidget::onAcTempDown()
{
    if (m_acTemp > 16) {
        --m_acTemp;
        updateAcLabel();
    }
}

void VehicleWidget::onAcTempUp()
{
    if (m_acTemp < 30) {
        ++m_acTemp;
        updateAcLabel();
    }
}

void VehicleWidget::onToggleAc(bool checked)
{
    m_acOn = checked;
    m_btnAc->setText(checked ? QString::fromUtf8("A/C 已开启") : QString::fromUtf8("A/C 已关闭"));
    updateAcLabel();
}

void VehicleWidget::updateAcLabel()
{
    m_acLabel->setText(m_acOn ? QString::fromUtf8("设定 %1°C").arg(m_acTemp)
                              : QString::fromUtf8("空调关闭"));
}
