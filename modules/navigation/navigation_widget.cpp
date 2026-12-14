#include "navigation_widget.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QtMath>

NavigationWidget::NavigationWidget(QWidget *parent)
    : CarModuleWidget(parent)
    , m_activeRoute(0)
    , m_navigating(false)
    , m_segIdx(0)
    , m_segT(0.0)
{
    initRoutes();
    setupUi();

    m_simTimer = new QTimer(this);
    connect(m_simTimer, SIGNAL(timeout()), this, SLOT(onSimTick()));

    onRouteChanged(0);
}

NavigationWidget::~NavigationWidget()
{
    m_simTimer->stop();
}

void NavigationWidget::initRoutes()
{
    NavRoute r1;
    r1.name = QString::fromUtf8("科技园 → 市中心广场 (8.4 km)");
    r1.destination = QString::fromUtf8("市中心广场");
    r1.totalKm = 8.4;
    r1.waypoints << QPointF(80, 320) << QPointF(240, 320) << QPointF(240, 240)
                 << QPointF(480, 240) << QPointF(480, 80);
    r1.turnHints << QString::fromUtf8("沿科创路直行，前方左转进入中央大道")
                 << QString::fromUtf8("沿中央大道北行，前方右转进入滨海主干道")
                 << QString::fromUtf8("沿滨海主干道东行 2.8 km，准备左转")
                 << QString::fromUtf8("沿广场东路直行，目的地在前方右侧");
    m_routes.append(r1);

    NavRoute r2;
    r2.name = QString::fromUtf8("科技园 → 高铁东站 (12.6 km)");
    r2.destination = QString::fromUtf8("高铁东站");
    r2.totalKm = 12.6;
    r2.waypoints << QPointF(80, 320) << QPointF(80, 240) << QPointF(560, 240);
    r2.turnHints << QString::fromUtf8("向北行驶 1.2 km，前方右转进入滨海主干道")
                 << QString::fromUtf8("沿滨海主干道一路直行 11.4 km 到达高铁东站");
    m_routes.append(r2);

    NavRoute r3;
    r3.name = QString::fromUtf8("科技园 → 滨海国际机场 (24.0 km)");
    r3.destination = QString::fromUtf8("滨海国际机场");
    r3.totalKm = 24.0;
    r3.waypoints << QPointF(80, 320) << QPointF(240, 320) << QPointF(240, 80)
                 << QPointF(480, 80) << QPointF(480, 360) << QPointF(560, 360);
    r3.turnHints << QString::fromUtf8("向东行驶进入中央大道")
                 << QString::fromUtf8("沿中央大道向北行驶，前方右转上机场快速路")
                 << QString::fromUtf8("沿机场快速路东行，前方右转进入空港南路")
                 << QString::fromUtf8("沿空港南路直行，前方左转进入航站楼高架")
                 << QString::fromUtf8("前方即将到达滨海国际机场 T2 航站楼");
    m_routes.append(r3);
}

