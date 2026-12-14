#include <QApplication>
#include "car_theme.h"
#include "radar_security_widget.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    CarTheme::applyCarTheme(app);

    RadarSecurityWidget w;
    w.setWindowTitle(QString::fromUtf8("ELF1 超声波测距(卡尔曼滤波)与红外安防(SIGIO)独立测试"));
    w.resize(800, 480);
    w.show();
    return app.exec();
}
