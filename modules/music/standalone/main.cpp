#include <QApplication>
#include "car_theme.h"
#include "music_widget.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    CarTheme::applyCarTheme(app);

    MusicWidget w;
    w.setWindowTitle(QString::fromUtf8("ELF1 车载音乐模块（独立测试）"));
    w.resize(800, 480);
    w.show();
    return app.exec();
}
