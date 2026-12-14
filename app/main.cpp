#include <QApplication>
#include "car_theme.h"
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    CarTheme::applyCarTheme(app);

    MainWindow w;
    // 无边框贴合 800x480 车载中控屏显示（顶部栏自带「退出」按钮方便返回桌面）
    w.setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    w.move(0, 0);
    w.show();
    return app.exec();
}
