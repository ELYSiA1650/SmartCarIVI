#include "hal_hardware.h"

#include <QFile>
#include <QTextStream>
#include <QProcess>
#include <QDir>
#include <QtMath>

#include <fcntl.h>
#include <unistd.h>

HalHardware &HalHardware::instance()
{
    static HalHardware inst;
    return inst;
}

HalHardware::HalHardware(QObject *parent)
    : QObject(parent)
    , m_buzzerOn(false)
    , m_buzzerExported(false)
    , m_backlightLevel(6)
    , m_maxBacklight(7)
    , m_volumePct(75)
    , m_aht20Fd(-1)
    , m_simTemp(23.6f)
    , m_simHum(48.5f)
{
    for (int i = 0; i < 4; ++i) {
        m_ledState[i] = false;
    }

    QString maxStr = readSysFile("/sys/class/backlight/backlight/max_brightness");
    if (!maxStr.isEmpty()) {
        int v = maxStr.trimmed().toInt();
        if (v > 0) m_maxBacklight = v;
    }
    QString curStr = readSysFile("/sys/class/backlight/backlight/brightness");
    if (!curStr.isEmpty()) {
        int v = curStr.trimmed().toInt();
        if (v >= 0) m_backlightLevel = v;
    }

    // 尝试打开板载 AHT20 节点
    m_aht20Fd = ::open("/dev/aht20", O_RDWR | O_NONBLOCK);
}

HalHardware::~HalHardware()
{
    if (m_buzzerOn) {
        setBuzzer(false);
    }
    if (m_aht20Fd >= 0) {
        ::close(m_aht20Fd);
        m_aht20Fd = -1;
    }
}

bool HalHardware::writeSysFile(const QString &path, const QString &value) const
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    QTextStream out(&f);
    out << value;
    f.close();
    return true;
}

QString HalHardware::readSysFile(const QString &path) const
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    QString content = QString::fromUtf8(f.readAll());
    f.close();
    return content;
}

bool HalHardware::setLed(int ledIndex, bool on)
{
    if (ledIndex < 1 || ledIndex > 3) return false;
    m_ledState[ledIndex] = on;
    QString base = QString("/sys/class/leds/led%1").arg(ledIndex);
    writeSysFile(base + "/trigger", "none");
    return writeSysFile(base + "/brightness", on ? "1" : "0");
}

bool HalHardware::getLed(int ledIndex) const
{
    if (ledIndex < 1 || ledIndex > 3) return false;
    return m_ledState[ledIndex];
}

void HalHardware::ensureBuzzerExported()
{
    if (m_buzzerExported) return;
    if (!QDir("/sys/class/pwm/pwmchip1/pwm0").exists()) {
        writeSysFile("/sys/class/pwm/pwmchip1/export", "0");
    }
    m_buzzerExported = true;
}

bool HalHardware::setBuzzer(bool on, int freqHz)
{
    m_buzzerOn = on;
    ensureBuzzerExported();
    if (freqHz < 200) freqHz = 200;
    if (freqHz > 10000) freqHz = 10000;

    if (on) {
        long periodNs = 1000000000L / freqHz;
        long dutyNs = periodNs / 2;
        writeSysFile("/sys/class/pwm/pwmchip1/pwm0/period", QString::number(periodNs));
        writeSysFile("/sys/class/pwm/pwmchip1/pwm0/duty_cycle", QString::number(dutyNs));
        return writeSysFile("/sys/class/pwm/pwmchip1/pwm0/enable", "1");
    } else {
        return writeSysFile("/sys/class/pwm/pwmchip1/pwm0/enable", "0");
    }
}

int HalHardware::maxBacklight() const
{
    return m_maxBacklight;
}

int HalHardware::getBacklight() const
{
    return m_backlightLevel;
}

bool HalHardware::setBacklight(int level)
{
    if (level < 1) level = 1;
    if (level > m_maxBacklight) level = m_maxBacklight;
    m_backlightLevel = level;
    return writeSysFile("/sys/class/backlight/backlight/brightness", QString::number(level));
}

EnvData HalHardware::readAht20()
{
    EnvData data;
    data.hardwareValid = false;

    if (m_aht20Fd < 0) {
        m_aht20Fd = ::open("/dev/aht20", O_RDWR | O_NONBLOCK);
    }

    if (m_aht20Fd >= 0) {
        unsigned int databuf[2] = {0, 0};
        ssize_t ret = ::read(m_aht20Fd, databuf, sizeof(databuf));
        // ELF1 aht20 驱动返回 0 表示成功（见官方软件教程 3.2.8.2）
        if (ret == 0 || ret == static_cast<ssize_t>(sizeof(databuf))) {
            int c1 = static_cast<int>((static_cast<long long>(databuf[0]) * 1000LL) / 1024LL / 1024LL);
            int t1 = static_cast<int>((static_cast<long long>(databuf[1]) * 2000LL) / 1024LL / 1024LL - 500LL);
            float hum = static_cast<float>(c1) / 10.0f;
            float temp = static_cast<float>(t1) / 10.0f;
            if (temp > -40.0f && temp < 85.0f && hum >= 0.0f && hum <= 100.0f) {
                data.temperatureC = temp;
                data.humidityPct = hum;
                data.hardwareValid = true;
                return data;
            }
        }
    }

    // 降级模拟数据（在无传感器或宿主机测试时平滑波动）
    static int tick = 0;
    ++tick;
    data.temperatureC = m_simTemp + 0.3f * static_cast<float>(qSin(tick * 0.2));
    data.humidityPct = m_simHum + 0.8f * static_cast<float>(qCos(tick * 0.15));
    return data;
}

float HalHardware::readCpuTempC() const
{
    QString str = readSysFile("/sys/class/thermal/thermal_zone0/temp");
    if (!str.isEmpty()) {
        int milliC = str.trimmed().toInt();
        if (milliC > 0) {
            return static_cast<float>(milliC) / 1000.0f;
        }
    }
    return 44.5f;
}

void HalHardware::initAudioMixer()
{
    QProcess::startDetached("amixer", QStringList() << "sset" << "Headphone" << "on");
    setAudioVolume(m_volumePct);
}

void HalHardware::setAudioVolume(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    m_volumePct = percent;
    int pcmVal = (percent * 255) / 100;
    int hpVal = (percent * 63) / 100;
    QProcess::startDetached("amixer", QStringList() << "sset" << "PCM" << QString::number(pcmVal));
    QProcess::startDetached("amixer", QStringList() << "sset" << "Headphone" << QString::number(hpVal));
}
