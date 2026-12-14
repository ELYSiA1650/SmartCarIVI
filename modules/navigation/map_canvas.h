#ifndef MAP_CANVAS_H
#define MAP_CANVAS_H

#include <QWidget>
#include <QVector>
#include <QPointF>
#include <QString>

struct NavRoute {
    QString name;
    QString destination;
    double totalKm;
    QVector<QPointF> waypoints;
    QVector<QString> turnHints;
};

class MapCanvas : public QWidget
{
    Q_OBJECT
public:
    explicit MapCanvas(QWidget *parent = 0);

    void setRoute(const NavRoute &route);
    void setCarState(const QPointF &pos, double headingDeg, int currentSegIndex);
    void setZoom(double z);
    double zoom() const { return m_zoom; }
    void centerOnCar();
    void setNightMode(bool night);
    bool isNightMode() const { return m_nightMode; }

protected:
    void paintEvent(QPaintEvent *event);
    void mousePressEvent(QMouseEvent *event);
    void mouseMoveEvent(QMouseEvent *event);
    void mouseReleaseEvent(QMouseEvent *event);

private:
    QPointF worldToScreen(const QPointF &wpt) const;

    NavRoute m_route;
    QPointF m_carPos;
    double m_carHeading;
    int m_currentSeg;
    double m_zoom;
    QPointF m_panOffset;
    bool m_followCar;
    bool m_nightMode;
    bool m_dragging;
    QPoint m_lastMouse;
};

#endif // MAP_CANVAS_H
