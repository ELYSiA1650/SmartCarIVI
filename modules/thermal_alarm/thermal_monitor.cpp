#include "thermal_monitor.h"
#include "hal_hardware.h"

ThermalMonitor::ThermalMonitor(QObject *parent)
    : QObject(parent)
    , m_highThreshold(40.0f)
    , m_fireThreshold(60.0f)
    , m_rapidRiseThreshold(3.0f)
    , m_currentTemp(24.0f)
    , m_currentHum(48.0f)
    , m_riseRate3s(0.0f)
    , m_hwValid(false)
    , m_simMode(false)
    , m_simTemp(24.0f)
    , m_level(LevelNormal)
    , m_muted(false)
    , m_alertStep(0)
{
    m_sampleTimer = new QTimer(this);
    connect(m_sampleTimer, SIGNAL(timeout()), this, SLOT(onSampleTick()));
    m_sampleTimer->start(500); // 500ms 高频采样，迅速响应温度骤升

    m_alertTimer = new QTimer(this);
    connect(m_alertTimer, SIGNAL(timeout()), this, SLOT(onAlertPatternTick()));

    onSampleTick();
}

ThermalMonitor::~ThermalMonitor()
{
    m_sampleTimer->stop();
    stopHardwareAlerts();
}

void ThermalMonitor::setHighTempThreshold(float tempC)
{
    if (tempC < 25.0f) tempC = 25.0f;
    if (tempC > m_fireThreshold - 5.0f) tempC = m_fireThreshold - 5.0f;
    m_highThreshold = tempC;
    evaluateAlarm(m_currentTemp, m_riseRate3s);
}

void ThermalMonitor::setFireTempThreshold(float tempC)
{
    if (tempC < m_highThreshold + 5.0f) tempC = m_highThreshold + 5.0f;
    if (tempC > 95.0f) tempC = 95.0f;
    m_fireThreshold = tempC;
    evaluateAlarm(m_currentTemp, m_riseRate3s);
}

void ThermalMonitor::setRapidRiseThreshold(float deltaCPer3Sec)
{
    if (deltaCPer3Sec < 1.0f) deltaCPer3Sec = 1.0f;
    m_rapidRiseThreshold = deltaCPer3Sec;
}

void ThermalMonitor::setMuted(bool muted)
{
    m_muted = muted;
    if (m_muted) {
        HalHardware::instance().setBuzzer(false);
    }
}

void ThermalMonitor::resetAlarm()
{
    m_muted = false;
    if (m_simMode) {
        m_simTemp = 24.0f;
    }
    m_history.clear();
    m_riseRate3s = 0.0f;
    if (m_level != LevelNormal) {
        m_level = LevelNormal;
        stopHardwareAlerts();
        emit alarmLevelChanged(static_cast<int>(m_level), m_currentTemp, QString::fromUtf8("已复位"));
    }
    onSampleTick();
}

void ThermalMonitor::setSimulationMode(bool enable, float simTempC)
{
    m_simMode = enable;
    if (enable) {
        m_simTemp = simTempC;
    }
    m_muted = false;
    onSampleTick();
}

void ThermalMonitor::setSimulatedTemp(float tempC)
{
    m_simMode = true;
    m_simTemp = tempC;
    onSampleTick();
}

void ThermalMonitor::onSampleTick()
{
    if (m_simMode) {
        m_currentTemp = m_simTemp;
        m_hwValid = false;
    } else {
        EnvData env = HalHardware::instance().readAht20();
        m_currentTemp = env.temperatureC;
        m_currentHum = env.humidityPct;
        m_hwValid = env.hardwareValid;
    }

    // 更新最近 60 点滑动窗口（500ms 间隔 -> 6 个点 = 3 秒）
    m_history.append(m_currentTemp);
    if (m_history.size() > 60) {
        m_history.remove(0);
    }

    if (m_history.size() >= 7) {
        m_riseRate3s = m_currentTemp - m_history.at(m_history.size() - 7);
    } else {
        m_riseRate3s = 0.0f;
    }

    evaluateAlarm(m_currentTemp, m_riseRate3s);
    emit readingUpdated(m_currentTemp, m_currentHum, m_riseRate3s, m_hwValid, static_cast<int>(m_level));
}

void ThermalMonitor::evaluateAlarm(float tempC, float rise3s)
{
    AlarmLevel nextLevel = LevelNormal;
    QString reason = QString::fromUtf8("车内温度正常");

    // 起火判定：超过起火温度阈值，或在温度 > 35°C 时 3 秒内剧烈温升（明火特征）
    if (tempC >= m_fireThreshold) {
        nextLevel = LevelFire;
        reason = QString::fromUtf8("起火/极高温警报：温度达 %1°C（≥%2°C）")
                     .arg(tempC, 0, 'f', 1)
                     .arg(m_fireThreshold, 0, 'f', 0);
    } else if (tempC >= 35.0f && rise3s >= m_rapidRiseThreshold) {
        nextLevel = LevelFire;
        reason = QString::fromUtf8("疑似火情警报：3秒骤升 +%1°C")
                     .arg(rise3s, 0, 'f', 1);
    } else if (tempC >= m_highThreshold) {
        nextLevel = LevelHighTemp;
        reason = QString::fromUtf8("车内高温预警：温度达 %1°C（≥%2°C）")
                     .arg(tempC, 0, 'f', 1)
                     .arg(m_highThreshold, 0, 'f', 0);
    }

    if (nextLevel != m_level) {
        AlarmLevel prev = m_level;
        m_level = nextLevel;
        m_alarmReason = reason;
        m_alertStep = 0;

        if (m_level == LevelNormal) {
            m_muted = false;
            stopHardwareAlerts();
        } else {
            // 升级到更严重报警时自动取消静音，并拉高背光提醒驾驶员
            if (m_level > prev) {
                m_muted = false;
                if (m_level == LevelFire) {
                    HalHardware::instance().setBacklight(HalHardware::instance().maxBacklight());
                }
            }
            m_alertTimer->start(m_level == LevelFire ? 200 : 300);
            onAlertPatternTick();
        }
        emit alarmLevelChanged(static_cast<int>(m_level), tempC, reason);
    }
}

void ThermalMonitor::onAlertPatternTick()
{
    m_alertStep++;
    HalHardware &hal = HalHardware::instance();

    if (m_level == LevelFire) {
        // 起火紧急报警：LED1(红) 与 LED3(黄) 200ms 交替急促爆闪 + 蜂鸣器双音警笛
        bool phase = (m_alertStep % 2) == 0;
        hal.setLed(1, phase);
        hal.setLed(3, !phase);
        if (!m_muted) {
            hal.setBuzzer(true, phase ? 2900 : 2100);
        } else {
            hal.setBuzzer(false);
        }
    } else if (m_level == LevelHighTemp) {
        // 高温预警：LED3(黄) 慢闪 + 每 1.5s 蜂鸣器短鸣 300ms
        bool ledOn = (m_alertStep % 2) == 0;
        bool beepOn = (m_alertStep % 5) == 0;
        hal.setLed(1, false);
        hal.setLed(3, ledOn);
        if (!m_muted && beepOn) {
            hal.setBuzzer(true, 1800);
        } else {
            hal.setBuzzer(false);
        }
    } else {
        stopHardwareAlerts();
    }
}

void ThermalMonitor::stopHardwareAlerts()
{
    m_alertTimer->stop();
    HalHardware &hal = HalHardware::instance();
    hal.setBuzzer(false);
    hal.setLed(1, false);
    hal.setLed(3, false);
}