void NavigationWidget::setupUi()
{
    QVBoxLayout *rootLay = new QVBoxLayout(this);
    rootLay->setContentsMargins(10, 8, 10, 8);
    rootLay->setSpacing(8);

    // 顶部转向指令横幅
    QFrame *banner = new QFrame(this);
    banner->setObjectName("CardFrame");
    banner->setStyleSheet("QFrame#CardFrame { background-color: #10325E; border: 1px solid #2B6CB0; border-radius: 10px; }");
    QHBoxLayout *bannerLay = new QHBoxLayout(banner);
    bannerLay->setContentsMargins(12, 8, 12, 8);

    QVBoxLayout *txtLay = new QVBoxLayout();
    txtLay->setSpacing(2);
    m_turnLabel = new QLabel(QString::fromUtf8("请选择路线并点击「开始模拟导航」"), banner);
    m_turnLabel->setStyleSheet("font-size: 15px; font-weight: bold; color: #FFFFFF; background: transparent;");
    m_etaLabel = new QLabel(QString::fromUtf8("剩余 -- km | 预计 -- 分钟 | 限速 60 km/h"), banner);
    m_etaLabel->setStyleSheet("font-size: 12px; color: #93C5FD; background: transparent;");
    txtLay->addWidget(m_turnLabel);
    txtLay->addWidget(m_etaLabel);

    m_gpsStatusLabel = new QLabel(QString::fromUtf8("GPS: 模拟模式"), banner);
    m_gpsStatusLabel->setStyleSheet("font-size: 11px; color: #38BDF8; background: #0B203E; padding: 4px 8px; border-radius: 6px;");

    bannerLay->addLayout(txtLay, 1);
    bannerLay->addWidget(m_gpsStatusLabel);

    // 中间地图区域 + 右侧悬浮工具列
    QHBoxLayout *midLay = new QHBoxLayout();
    midLay->setSpacing(8);

    QFrame *mapFrame = new QFrame(this);
    mapFrame->setObjectName("CardFrame");
    QVBoxLayout *mfLay = new QVBoxLayout(mapFrame);
    mfLay->setContentsMargins(4, 4, 4, 4);
    m_map = new MapCanvas(mapFrame);
    mfLay->addWidget(m_map);

    QVBoxLayout *toolLay = new QVBoxLayout();
    toolLay->setSpacing(6);
    QPushButton *btnZoomIn = new QPushButton(QString::fromUtf8("放大 +"), this);
    QPushButton *btnZoomOut = new QPushButton(QString::fromUtf8("缩小 -"), this);
    QPushButton *btnCenter = new QPushButton(QString::fromUtf8("居中"), this);
    m_btnTheme = new QPushButton(QString::fromUtf8("日间图"), this);
    QPushButton *btnReset = new QPushButton(QString::fromUtf8("复位"), this);

    btnZoomIn->setFixedSize(76, 42);
    btnZoomOut->setFixedSize(76, 42);
    btnCenter->setFixedSize(76, 42);
    m_btnTheme->setFixedSize(76, 42);
    btnReset->setFixedSize(76, 42);

    connect(btnZoomIn, SIGNAL(clicked()), this, SLOT(onZoomIn()));
    connect(btnZoomOut, SIGNAL(clicked()), this, SLOT(onZoomOut()));
    connect(btnCenter, SIGNAL(clicked()), this, SLOT(onCenterCar()));
    connect(m_btnTheme, SIGNAL(clicked()), this, SLOT(onToggleDayNight()));
    connect(btnReset, SIGNAL(clicked()), this, SLOT(resetRoute()));

    toolLay->addWidget(btnZoomIn);
    toolLay->addWidget(btnZoomOut);
    toolLay->addWidget(btnCenter);
    toolLay->addWidget(m_btnTheme);
    toolLay->addWidget(btnReset);
    toolLay->addStretch();

    midLay->addWidget(mapFrame, 1);
    midLay->addLayout(toolLay);

    // 底部路线选择与导航启停栏
    QHBoxLayout *botLay = new QHBoxLayout();
    botLay->setSpacing(8);
    m_routeBox = new QComboBox(this);
    m_routeBox->setMinimumHeight(40);
    m_routeBox->setStyleSheet("QComboBox { background-color: #162235; border: 1px solid #2E4870; border-radius: 8px; padding: 4px 10px; color: #FFFFFF; font-size: 13px; }");
    for (int i = 0; i < m_routes.size(); ++i) {
        m_routeBox->addItem(m_routes.at(i).name);
    }
    connect(m_routeBox, SIGNAL(currentIndexChanged(int)), this, SLOT(onRouteChanged(int)));

    m_btnStart = new QPushButton(QString::fromUtf8("开始模拟导航"), this);
    m_btnStart->setObjectName("PrimaryBtn");
    m_btnStart->setMinimumSize(140, 40);
    connect(m_btnStart, SIGNAL(clicked()), this, SLOT(toggleNavigation()));

    botLay->addWidget(m_routeBox, 1);
    botLay->addWidget(m_btnStart);

    rootLay->addWidget(banner);
    rootLay->addLayout(midLay, 1);
    rootLay->addLayout(botLay);
}

void NavigationWidget::onRouteChanged(int index)
{
    if (index < 0 || index >= m_routes.size()) return;
    m_activeRoute = index;
    resetRoute();
}

