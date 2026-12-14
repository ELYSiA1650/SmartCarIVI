#ifndef CAR_THEME_H
#define CAR_THEME_H

#include <QApplication>
#include <QString>

namespace CarTheme {

// 初始化车载深色主题 + 加载中文字体（解决 ELF1 默认镜像缺少中文字体导致方块乱码问题）
void applyCarTheme(QApplication &app);

// 返回全局车载暗色 QSS 样式表
QString darkStyleSheet();

} // namespace CarTheme

#endif // CAR_THEME_H
