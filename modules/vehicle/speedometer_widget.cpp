#include "speedometer_widget.h"

#include <QPainter>
#include <QConicalGradient>
#include <QtMath>

SpeedometerWidget::SpeedometerWidget(QWidget *parent)
    : QWidget(parent)
    , m_speed(0)
    , m_gear("P")
    , m_battery(86)
{
    setMinimumSize(210, 200);
}

void SpeedometerWidget::setSpeedKmh(int kmh)
{
    if (kmh < 0) kmh = 0;
    if (kmh > 180) kmh = 180;
    m_speed = kmh;
    update();
}

void SpeedometerWidget::setGear(const QString &gear)
{
    m_gear = gear;
    update();
}

void SpeedometerWidget::setBatteryPct(int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    m_battery = pct;
    update();
}

void SpeedometerWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    int side = qMin(width(), height());
    QPointF center(width() / 2.0, height() / 2.0 + 6);
    double r = side * 0.42;

    // 外底环
    QRectF arcRect(center.x() - r, center.y() - r, r * 2, r * 2);
    p.setPen(QPen(QColor("#1E314E"), 14, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(arcRect, 225 * 16, -270 * 16);

    // 速度进度弧（0..180 km/h 映射 0..270 度）
    double sweepDeg = -270.0 * (m_speed / 180.0);
    QColor speedColor = (m_speed > 120) ? QColor("#EF4444") : ((m_speed > 80) ? QColor("#F59E0B") : QColor("#22D3EE"));
    p.setPen(QPen(speedColor, 14, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(arcRect, 225 * 16, static_cast<int>(sweepDeg * 16));

    // 刻度点
    for (int i = 0; i <= 9; ++i) {
        double deg = 225.0 - i * 30.0;
        double rad = qDegreesToRadians(deg);
        QPointF p1(center.x() + (r - 16) * qCos(rad), center.y() - (r - 16) * qSin(rad));
        QPointF p2(center.x() + (r - 24) * qCos(rad), center.y() - (r - 24) * qSin(rad));
        p.setPen(QPen(QColor("#64748B"), 2));
        p.drawLine(p1, p2);
    }

    // 中心数字车速
    QFont fNum = font();
    fNum.setPointSize(28);
    fNum.setBold(true);
    p.setFont(fNum);
    p.setPen(QColor("#FFFFFF"));
    p.drawText(QRectF(center.x() - 70, center.y() - 36, 140, 44), Qt::AlignCenter, QString::number(m_speed));

    QFont fUnit = font();
    fUnit.setPointSize(10);
    p.setFont(fUnit);
    p.setPen(QColor("#94A3B8"));
    p.drawText(QRectF(center.x() - 50, center.y() + 8, 100, 20), Qt::AlignCenter, "km/h");

    // 挡位徽章
    QColor gearBg = (m_gear == "R") ? QColor("#DC2626") : ((m_gear == "D") ? QColor("#1877F2") : QColor("#334155"));
    p.setPen(Qt::NoPen);
    p.setBrush(gearBg);
    p.drawRoundedRect(QRectF(center.x() - 22, center.y() + r * 0.45, 44, 24), 6, 6);
    QFont fGear = font();
    fGear.setPointSize(11);
    fGear.setBold(true);
    p.setFont(fGear);
    p.setPen(Qt::white);
    p.drawText(QRectF(center.x() - 22, center.y() + r * 0.45, 44, 24), Qt::AlignCenter, m_gear);

    // 底部电量与续航
    QFont fBat = font();
    fBat.setPointSize(9);
    p.setFont(fBat);
    p.setPen(QColor("#34D399"));
    p.drawText(QRectF(0, height() - 22, width(), 20), Qt::AlignCenter,
               QString::fromUtf8("电量 %1% | 续航 %2 km").arg(m_battery).arg(m_battery * 4));
}
