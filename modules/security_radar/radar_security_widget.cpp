#include "radar_security_widget.h"
#include "hal_hardware.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QPainter>
#include <QPainterPath>
#include <QDateTime>
#include <cmath>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>

struct Hcsr04KernelResult {
    unsigned int pulse_us;
    unsigned int distance_mm;
    int valid;
};

RadarCurveCanvas::RadarCurveCanvas(QWidget *parent)
    : QWidget(parent)
    , m_curDist(120.0f)
{
    setMinimumSize(260, 155);
}

void RadarCurveCanvas::setData(const QVector<float> &rawPts, const QVector<float> &kfPts, float curDistCm)
{
    m_raw = rawPts;
    m_kf = kfPts;
    m_curDist = curDistCm;
    update();
}

void RadarCurveCanvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor("#0B1320"));

    int left = 36, right = 10, top = 16, bottom = 22;
    int gw = width() - left - right;
    int gh = height() - top - bottom;
    if (gw < 40 || gh < 40) return;

    float maxCm = 250.0f;
    auto cmToY = [&](float cm) -> double {
        if (cm < 0.0f) cm = 0.0f;
        if (cm > maxCm) cm = maxCm;
        return top + gh - (cm / maxCm) * gh;
    };

    QFont sf = font();
    sf.setPointSize(8);
    p.setFont(sf);
    for (int d = 50; d <= 200; d += 50) {
        double y = cmToY(static_cast<float>(d));
        p.setPen(QPen(QColor("#1B2A42"), 1));
        p.drawLine(left, static_cast<int>(y), left + gw, static_cast<int>(y));
        p.setPen(QColor("#64748B"));
        p.drawText(2, static_cast<int>(y) + 4, QString("%1").arg(d));
    }

    // 30cm 危险红线
    double yWarn = cmToY(30.0f);
    p.setPen(QPen(QColor("#EF4444"), 1.2, Qt::DashLine));
    p.drawLine(left, static_cast<int>(yWarn), left + gw, static_cast<int>(yWarn));

    // 绘制灰色原始噪声曲线
    if (m_raw.size() >= 2) {
        QPainterPath rawPath;
        for (int i = 0; i < m_raw.size(); ++i) {
            double x = left + (static_cast<double>(i) / 49.0) * gw;
            double y = cmToY(m_raw.at(i));
            if (i == 0) rawPath.moveTo(x, y);
            else rawPath.lineTo(x, y);
        }
        p.setPen(QPen(QColor("#64748B"), 1.4));
        p.drawPath(rawPath);
    }

    // 绘制亮青色卡尔曼滤波后曲线
    if (m_kf.size() >= 2) {
        QPainterPath kfPath;
        for (int i = 0; i < m_kf.size(); ++i) {
            double x = left + (static_cast<double>(i) / 49.0) * gw;
            double y = cmToY(m_kf.at(i));
            if (i == 0) kfPath.moveTo(x, y);
            else kfPath.lineTo(x, y);
        }
        p.setPen(QPen(QColor("#22D3EE"), 2.5));
        p.drawPath(kfPath);
    }

    // 图例
    p.setPen(QColor("#94A3B8"));
    p.drawText(left + 4, height() - 5, QString::fromUtf8("灰线: 原始HC-SR04  |  青线: 卡尔曼滤波平滑 (cm)"));
}

RadarSecurityWidget::RadarSecurityWidget(QWidget *parent)
    : CarModuleWidget(parent)
    , m_hcsr04Fd(-1)
    , m_kf(0.08f, 2.4f)
    , m_rawErrAccum(0.0)
    , m_kfErrAccum(0.0)
    , m_errSamples(0)
    , m_radarSimMode(false)
    , m_simTrueDistCm(110.0f)
    , m_lastKfDistCm(110.0f)
    , m_radarBeepOn(false)
    , m_sentryArmed(true)
    , m_simPirCount(0)
    , m_beepPhase(0)
{
    m_hcsr04Fd = ::open("/dev/hcsr04", O_RDONLY);
    if (m_hcsr04Fd < 0) {
        // 未加载 /dev/hcsr04 时默认进入可交互模拟模式，便于当前直接演示卡尔曼滤波效果
        m_radarSimMode = true;
    }

    m_pirClient = new PirFasyncClient(this);
    connect(m_pirClient, SIGNAL(pirEventReceived(bool, uint, bool)),
            this, SLOT(onPirEventReceived(bool, uint, bool)));
    m_pirClient->openDevice("/dev/pir_sensor");

    setupUi();

    m_radarTimer = new QTimer(this);
    connect(m_radarTimer, SIGNAL(timeout()), this, SLOT(onRadarTick()));
    m_radarTimer->start(200);

    m_beepTimer = new QTimer(this);
    connect(m_beepTimer, SIGNAL(timeout()), this, SLOT(onBeepTick()));
}

