#include <QApplication>
#include "car_theme.h"
#include "vehicle_widget.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    CarTheme::applyCarTheme(app);

    VehicleWidget w;
    w.setWindowTitle(QString::fromUtf8("ELF1 车控与仪表模块（独立测试）"));
    w.resize(800, 480);
    w.show();
    return app.exec();
}
