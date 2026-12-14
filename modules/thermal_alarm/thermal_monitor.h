#ifndef THERMAL_MONITOR_H
#define THERMAL_MONITOR_H

#include <QObject>
#include <QTimer>
#include <QVector>

/**
 * @brief 车内高温与火情自动监测核心状态机
 *        持续采集 ELF 1 板载 AHT20 传感器温度，同时支持滑动窗口温升速率检测（火情骤升）
 *        和手动模拟测试；触发预警/火警时自动联动 LED1(红)/LED3(黄)/PWM蜂鸣器/LCD背光。
 */
class ThermalMonitor : public QObject
{
    Q_OBJECT
public:
    enum AlarmLevel {
        LevelNormal = 0,     // 温度正常
        LevelHighTemp = 1,   // 高温预警
        LevelFire = 2        // 起火 / 极高温紧急报警
    };

    explicit ThermalMonitor(QObject *parent = 0);
    ~ThermalMonitor();

    // 阈值配置
    void setHighTempThreshold(float tempC);
    void setFireTempThreshold(float tempC);
    void setRapidRiseThreshold(float deltaCPer3Sec);

    float highTempThreshold() const { return m_highThreshold; }
    float fireTempThreshold() const { return m_fireThreshold; }
    float rapidRiseThreshold() const { return m_rapidRiseThreshold; }

    // 传感器数据与状态查询
    float currentTemp() const { return m_currentTemp; }
    float currentHumidity() const { return m_currentHum; }
    float riseRate3s() const { return m_riseRate3s; }
    bool isHardwareValid() const { return m_hwValid; }
    AlarmLevel alarmLevel() const { return m_level; }
    bool isMuted() const { return m_muted; }
    bool isSimulating() const { return m_simMode; }
    const QVector<float> &historyTemps() const { return m_history; }

public slots:
    void setMuted(bool muted);
    void resetAlarm();

    // 模拟测试控制（便于无明火环境下演示高温与起火声光报警）
    void setSimulationMode(bool enable, float simTempC = 25.0f);
    void setSimulatedTemp(float tempC);

signals:
    void readingUpdated(float tempC, float humPct, float rise3s, bool hwValid, int level);
    void alarmLevelChanged(int newLevel, float tempC, const QString &reason);

private slots:
    void onSampleTick();
    void onAlertPatternTick();

private:
    void evaluateAlarm(float tempC, float rise3s);
    void stopHardwareAlerts();

    QTimer *m_sampleTimer;
    QTimer *m_alertTimer;

    float m_highThreshold;       // 默认 40.0 °C
    float m_fireThreshold;       // 默认 60.0 °C
    float m_rapidRiseThreshold;  // 默认 3秒内骤升 >= 3.0 °C 触发火情预警

    float m_currentTemp;
    float m_currentHum;
    float m_riseRate3s;
    bool m_hwValid;

    bool m_simMode;
    float m_simTemp;

    AlarmLevel m_level;
    bool m_muted;
    int m_alertStep;
    QString m_alarmReason;

    QVector<float> m_history;    // 保存最近 60 个采样点（每 0.5s 一个点，共 30s 实时波形）
};

#endif // THERMAL_MONITOR_H
