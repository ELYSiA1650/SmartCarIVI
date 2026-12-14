#include "thermal_widget.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QPainter>
#include <QPainterPath>

TempTrendCanvas::TempTrendCanvas(QWidget *parent)
    : QWidget(parent)
    , m_curTemp(24.0f)
    , m_highTh(40.0f)
    , m_fireTh(60.0f)
    , m_level(0)
{
    setMinimumSize(260, 170);
}

void TempTrendCanvas::updateData(const QVector<float> &history, float curTemp, float highTh, float fireTh, int level)
{
    m_history = history;
    m_curTemp = curTemp;
    m_highTh = highTh;
    m_fireTh = fireTh;
    m_level = level;
    update();
}

void TempTrendCanvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.fillRect(rect(), QColor("#0B1320"));

    int left = 38, right = 12, top = 16, bottom = 22;
    int gw = width() - left - right;
    int gh = height() - top - bottom;
    if (gw < 40 || gh < 40) return;

    float minT = 10.0f;
    float maxT = 90.0f;

    auto tempToY = [&](float t) -> double {
        if (t < minT) t = minT;
        if (t > maxT) t = maxT;
        return top + gh - ((t - minT) / (maxT - minT)) * gh;
    };

    // 网格与 Y 轴刻度
    QFont sf = font();
    sf.setPointSize(8);
    p.setFont(sf);
    for (int t = 20; t <= 80; t += 20) {
        double y = tempToY(static_cast<float>(t));
        p.setPen(QPen(QColor("#1B2A42"), 1));
        p.drawLine(left, static_cast<int>(y), left + gw, static_cast<int>(y));
        p.setPen(QColor("#64748B"));
        p.drawText(2, static_cast<int>(y) + 4, QString("%1C").arg(t));
    }

    // 高温预警虚线 (橙)
    double yHigh = tempToY(m_highTh);
    p.setPen(QPen(QColor("#F59E0B"), 1.5, Qt::DashLine));
    p.drawLine(left, static_cast<int>(yHigh), left + gw, static_cast<int>(yHigh));
    p.setPen(QColor("#F59E0B"));
    p.drawText(left + 4, static_cast<int>(yHigh) - 3, QString::fromUtf8("高温预警 %1°C").arg(m_highTh, 0, 'f', 0));

    // 起火报警虚线 (红)
    double yFire = tempToY(m_fireTh);
    p.setPen(QPen(QColor("#EF4444"), 1.5, Qt::DashLine));
    p.drawLine(left, static_cast<int>(yFire), left + gw, static_cast<int>(yFire));
    p.setPen(QColor("#EF4444"));
    p.drawText(left + 4, static_cast<int>(yFire) - 3, QString::fromUtf8("起火报警 %1°C").arg(m_fireTh, 0, 'f', 0));

    // 温度历史折线
    if (m_history.size() >= 2) {
        QPainterPath path;
        int n = m_history.size();
        for (int i = 0; i < n; ++i) {
            double x = left + (static_cast<double>(i) / 59.0) * gw;
            double y = tempToY(m_history.at(i));
            if (i == 0) path.moveTo(x, y);
            else path.lineTo(x, y);
        }
        QColor lineColor = (m_level == 2) ? QColor("#EF4444")
                         : ((m_level == 1) ? QColor("#F59E0B") : QColor("#22D3EE"));
        p.setPen(QPen(lineColor, 2.5));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }

    p.setPen(QColor("#64748B"));
    p.drawText(left, height() - 5, QString::fromUtf8("实时温度曲线（近 30 秒 · 500ms/点）"));
}

ThermalWidget::ThermalWidget(QWidget *parent)
    : CarModuleWidget(parent)
{
    m_monitor = new ThermalMonitor(this);
    setupUi();

    connect(m_monitor, SIGNAL(readingUpdated(float, float, float, bool, int)),
            this, SLOT(onReadingUpdated(float, float, float, bool, int)));
    connect(m_monitor, SIGNAL(alarmLevelChanged(int, float, QString)),
            this, SLOT(onAlarmLevelChanged(int, float, QString)));
}

ThermalWidget::~ThermalWidget()
{
}

