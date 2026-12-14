#include <QApplication>
#include "car_theme.h"
#include "video_widget.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    CarTheme::applyCarTheme(app);

    VideoWidget w;
    w.setWindowTitle(QString::fromUtf8("ELF1 车载视频模块（独立测试）"));
    w.resize(800, 480);
    w.show();
    return app.exec();
}
