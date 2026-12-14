#include <QApplication>
#include "car_theme.h"
#include "navigation_widget.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    CarTheme::applyCarTheme(app);

    NavigationWidget w;
    w.setWindowTitle(QString::fromUtf8("ELF1 车载导航模块（独立测试）"));
    w.resize(800, 480);
    w.show();
    return app.exec();
}