void ThermalWidget::setupUi()
{
    QVBoxLayout *rootLay = new QVBoxLayout(this);
    rootLay->setContentsMargins(10, 8, 10, 8);
    rootLay->setSpacing(8);

    // 顶部报警状态横幅
    m_bannerFrame = new QFrame(this);
    m_bannerFrame->setObjectName("CardFrame");
    m_bannerFrame->setStyleSheet("QFrame#CardFrame { background-color: #103A2D; border: 1px solid #10B981; border-radius: 10px; }");
    QHBoxLayout *banLay = new QHBoxLayout(m_bannerFrame);
    banLay->setContentsMargins(12, 8, 12, 8);

    m_bannerLabel = new QLabel(QString::fromUtf8("状态安全：车内温度正常，持续监测中（AHT20）"), m_bannerFrame);
    m_bannerLabel->setStyleSheet("font-size: 14px; font-weight: bold; color: #FFFFFF; background: transparent;");

    m_btnMute = new QPushButton(QString::fromUtf8("蜂鸣消音"), m_bannerFrame);
    m_btnMute->setCheckable(true);
    m_btnMute->setFixedSize(92, 34);
    connect(m_btnMute, SIGNAL(toggled(bool)), this, SLOT(onToggleMute(bool)));

    QPushButton *btnReset = new QPushButton(QString::fromUtf8("复位报警"), m_bannerFrame);
    btnReset->setFixedSize(92, 34);
    connect(btnReset, SIGNAL(clicked()), this, SLOT(onResetAlarm()));

    banLay->addWidget(m_bannerLabel, 1);
    banLay->addWidget(m_btnMute);
    banLay->addWidget(btnReset);

    // 中间左右双栏：左侧大温度读数 + 实时曲线；右侧阈值设置 + 模拟演示面板
    QHBoxLayout *bodyLay = new QHBoxLayout();
    bodyLay->setSpacing(10);

    // 左栏：读数与实时折线
    QFrame *leftCard = new QFrame(this);
    leftCard->setObjectName("CardFrame");
    QVBoxLayout *leftLay = new QVBoxLayout(leftCard);
    leftLay->setContentsMargins(12, 10, 12, 10);
    leftLay->setSpacing(6);

    QHBoxLayout *numRow = new QHBoxLayout();
    m_bigTempLabel = new QLabel("24.0 °C", leftCard);
    m_bigTempLabel->setStyleSheet("font-size: 34px; font-weight: bold; color: #22D3EE; background: transparent;");
    m_detailLabel = new QLabel(QString::fromUtf8("湿度: --%\n3秒温升: +0.0°C\n数据源: AHT20"), leftCard);
    m_detailLabel->setStyleSheet("font-size: 12px; color: #94A3B8; background: transparent;");
    numRow->addWidget(m_bigTempLabel);
    numRow->addStretch();
    numRow->addWidget(m_detailLabel);

    m_canvas = new TempTrendCanvas(leftCard);

    leftLay->addLayout(numRow);
    leftLay->addWidget(m_canvas, 1);

    // 右栏：报警阈值配置 + 模拟火情测试区
    QVBoxLayout *rightCol = new QVBoxLayout();
    rightCol->setSpacing(8);

    // 卡片 1：阈值设定
    QFrame *thCard = new QFrame(this);
    thCard->setObjectName("CardFrame");
    thCard->setFixedWidth(280);
    QVBoxLayout *thLay = new QVBoxLayout(thCard);
    thLay->setContentsMargins(10, 8, 10, 8);
    thLay->setSpacing(6);

    QLabel *thTitle = new QLabel(QString::fromUtf8("自动报警阈值设置"), thCard);
    thTitle->setObjectName("TitleLabel");

    QHBoxLayout *highRow = new QHBoxLayout();
    QPushButton *btnHMinus = new QPushButton("-", thCard);
    QPushButton *btnHPlus = new QPushButton("+", thCard);
    btnHMinus->setFixedSize(40, 34);
    btnHPlus->setFixedSize(40, 34);
    m_highThLabel = new QLabel(thCard);
    m_highThLabel->setAlignment(Qt::AlignCenter);
    m_highThLabel->setStyleSheet("font-size: 13px; color: #F59E0B; font-weight: bold; background: transparent;");
    connect(btnHMinus, SIGNAL(clicked()), this, SLOT(onHighDown()));
    connect(btnHPlus, SIGNAL(clicked()), this, SLOT(onHighUp()));
    highRow->addWidget(btnHMinus);
    highRow->addWidget(m_highThLabel, 1);
    highRow->addWidget(btnHPlus);

    QHBoxLayout *fireRow = new QHBoxLayout();
    QPushButton *btnFMinus = new QPushButton("-", thCard);
    QPushButton *btnFPlus = new QPushButton("+", thCard);
    btnFMinus->setFixedSize(40, 34);
    btnFPlus->setFixedSize(40, 34);
    m_fireThLabel = new QLabel(thCard);
    m_fireThLabel->setAlignment(Qt::AlignCenter);
    m_fireThLabel->setStyleSheet("font-size: 13px; color: #EF4444; font-weight: bold; background: transparent;");
    connect(btnFMinus, SIGNAL(clicked()), this, SLOT(onFireDown()));
    connect(btnFPlus, SIGNAL(clicked()), this, SLOT(onFireUp()));
    fireRow->addWidget(btnFMinus);
    fireRow->addWidget(m_fireThLabel, 1);
    fireRow->addWidget(btnFPlus);

    QLabel *ruleTip = new QLabel(QString::fromUtf8("联动：高温→黄灯+间歇鸣响 | 起火/骤升≥3°C→红黄爆闪+急促警笛"), thCard);
    ruleTip->setWordWrap(true);
    ruleTip->setStyleSheet("font-size: 11px; color: #8BA3C7; background: transparent;");

    thLay->addWidget(thTitle);
    thLay->addLayout(highRow);
    thLay->addLayout(fireRow);
    thLay->addWidget(ruleTip);

    // 卡片 2：传感器实测 / 模拟火情演示
    QFrame *simCard = new QFrame(this);
    simCard->setObjectName("CardFrame");
    simCard->setFixedWidth(280);
    QVBoxLayout *simLay = new QVBoxLayout(simCard);
    simLay->setContentsMargins(10, 8, 10, 8);
    simLay->setSpacing(6);

    QHBoxLayout *simHdr = new QHBoxLayout();
    QLabel *simTitle = new QLabel(QString::fromUtf8("测试与演练"), simCard);
    simTitle->setObjectName("TitleLabel");
    m_btnSimMode = new QPushButton(QString::fromUtf8("当前: 实测模式"), simCard);
    m_btnSimMode->setCheckable(true);
    m_btnSimMode->setMinimumHeight(32);
    connect(m_btnSimMode, SIGNAL(toggled(bool)), this, SLOT(onToggleSimMode(bool)));
    simHdr->addWidget(simTitle);
    simHdr->addStretch();
    simHdr->addWidget(m_btnSimMode);

    QHBoxLayout *slRow = new QHBoxLayout();
    m_simValLabel = new QLabel("24°C", simCard);
    m_simValLabel->setFixedWidth(44);
    m_simValLabel->setObjectName("SubLabel");
    m_simSlider = new QSlider(Qt::Horizontal, simCard);
    m_simSlider->setRange(15, 85);
    m_simSlider->setValue(24);
    connect(m_simSlider, SIGNAL(valueChanged(int)), this, SLOT(onSimSliderChanged(int)));
    slRow->addWidget(m_simValLabel);
    slRow->addWidget(m_simSlider, 1);

    QHBoxLayout *presetRow = new QHBoxLayout();
    presetRow->setSpacing(6);
    QPushButton *btnNorm = new QPushButton(QString::fromUtf8("正常24°C"), simCard);
    QPushButton *btnHot = new QPushButton(QString::fromUtf8("高温48°C"), simCard);
    QPushButton *btnFire = new QPushButton(QString::fromUtf8("起火72°C"), simCard);
    btnFire->setObjectName("DangerBtn");
    btnNorm->setMinimumHeight(36);
    btnHot->setMinimumHeight(36);
    btnFire->setMinimumHeight(36);
    connect(btnNorm, SIGNAL(clicked()), this, SLOT(onPresetNormal()));
    connect(btnHot, SIGNAL(clicked()), this, SLOT(onPresetHighTemp()));
    connect(btnFire, SIGNAL(clicked()), this, SLOT(onPresetFire()));
    presetRow->addWidget(btnNorm);
    presetRow->addWidget(btnHot);
    presetRow->addWidget(btnFire);

    simLay->addLayout(simHdr);
    simLay->addLayout(slRow);
    simLay->addLayout(presetRow);

    rightCol->addWidget(thCard);
    rightCol->addWidget(simCard);
    rightCol->addStretch();

    bodyLay->addWidget(leftCard, 1);
    bodyLay->addLayout(rightCol);

    rootLay->addWidget(m_bannerFrame);
    rootLay->addLayout(bodyLay, 1);

    refreshThresholdLabels();
}

