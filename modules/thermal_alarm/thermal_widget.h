#ifndef THERMAL_WIDGET_H
#define THERMAL_WIDGET_H

#include "car_module.h"
#include "thermal_monitor.h"

#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QSlider>

class TempTrendCanvas : public QWidget
{
    Q_OBJECT
public:
    explicit TempTrendCanvas(QWidget *parent = 0);

    void updateData(const QVector<float> &history, float curTemp, float highTh, float fireTh, int level);

protected:
    void paintEvent(QPaintEvent *event);

private:
    QVector<float> m_history;
    float m_curTemp;
    float m_highTh;
    float m_fireTh;
    int m_level;
};

class ThermalWidget : public CarModuleWidget
{
    Q_OBJECT
public:
    explicit ThermalWidget(QWidget *parent = 0);
    ~ThermalWidget();

    QString moduleId() const { return "thermal_alarm"; }
    QString moduleTitle() const { return QString::fromUtf8("温控报警"); }
    QString moduleSubtitle() const { return QString::fromUtf8("车内高温/起火监测"); }

    ThermalMonitor *monitor() const { return m_monitor; }

signals:
    void globalAlarmChanged(int level, float tempC, const QString &reason);
    void envReadingUpdated(float tempC, float humPct, bool hwValid);

private slots:
    void onReadingUpdated(float tempC, float humPct, float rise3s, bool hwValid, int level);
    void onAlarmLevelChanged(int newLevel, float tempC, const QString &reason);

    void onHighDown();
    void onHighUp();
    void onFireDown();
    void onFireUp();
    void onToggleMute(bool checked);
    void onResetAlarm();

    void onToggleSimMode(bool checked);
    void onSimSliderChanged(int val);
    void onPresetNormal();
    void onPresetHighTemp();
    void onPresetFire();

private:
    void setupUi();
    void refreshThresholdLabels();

    ThermalMonitor *m_monitor;
    TempTrendCanvas *m_canvas;

    QFrame *m_bannerFrame;
    QLabel *m_bannerLabel;
    QLabel *m_bigTempLabel;
    QLabel *m_detailLabel;
    QLabel *m_highThLabel;
    QLabel *m_fireThLabel;

    QPushButton *m_btnMute;
    QPushButton *m_btnSimMode;
    QSlider *m_simSlider;
    QLabel *m_simValLabel;
};

#endif // THERMAL_WIDGET_H