void NavigationWidget::resetRoute()
{
    m_simTimer->stop();
    m_navigating = false;
    m_segIdx = 0;
    m_segT = 0.0;
    m_btnStart->setText(QString::fromUtf8("开始模拟导航"));
    m_map->setRoute(m_routes.at(m_activeRoute));
    updateGuidanceBanner();
}

void NavigationWidget::toggleNavigation()
{
    if (m_navigating) {
        m_simTimer->stop();
        m_navigating = false;
        m_btnStart->setText(QString::fromUtf8("继续导航"));
    } else {
        const NavRoute &r = m_routes.at(m_activeRoute);
        if (m_segIdx >= r.waypoints.size() - 1) {
            m_segIdx = 0;
            m_segT = 0.0;
        }
        m_navigating = true;
        m_btnStart->setText(QString::fromUtf8("暂停导航"));
        m_simTimer->start(60);
    }
}

void NavigationWidget::onSimTick()
{
    const NavRoute &r = m_routes.at(m_activeRoute);
    if (r.waypoints.size() < 2) return;

    m_segT += 0.015;
    if (m_segT >= 1.0) {
        m_segT = 0.0;
        m_segIdx++;
        if (m_segIdx >= r.waypoints.size() - 1) {
            m_simTimer->stop();
            m_navigating = false;
            m_btnStart->setText(QString::fromUtf8("重新导航"));
            m_map->setCarState(r.waypoints.last(), 0.0, m_segIdx);
            m_turnLabel->setText(QString::fromUtf8("已到达目的地：%1").arg(r.destination));
            m_etaLabel->setText(QString::fromUtf8("本次行程 %1 km 已完成").arg(r.totalKm, 0, 'f', 1));
            return;
        }
    }

    QPointF p1 = r.waypoints.at(m_segIdx);
    QPointF p2 = r.waypoints.at(m_segIdx + 1);
    QPointF cur = p1 + (p2 - p1) * m_segT;
    double dx = p2.x() - p1.x();
    double dy = p2.y() - p1.y();
    double headingDeg = qRadiansToDegrees(qAtan2(dy, dx)) + 90.0;

    m_map->setCarState(cur, headingDeg, m_segIdx);
    updateGuidanceBanner();
}

void NavigationWidget::updateGuidanceBanner()
{
    const NavRoute &r = m_routes.at(m_activeRoute);
    int segCount = qMax(1, r.waypoints.size() - 1);
    double progress = (m_segIdx + m_segT) / static_cast<double>(segCount);
    if (progress > 1.0) progress = 1.0;

    double remKm = r.totalKm * (1.0 - progress);
    int etaMin = qMax(1, static_cast<int>(remKm * 1.4));
    QString hint = (m_segIdx < r.turnHints.size()) ? r.turnHints.at(m_segIdx) : r.destination;

    m_turnLabel->setText(hint);
    m_etaLabel->setText(QString::fromUtf8("目的地：%1 | 剩余 %2 km | 预计 %3 分钟")
                            .arg(r.destination)
                            .arg(remKm, 0, 'f', 1)
                            .arg(etaMin));
}

void NavigationWidget::updateGpsPosition(double lat, double lon, double speedKmh, double headingDeg)
{
    // 预留给未来接入真 GPS 串口模块：将经纬度映射到画布坐标并更新车标
    m_gpsStatusLabel->setText(QString::fromUtf8("GPS: %1,%2 (%3km/h)")
                                  .arg(lat, 0, 'f', 4)
                                  .arg(lon, 0, 'f', 4)
                                  .arg(static_cast<int>(speedKmh)));
    QPointF mapped(300.0 + (lon - 116.4) * 5000.0, 220.0 - (lat - 39.9) * 5000.0);
    m_map->setCarState(mapped, headingDeg, 0);
}

void NavigationWidget::onZoomIn() { m_map->setZoom(m_map->zoom() + 0.25); }
void NavigationWidget::onZoomOut() { m_map->setZoom(m_map->zoom() - 0.25); }
void NavigationWidget::onCenterCar() { m_map->centerOnCar(); }

void NavigationWidget::onToggleDayNight()
{
    bool nextNight = !m_map->isNightMode();
    m_map->setNightMode(nextNight);
    m_btnTheme->setText(nextNight ? QString::fromUtf8("日间图") : QString::fromUtf8("夜间图"));
}
