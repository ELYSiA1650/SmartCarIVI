#ifndef SPEEDOMETER_WIDGET_H
#define SPEEDOMETER_WIDGET_H

#include <QWidget>
#include <QString>

class SpeedometerWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SpeedometerWidget(QWidget *parent = 0);

    void setSpeedKmh(int kmh);
    void setGear(const QString &gear);
    void setBatteryPct(int pct);

protected:
    void paintEvent(QPaintEvent *event);

private:
    int m_speed;
    QString m_gear;
    int m_battery;
};

#endif // SPEEDOMETER_WIDGET_H
