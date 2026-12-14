#ifndef HOME_WIDGET_H
#define HOME_WIDGET_H

#include <QWidget>
#include <QLabel>
#include <QTimer>

class HomeWidget : public QWidget
{
    Q_OBJECT
public:
    explicit HomeWidget(QWidget *parent = 0);

public slots:
    void updateEnv(float tempC, float humPct, bool hwValid);
    void updateMusicSummary(const QString &track, bool playing);

signals:
    void openModuleRequested(const QString &moduleId);

private slots:
    void onClockTick();
    void onCardMusic();
    void onCardNav();
    void onCardVideo();
    void onCardVehicle();

private:
    void setupUi();

    QLabel *m_bigTimeLabel;
    QLabel *m_dateLabel;
    QLabel *m_envSummaryLabel;
    QLabel *m_musicSummaryLabel;
    QTimer *m_clockTimer;
};

#endif // HOME_WIDGET_H
