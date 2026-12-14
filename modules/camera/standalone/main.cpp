#include <QApplication>
#include "car_theme.h"
#include "camera_widget.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    CarTheme::applyCarTheme(app);

    CameraWidget w;
    w.setWindowTitle(QString::fromUtf8("ELF1 USB摄像头/倒车影像模块（独立测试）"));
    w.resize(800, 480);
    w.show();
    return app.exec();
}
