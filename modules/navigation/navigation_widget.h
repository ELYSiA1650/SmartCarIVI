#ifndef NAVIGATION_WIDGET_H
#define NAVIGATION_WIDGET_H

#include "car_module.h"
#include "map_canvas.h"
#include <QTimer>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QVector>

class NavigationWidget : public CarModuleWidget
{
    Q_OBJECT
public:
    explicit NavigationWidget(QWidget *parent = 0);
    ~NavigationWidget();

    QString moduleId() const { return "navigation"; }
    QString moduleTitle() const { return QString::fromUtf8("导航"); }
    QString moduleSubtitle() const { return QString::fromUtf8("离线矢量电子地图"); }

    // 预留给未来外接 GPS/北斗串口模块的定位注入接口
    void updateGpsPosition(double lat, double lon, double speedKmh, double headingDeg);

public slots:
    void toggleNavigation();
    void resetRoute();

private slots:
    void onRouteChanged(int index);
    void onSimTick();
    void onZoomIn();
    void onZoomOut();
    void onCenterCar();
    void onToggleDayNight();

private:
    void initRoutes();
    void setupUi();
    void updateGuidanceBanner();

    MapCanvas *m_map;
    QComboBox *m_routeBox;
    QLabel *m_turnLabel;
    QLabel *m_etaLabel;
    QLabel *m_gpsStatusLabel;
    QPushButton *m_btnStart;
    QPushButton *m_btnTheme;

    QVector<NavRoute> m_routes;
    int m_activeRoute;
    bool m_navigating;
    int m_segIdx;
    double m_segT;
    QTimer *m_simTimer;
};

#endif // NAVIGATION_WIDGET_H
