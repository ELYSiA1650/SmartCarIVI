#ifndef RADAR_SECURITY_WIDGET_H
#define RADAR_SECURITY_WIDGET_H

#include "car_module.h"
#include "kalman_filter.h"
#include "pir_fasync_client.h"

#include <QTimer>
#include <QVector>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QListWidget>

class RadarCurveCanvas : public QWidget
{
    Q_OBJECT
public:
    explicit RadarCurveCanvas(QWidget *parent = 0);
    void setData(const QVector<float> &rawPts, const QVector<float> &kfPts, float curDistCm);

protected:
    void paintEvent(QPaintEvent *event);

private:
    QVector<float> m_raw;
    QVector<float> m_kf;
    float m_curDist;
};

class RadarSecurityWidget : public CarModuleWidget
{
    Q_OBJECT
public:
    explicit RadarSecurityWidget(QWidget *parent = 0);
    ~RadarSecurityWidget();

    QString moduleId() const { return "security_radar"; }
    QString moduleTitle() const { return QString::fromUtf8("测距安防"); }
    QString moduleSubtitle() const { return QString::fromUtf8("超声波卡尔曼+红外监控"); }

signals:
    void filteredDistanceUpdated(float distCm, bool valid);
    void pirAlertTriggered(bool humanDetected, const QString &summary);

private slots:
    void onRadarTick();
    void onBeepTick();
    void onPirEventReceived(bool humanDetected, unsigned int count, bool fromHardware);
    void onToggleRadarSim(bool checked);
    void onSimDistChanged(int cm);
    void onToggleRadarBeep(bool checked);
    void onToggleSentryArmed(bool checked);
    void onSimulateHumanEnter();
    void onSimulateHumanLeave();

private:
    void setupUi();
    bool readHcsr04Hardware(float &outDistCm);

    int m_hcsr04Fd;
    KalmanFilter1D m_kf;
    PirFasyncClient *m_pirClient;

    RadarCurveCanvas *m_canvas;
    QLabel *m_distBigLabel;
    QLabel *m_errStatLabel;
    QSlider *m_simDistSlider;
    QPushButton *m_btnRadarSim;
    QPushButton *m_btnBeep;

    QPushButton *m_btnSentry;
    QLabel *m_pirStateLabel;
    QListWidget *m_logList;

    QTimer *m_radarTimer;
    QTimer *m_beepTimer;

    QVector<float> m_rawHist;
    QVector<float> m_kfHist;
    double m_rawErrAccum;
    double m_kfErrAccum;
    int m_errSamples;

    bool m_radarSimMode;
    float m_simTrueDistCm;
    float m_lastKfDistCm;
    bool m_radarBeepOn;
    bool m_sentryArmed;
    unsigned int m_simPirCount;
    int m_beepPhase;
};

#endif // RADAR_SECURITY_WIDGET_H