void ThermalWidget::refreshThresholdLabels()
{
    m_highThLabel->setText(QString::fromUtf8("高温预警: %1°C").arg(m_monitor->highTempThreshold(), 0, 'f', 0));
    m_fireThLabel->setText(QString::fromUtf8("起火报警: %1°C").arg(m_monitor->fireTempThreshold(), 0, 'f', 0));
}

void ThermalWidget::onReadingUpdated(float tempC, float humPct, float rise3s, bool hwValid, int level)
{
    m_bigTempLabel->setText(QString("%1 °C").arg(tempC, 0, 'f', 1));
    QString color = (level == ThermalMonitor::LevelFire) ? "#EF4444"
                  : ((level == ThermalMonitor::LevelHighTemp) ? "#F59E0B" : "#22D3EE");
    m_bigTempLabel->setStyleSheet(QString("font-size: 34px; font-weight: bold; color: %1; background: transparent;").arg(color));

    QString src = m_monitor->isSimulating() ? QString::fromUtf8("模拟测试")
                : (hwValid ? QString::fromUtf8("AHT20实测") : QString::fromUtf8("虚拟保底"));
    m_detailLabel->setText(QString::fromUtf8("湿度: %1%\n3秒温升: %2%3°C\n数据源: %4")
                               .arg(humPct, 0, 'f', 1)
                               .arg(rise3s >= 0 ? "+" : "")
                               .arg(rise3s, 0, 'f', 1)
                               .arg(src));

    m_canvas->updateData(m_monitor->historyTemps(), tempC,
                         m_monitor->highTempThreshold(), m_monitor->fireTempThreshold(), level);
    emit envReadingUpdated(tempC, humPct, hwValid);
}

