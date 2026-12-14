#ifndef VEHICLE_WIDGET_H
#define VEHICLE_WIDGET_H

#include "car_module.h"
#include "speedometer_widget.h"
#include <QTimer>
#include <QLabel>
#include <QPushButton>
#include <QSlider>

class VehicleWidget : public CarModuleWidget
{
    Q_OBJECT
public:
    explicit VehicleWidget(QWidget *parent = 0);
    ~VehicleWidget();

    QString moduleId() const { return "vehicle"; }
    QString moduleTitle() const { return QString::fromUtf8("车控"); }
    QString moduleSubtitle() const { return QString::fromUtf8("仪表与ELF1硬件联动"); }

signals:
    void envUpdated(float tempC, float humPct, bool hwValid);

private slots:
    void onSensorTick();
    void onHazardTick();
    void onSpeedSliderChanged(int val);
    void onSelectGearP();
    void onSelectGearR();
    void onSelectGearN();
    void onSelectGearD();

    void onToggleLowBeam(bool checked);
    void onToggleBrakeLight(bool checked);
    void onToggleHazard(bool checked);
    void onToggleBuzzer(bool checked);
    void onBacklightChanged(int level);
    void onDayMode();
    void onNightMode();
    void onAcTempDown();
    void onAcTempUp();
    void onToggleAc(bool checked);

private:
    void setupUi();
    void updateAcLabel();

    SpeedometerWidget *m_gauge;
    QSlider *m_speedSlider;
    QPushButton *m_btnGearP;
    QPushButton *m_btnGearR;
    QPushButton *m_btnGearN;
    QPushButton *m_btnGearD;

    QPushButton *m_btnLowBeam;
    QPushButton *m_btnBrakeLight;
    QPushButton *m_btnHazard;
    QPushButton *m_btnBuzzer;
    QPushButton *m_btnAc;

    QSlider *m_blSlider;
    QLabel *m_blLabel;
    QLabel *m_envLabel;
    QLabel *m_cpuLabel;
    QLabel *m_acLabel;

    QTimer *m_sensorTimer;
    QTimer *m_hazardTimer;
    bool m_hazardOn;
    bool m_hazardBlinkState;
    int m_acTemp;
    bool m_acOn;
};

#endif // VEHICLE_WIDGET_H
