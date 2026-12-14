#include "map_canvas.h"

#include <QPainter>
#include <QMouseEvent>
#include <QPainterPath>
#include <QtMath>

MapCanvas::MapCanvas(QWidget *parent)
    : QWidget(parent)
    , m_carPos(120, 320)
    , m_carHeading(0.0)
    , m_currentSeg(0)
    , m_zoom(1.0)
    , m_panOffset(0, 0)
    , m_followCar(true)
    , m_nightMode(true)
    , m_dragging(false)
{
    setMinimumSize(320, 220);
}

void MapCanvas::setRoute(const NavRoute &route)
{
    m_route = route;
    if (!route.waypoints.isEmpty()) {
        m_carPos = route.waypoints.first();
    }
    m_currentSeg = 0;
    m_followCar = true;
    m_panOffset = QPointF(0, 0);
    update();
}

void MapCanvas::setCarState(const QPointF &pos, double headingDeg, int currentSegIndex)
{
    m_carPos = pos;
    m_carHeading = headingDeg;
    m_currentSeg = currentSegIndex;
    update();
}

void MapCanvas::setZoom(double z)
{
    if (z < 0.6) z = 0.6;
    if (z > 2.4) z = 2.4;
    m_zoom = z;
    update();
}

void MapCanvas::centerOnCar()
{
    m_followCar = true;
    m_panOffset = QPointF(0, 0);
    update();
}

void MapCanvas::setNightMode(bool night)
{
    m_nightMode = night;
    update();
}

QPointF MapCanvas::worldToScreen(const QPointF &wpt) const
{
    QPointF origin = m_followCar ? m_carPos : QPointF(300, 220);
    QPointF center(width() / 2.0, height() / 2.0);
    return center + (wpt - origin) * m_zoom + m_panOffset;
}

void MapCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_followCar = false;
        m_lastMouse = event->pos();
    }
}

void MapCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging) {
        QPoint delta = event->pos() - m_lastMouse;
        m_lastMouse = event->pos();
        m_panOffset += QPointF(delta.x(), delta.y());
        update();
    }
}

void MapCanvas::mouseReleaseEvent(QMouseEvent *)
{
    m_dragging = false;
}

void MapCanvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    QColor bgColor = m_nightMode ? QColor("#0C1524") : QColor("#EAEFF5");
    QColor parkColor = m_nightMode ? QColor("#112A24") : QColor("#CFEAD6");
    QColor waterColor = m_nightMode ? QColor("#0E2642") : QColor("#A7D3F5");
    QColor minorRoad = m_nightMode ? QColor("#1D2D44") : QColor("#FFFFFF");
    QColor majorRoad = m_nightMode ? QColor("#2B4162") : QColor("#FCD34D");
    QColor textColor = m_nightMode ? QColor("#8DA9CC") : QColor("#334155");

    p.fillRect(rect(), bgColor);

    // 绘制模拟河流
    QPainterPath river;
    river.moveTo(worldToScreen(QPointF(-80, 420)));
    river.cubicTo(worldToScreen(QPointF(160, 380)),
                  worldToScreen(QPointF(380, 460)),
                  worldToScreen(QPointF(720, 280)));
    p.setPen(QPen(waterColor, 34 * m_zoom, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    p.drawPath(river);

    // 绘制模拟绿地/公园块
    p.setPen(Qt::NoPen);
    p.setBrush(parkColor);
    QRectF park1(worldToScreen(QPointF(210, 120)), worldToScreen(QPointF(330, 210)));
    QRectF park2(worldToScreen(QPointF(420, 240)), worldToScreen(QPointF(540, 320)));
    p.drawRoundedRect(park1, 10, 10);
    p.drawRoundedRect(park2, 10, 10);

    // 绘制城市网格次干道
    p.setPen(QPen(minorRoad, qMax(2.0, 5.0 * m_zoom)));
    for (int x = 0; x <= 640; x += 80) {
        p.drawLine(worldToScreen(QPointF(x, -40)), worldToScreen(QPointF(x, 480)));
    }
    for (int y = 0; y <= 440; y += 80) {
        p.drawLine(worldToScreen(QPointF(-60, y)), worldToScreen(QPointF(700, y)));
    }

    // 绘制主干道
    p.setPen(QPen(majorRoad, qMax(4.0, 11.0 * m_zoom), Qt::SolidLine, Qt::RoundCap));
    p.drawLine(worldToScreen(QPointF(-40, 240)), worldToScreen(QPointF(680, 240)));
    p.drawLine(worldToScreen(QPointF(240, -40)), worldToScreen(QPointF(240, 480)));
    p.drawLine(worldToScreen(QPointF(480, -40)), worldToScreen(QPointF(480, 480)));
    p.drawLine(worldToScreen(QPointF(-40, 80)), worldToScreen(QPointF(680, 80)));

    // 绘制地标名称
    p.setPen(textColor);
    QFont labelFont = font();
    labelFont.setPointSize(9);
    p.setFont(labelFont);
    p.drawText(worldToScreen(QPointF(70, 335)), QString::fromUtf8("出发地(科技园)"));
    p.drawText(worldToScreen(QPointF(245, 170)), QString::fromUtf8("中央生态公园"));
    p.drawText(worldToScreen(QPointF(455, 70)), QString::fromUtf8("市中心广场"));
    p.drawText(worldToScreen(QPointF(540, 230)), QString::fromUtf8("高铁东站"));
    p.drawText(worldToScreen(QPointF(510, 365)), QString::fromUtf8("滨海国际机场"));

    // 绘制规划导航路线
    if (m_route.waypoints.size() >= 2) {
        QPainterPath routePath;
        routePath.moveTo(worldToScreen(m_route.waypoints.first()));
        for (int i = 1; i < m_route.waypoints.size(); ++i) {
            routePath.lineTo(worldToScreen(m_route.waypoints.at(i)));
        }
        // 外描边
        p.setPen(QPen(QColor("#0F4C81"), qMax(7.0, 12.0 * m_zoom), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(routePath);
        // 高亮蓝绿导航线
        p.setPen(QPen(QColor("#22D3EE"), qMax(4.0, 7.0 * m_zoom), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(routePath);

        // 起点绿点
        QPointF sPt = worldToScreen(m_route.waypoints.first());
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(QColor("#22C55E"));
        p.drawEllipse(sPt, 7, 7);

        // 终点红点
        QPointF ePt = worldToScreen(m_route.waypoints.last());
        p.setBrush(QColor("#EF4444"));
        p.drawEllipse(ePt, 9, 9);
    }

    // 绘制实时车辆方向箭头
    QPointF carScreen = worldToScreen(m_carPos);
    p.save();
    p.translate(carScreen);
    p.rotate(m_carHeading);

    // 定位光圈
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(56, 189, 248, 60));
    p.drawEllipse(QPointF(0, 0), 19, 19);

    // 车标三角形
    QPolygonF arrow;
    arrow << QPointF(0, -14) << QPointF(10, 11) << QPointF(0, 5) << QPointF(-10, 11);
    p.setPen(QPen(Qt::white, 2));
    p.setBrush(QColor("#2563EB"));
    p.drawPolygon(arrow);
    p.restore();

    // 左下角比例尺与模式提示
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(11, 18, 30, 190));
    p.drawRoundedRect(8, height() - 30, 165, 22, 6, 6);
    p.setPen(QColor("#CBD5E1"));
    p.drawText(16, height() - 15, QString::fromUtf8("离线矢量地图 | 缩放 %1x").arg(m_zoom, 0, 'f', 1));
}
