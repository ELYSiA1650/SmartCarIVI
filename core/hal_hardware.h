#ifndef HAL_HARDWARE_H
#define HAL_HARDWARE_H

#include <QObject>
#include <QString>

struct EnvData {
    float temperatureC;
    float humidityPct;
    bool hardwareValid;
};

/**
 * @brief ELF 1 (i.MX6ULL) 板载硬件抽象层
 *        在 ELF 1 开发板上直接操作 sysfs / /dev/aht20 / amixer；
 *        在无对应节点的宿主机或模拟环境下自动安全降级，保证界面稳定运行。
 */
class HalHardware : public QObject
{
    Q_OBJECT
public:
    static HalHardware &instance();

    // LED1(红) / LED2(绿) / LED3(黄)
    bool setLed(int ledIndex, bool on);
    bool getLed(int ledIndex) const;

    // 蜂鸣器 (/sys/class/pwm/pwmchip1/pwm0)
    bool setBuzzer(bool on, int freqHz = 2000);
    bool isBuzzerOn() const { return m_buzzerOn; }

    // LCD 背光 (/sys/class/backlight/backlight/brightness, 1..max)
    int maxBacklight() const;
    int getBacklight() const;
    bool setBacklight(int level);

    // 车内温湿度 (/dev/aht20)
    EnvData readAht20();

    // CPU 温度 (/sys/class/thermal/thermal_zone0/temp)
    float readCpuTempC() const;

    // 音频硬件音量 (amixer, 0..100%)
    void initAudioMixer();
    void setAudioVolume(int percent);
    int audioVolume() const { return m_volumePct; }

private:
    explicit HalHardware(QObject *parent = 0);
    ~HalHardware();

    bool writeSysFile(const QString &path, const QString &value) const;
    QString readSysFile(const QString &path) const;
    void ensureBuzzerExported();

    bool m_ledState[4];
    bool m_buzzerOn;
    bool m_buzzerExported;
    int m_backlightLevel;
    int m_maxBacklight;
    int m_volumePct;
    int m_aht20Fd;
    float m_simTemp;
    float m_simHum;
};

#endif // HAL_HARDWARE_H