void ThermalWidget::onAlarmLevelChanged(int newLevel, float tempC, const QString &reason)
{
    if (newLevel == ThermalMonitor::LevelFire) {
        m_bannerFrame->setStyleSheet("QFrame#CardFrame { background-color: #7F1D1D; border: 2px solid #EF4444; border-radius: 10px; }");
        m_bannerLabel->setText(QString::fromUtf8("【紧急火警】%1").arg(reason));
        m_btnMute->setChecked(false);
    } else if (newLevel == ThermalMonitor::LevelHighTemp) {
        m_bannerFrame->setStyleSheet("QFrame#CardFrame { background-color: #78350F; border: 2px solid #F59E0B; border-radius: 10px; }");
        m_bannerLabel->setText(QString::fromUtf8("【高温预警】%1").arg(reason));
    } else {
        m_bannerFrame->setStyleSheet("QFrame#CardFrame { background-color: #103A2D; border: 1px solid #10B981; border-radius: 10px; }");
        m_bannerLabel->setText(QString::fromUtf8("状态安全：车内温度正常，持续监测中"));
        m_btnMute->setChecked(false);
    }
    emit globalAlarmChanged(newLevel, tempC, reason);
}

void ThermalWidget::onHighDown() { m_monitor->setHighTempThreshold(m_monitor->highTempThreshold() - 2.0f); refreshThresholdLabels(); }
void ThermalWidget::onHighUp()   { m_monitor->setHighTempThreshold(m_monitor->highTempThreshold() + 2.0f); refreshThresholdLabels(); }
void ThermalWidget::onFireDown() { m_monitor->setFireTempThreshold(m_monitor->fireTempThreshold() - 2.0f); refreshThresholdLabels(); }
void ThermalWidget::onFireUp()   { m_monitor->setFireTempThreshold(m_monitor->fireTempThreshold() + 2.0f); refreshThresholdLabels(); }

void ThermalWidget::onToggleMute(bool checked)
{
    m_monitor->setMuted(checked);
    m_btnMute->setText(checked ? QString::fromUtf8("已静音") : QString::fromUtf8("蜂鸣消音"));
}

void ThermalWidget::onResetAlarm()
{
    m_btnSimMode->setChecked(false);
    m_simSlider->setValue(24);
    m_monitor->setSimulationMode(false);
    m_monitor->resetAlarm();
}

void ThermalWidget::onToggleSimMode(bool checked)
{
    m_btnSimMode->setText(checked ? QString::fromUtf8("当前: 模拟演练") : QString::fromUtf8("当前: 实测模式"));
    m_monitor->setSimulationMode(checked, static_cast<float>(m_simSlider->value()));
}

void ThermalWidget::onSimSliderChanged(int val)
{
    m_simValLabel->setText(QString("%1°C").arg(val));
    if (!m_btnSimMode->isChecked()) {
        m_btnSimMode->setChecked(true);
    }
    m_monitor->setSimulatedTemp(static_cast<float>(val));
}

void ThermalWidget::onPresetNormal()
{
    m_btnSimMode->setChecked(true);
    m_simSlider->setValue(24);
}

void ThermalWidget::onPresetHighTemp()
{
    m_btnSimMode->setChecked(true);
    m_simSlider->setValue(48);
}

void ThermalWidget::onPresetFire()
{
    m_btnSimMode->setChecked(true);
    m_simSlider->setValue(72);
}