RadarSecurityWidget::~RadarSecurityWidget()
{
    m_radarTimer->stop();
    m_beepTimer->stop();
    HalHardware::instance().setBuzzer(false);
    if (m_hcsr04Fd >= 0) {
        ::close(m_hcsr04Fd);
        m_hcsr04Fd = -1;
    }
}

void RadarSecurityWidget::setupUi()
{
    QHBoxLayout *rootLay = new QHBoxLayout(this);
    rootLay->setContentsMargins(10, 8, 10, 8);
    rootLay->setSpacing(10);

    // 左栏：HC-SR04 超声波测距 + 卡尔曼滤波实时对比
    QFrame *radarCard = new QFrame(this);
    radarCard->setObjectName("CardFrame");
    QVBoxLayout *rLay = new QVBoxLayout(radarCard);
    rLay->setContentsMargins(10, 8, 10, 8);
    rLay->setSpacing(6);

    QHBoxLayout *rHdr = new QHBoxLayout();
    QLabel *rTitle = new QLabel(QString::fromUtf8("超声波倒车测距 · 卡尔曼滤波"), radarCard);
    rTitle->setObjectName("TitleLabel");
    m_btnRadarSim = new QPushButton(m_radarSimMode ? QString::fromUtf8("模拟测距") : QString::fromUtf8("硬件/dev/hcsr04"), radarCard);
    m_btnRadarSim->setCheckable(true);
    m_btnRadarSim->setChecked(m_radarSimMode);
    m_btnRadarSim->setFixedHeight(30);
    connect(m_btnRadarSim, SIGNAL(toggled(bool)), this, SLOT(onToggleRadarSim(bool)));
    rHdr->addWidget(rTitle, 1);
    rHdr->addWidget(m_btnRadarSim);

    QHBoxLayout *valRow = new QHBoxLayout();
    m_distBigLabel = new QLabel("110.0 cm", radarCard);
    m_distBigLabel->setStyleSheet("font-size: 28px; font-weight: bold; color: #22D3EE; background: transparent;");
    m_errStatLabel = new QLabel(QString::fromUtf8("原始误差: --%  →  卡尔曼: --%"), radarCard);
    m_errStatLabel->setStyleSheet("font-size: 11px; color: #34D399; background: transparent;");
    valRow->addWidget(m_distBigLabel);
    valRow->addStretch();
    valRow->addWidget(m_errStatLabel);

    m_canvas = new RadarCurveCanvas(radarCard);

    QHBoxLayout *simCtrl = new QHBoxLayout();
    QLabel *slLbl = new QLabel(QString::fromUtf8("模拟障碍距"), radarCard);
    slLbl->setObjectName("SubLabel");
    m_simDistSlider = new QSlider(Qt::Horizontal, radarCard);
    m_simDistSlider->setRange(12, 230);
    m_simDistSlider->setValue(110);
    connect(m_simDistSlider, SIGNAL(valueChanged(int)), this, SLOT(onSimDistChanged(int)));

    m_btnBeep = new QPushButton(QString::fromUtf8("倒车蜂鸣:关"), radarCard);
    m_btnBeep->setCheckable(true);
    m_btnBeep->setFixedHeight(34);
    connect(m_btnBeep, SIGNAL(toggled(bool)), this, SLOT(onToggleRadarBeep(bool)));

    simCtrl->addWidget(slLbl);
    simCtrl->addWidget(m_simDistSlider, 1);
    simCtrl->addWidget(m_btnBeep);

    rLay->addLayout(rHdr);
    rLay->addLayout(valRow);
    rLay->addWidget(m_canvas, 1);
    rLay->addLayout(simCtrl);

    // 右栏：HC-SR501 人体红外监控 (GPIO双边沿中断 + fasync/SIGIO)
    QFrame *pirCard = new QFrame(this);
    pirCard->setObjectName("CardFrame");
    pirCard->setFixedWidth(255);
    QVBoxLayout *pLay = new QVBoxLayout(pirCard);
    pLay->setContentsMargins(10, 8, 10, 8);
    pLay->setSpacing(6);

    QHBoxLayout *pHdr = new QHBoxLayout();
    QLabel *pTitle = new QLabel(QString::fromUtf8("人体红外安防"), pirCard);
    pTitle->setObjectName("TitleLabel");
    m_btnSentry = new QPushButton(QString::fromUtf8("布防中"), pirCard);
    m_btnSentry->setCheckable(true);
    m_btnSentry->setChecked(true);
    m_btnSentry->setFixedHeight(30);
    connect(m_btnSentry, SIGNAL(toggled(bool)), this, SLOT(onToggleSentryArmed(bool)));
    pHdr->addWidget(pTitle, 1);
    pHdr->addWidget(m_btnSentry);

    QString pirHwTag = m_pirClient->isHardwareConnected()
        ? QString::fromUtf8("状态: 无人安全（SIGIO 已挂载）")
        : QString::fromUtf8("状态: 无人安全（待接 /dev/pir_sensor）");
    m_pirStateLabel = new QLabel(pirHwTag, pirCard);
    m_pirStateLabel->setWordWrap(true);
    m_pirStateLabel->setStyleSheet("background-color: #103A2D; border: 1px solid #10B981; border-radius: 8px; padding: 8px; font-size: 12px; color: #FFFFFF;");

    m_logList = new QListWidget(pirCard);
    m_logList->addItem(QString::fromUtf8("[%1] 哨兵安防已就绪").arg(QDateTime::currentDateTime().toString("HH:mm:ss")));

    QHBoxLayout *pirSimRow = new QHBoxLayout();
    QPushButton *btnEnter = new QPushButton(QString::fromUtf8("模拟有人靠近"), pirCard);
    btnEnter->setObjectName("DangerBtn");
    btnEnter->setMinimumHeight(34);
    QPushButton *btnLeave = new QPushButton(QString::fromUtf8("解除"), pirCard);
    btnLeave->setMinimumHeight(34);
    connect(btnEnter, SIGNAL(clicked()), this, SLOT(onSimulateHumanEnter()));
    connect(btnLeave, SIGNAL(clicked()), this, SLOT(onSimulateHumanLeave()));
    pirSimRow->addWidget(btnEnter, 1);
    pirSimRow->addWidget(btnLeave);

    pLay->addLayout(pHdr);
    pLay->addWidget(m_pirStateLabel);
    pLay->addWidget(m_logList, 1);
    pLay->addLayout(pirSimRow);

    rootLay->addWidget(radarCard, 1);
    rootLay->addWidget(pirCard);
}

