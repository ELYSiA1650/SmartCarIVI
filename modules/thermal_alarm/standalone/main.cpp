#include <QApplication>
#include "car_theme.h"
#include "thermal_widget.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    CarTheme::applyCarTheme(app);

    ThermalWidget w;
    w.setWindowTitle(QString::fromUtf8("ELF1 车内高温与火情自动报警模块（独立测试）"));
    w.resize(800, 480);
    w.show();
    return app.exec();
}