bool RadarSecurityWidget::readHcsr04Hardware(float &outDistCm)
{
    if (m_hcsr04Fd < 0) return false;
    Hcsr04KernelResult res;
    ssize_t n = ::read(m_hcsr04Fd, &res, sizeof(res));
    if (n == static_cast<ssize_t>(sizeof(res)) && res.valid) {
        outDistCm = static_cast<float>(res.distance_mm) / 10.0f;
        return true;
    }
    return false;
}

void RadarSecurityWidget::onRadarTick()
{
    float rawCm = m_simTrueDistCm;
    bool valid = false;

    if (!m_radarSimMode && readHcsr04Hardware(rawCm)) {
        valid = true;
    } else {
        // 模拟 HC-SR04 约 ±4.7% 的典型超声波测量抖动噪声 + 偶发毛刺
        float noisePct = ((qrand() % 180) - 90) / 1000.0f; // +-9% 均匀 -> 平均绝对误差约 ~4.5%
        rawCm = m_simTrueDistCm * (1.0f + noisePct);
        if ((qrand() % 20) == 0) {
            rawCm += ((qrand() % 2) ? 18.0f : -18.0f); // 偶发反射毛刺
        }
        if (rawCm < 5.0f) rawCm = 5.0f;
        valid = true;
    }

    if (!valid) return;

    float kfCm = m_kf.update(rawCm);
    m_lastKfDistCm = kfCm;

    m_rawHist.append(rawCm);
    m_kfHist.append(kfCm);
    if (m_rawHist.size() > 50) m_rawHist.remove(0);
    if (m_kfHist.size() > 50) m_kfHist.remove(0);

    // 统计模拟基准下的平均相对误差对比
    if (m_radarSimMode && m_simTrueDistCm > 1.0f) {
        m_rawErrAccum += std::fabs(rawCm - m_simTrueDistCm) / m_simTrueDistCm * 100.0;
        m_kfErrAccum += std::fabs(kfCm - m_simTrueDistCm) / m_simTrueDistCm * 100.0;
        m_errSamples++;
        double rawMre = m_rawErrAccum / m_errSamples;
        double kfMre = m_kfErrAccum / m_errSamples;
        m_errStatLabel->setText(QString::fromUtf8("平均误差: 原始%1% → 卡尔曼%2%")
                                    .arg(rawMre, 0, 'f', 1)
                                    .arg(kfMre, 0, 'f', 1));
    } else {
        m_errStatLabel->setText(QString::fromUtf8("原始 %1cm → 滤波 %2cm")
                                    .arg(rawCm, 0, 'f', 1)
                                    .arg(kfCm, 0, 'f', 1));
    }

    QString color = (kfCm < 30.0f) ? "#EF4444" : ((kfCm < 80.0f) ? "#F59E0B" : "#22D3EE");
    m_distBigLabel->setText(QString("%1 cm").arg(kfCm, 0, 'f', 1));
    m_distBigLabel->setStyleSheet(QString("font-size: 28px; font-weight: bold; color: %1; background: transparent;").arg(color));

    m_canvas->setData(m_rawHist, m_kfHist, kfCm);
    emit filteredDistanceUpdated(kfCm, true);
}

void RadarSecurityWidget::onBeepTick()
{
    if (!m_radarBeepOn) {
        HalHardware::instance().setBuzzer(false);
        return;
    }
    m_beepPhase++;
    if (m_lastKfDistCm < 30.0f) {
        HalHardware::instance().setBuzzer(true, 2600); // 极近长鸣
    } else if (m_lastKfDistCm < 80.0f) {
        HalHardware::instance().setBuzzer((m_beepPhase % 2) == 0, 2000); // 较近急促滴滴
    } else if (m_lastKfDistCm < 130.0f) {
        HalHardware::instance().setBuzzer((m_beepPhase % 5) == 0, 1600); // 缓慢提示
    } else {
        HalHardware::instance().setBuzzer(false);
    }
}

void RadarSecurityWidget::onToggleRadarSim(bool checked)
{
    m_radarSimMode = checked;
    m_rawErrAccum = 0.0;
    m_kfErrAccum = 0.0;
    m_errSamples = 0;
    m_btnRadarSim->setText(checked ? QString::fromUtf8("模拟测距") : QString::fromUtf8("硬件/dev/hcsr04"));
}

void RadarSecurityWidget::onSimDistChanged(int cm)
{
    m_simTrueDistCm = static_cast<float>(cm);
    m_rawErrAccum = 0.0;
    m_kfErrAccum = 0.0;
    m_errSamples = 0;
}

void RadarSecurityWidget::onToggleRadarBeep(bool checked)
{
    m_radarBeepOn = checked;
    m_btnBeep->setText(checked ? QString::fromUtf8("倒车蜂鸣:开") : QString::fromUtf8("倒车蜂鸣:关"));
    if (checked) {
        m_beepTimer->start(180);
    } else {
        m_beepTimer->stop();
        HalHardware::instance().setBuzzer(false);
    }
}

void RadarSecurityWidget::onToggleSentryArmed(bool checked)
{
    m_sentryArmed = checked;
    m_btnSentry->setText(checked ? QString::fromUtf8("布防中") : QString::fromUtf8("已撤防"));
    if (!checked) {
        HalHardware::instance().setLed(1, false);
        HalHardware::instance().setBuzzer(false);
    }
}

void RadarSecurityWidget::onPirEventReceived(bool humanDetected, unsigned int count, bool fromHardware)
{
    QString ts = QDateTime::currentDateTime().toString("HH:mm:ss");
    QString src = fromHardware ? QString::fromUtf8("SIGIO硬件") : QString::fromUtf8("模拟");

    if (humanDetected) {
        m_pirStateLabel->setStyleSheet("background-color: #7F1D1D; border: 2px solid #EF4444; border-radius: 8px; padding: 8px; font-size: 12px; font-weight: bold; color: #FFFFFF;");
        m_pirStateLabel->setText(QString::fromUtf8("告警：检测到人体靠近！(累计 %1 次)").arg(count));
        m_logList->insertItem(0, QString::fromUtf8("[%1] 有人靠近 (%2 #%3)").arg(ts, src).arg(count));

        if (m_sentryArmed) {
            HalHardware::instance().setLed(1, true);
            HalHardware::instance().setBuzzer(true, 2400);
            QTimer::singleShot(350, this, SLOT(onBeepTick()));
            emit pirAlertTriggered(true, QString::fromUtf8("安防告警：车辆附近检测到人员靠近"));
        }
    } else {
        m_pirStateLabel->setStyleSheet("background-color: #103A2D; border: 1px solid #10B981; border-radius: 8px; padding: 8px; font-size: 12px; color: #FFFFFF;");
        m_pirStateLabel->setText(QString::fromUtf8("状态: 无人安全（累计触发 %1 次）").arg(count));
        m_logList->insertItem(0, QString::fromUtf8("[%1] 目标离开 (%2)").arg(ts, src));
        HalHardware::instance().setLed(1, false);
        HalHardware::instance().setBuzzer(false);
        emit pirAlertTriggered(false, QString());
    }

    while (m_logList->count() > 20) {
        delete m_logList->takeItem(m_logList->count() - 1);
    }
}

void RadarSecurityWidget::onSimulateHumanEnter()
{
    m_simPirCount++;
    onPirEventReceived(true, m_simPirCount, false);
}

void RadarSecurityWidget::onSimulateHumanLeave()
{
    onPirEventReceived(false, m_simPirCount, false);
}
