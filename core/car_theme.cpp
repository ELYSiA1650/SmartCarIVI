#include "car_theme.h"

#include <QFontDatabase>
#include <QFont>
#include <QFile>
#include <QCoreApplication>
#include <QDebug>

namespace CarTheme {

void applyCarTheme(QApplication &app)
{
    // 依次查找随程序发布或系统中存在的中文字体
    QString appDir = QCoreApplication::applicationDirPath();
    QStringList fontCandidates;
    fontCandidates << appDir + "/fonts/DroidSansFallbackFull.ttf"
                   << appDir + "/../fonts/DroidSansFallbackFull.ttf"
                   << "/home/root/SmartCarIVI/fonts/DroidSansFallbackFull.ttf"
                   << "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf"
                   << "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc";

    QString loadedFamily;
    for (int i = 0; i < fontCandidates.size(); ++i) {
        if (QFile::exists(fontCandidates.at(i))) {
            int fontId = QFontDatabase::addApplicationFont(fontCandidates.at(i));
            if (fontId != -1) {
                QStringList families = QFontDatabase::applicationFontFamilies(fontId);
                if (!families.isEmpty()) {
                    loadedFamily = families.first();
                    qDebug() << "[CarTheme] Loaded font:" << loadedFamily << "from" << fontCandidates.at(i);
                    break;
                }
            }
        }
    }

    QFont f = app.font();
    if (!loadedFamily.isEmpty()) {
        f.setFamily(loadedFamily);
    }
    f.setPointSize(11);
    app.setFont(f);
    app.setStyleSheet(darkStyleSheet());
}

QString darkStyleSheet()
{
    return QString::fromUtf8(
        "QWidget {"
        "  background-color: #0E1624;"
        "  color: #E8F0FE;"
        "}"
        "QFrame#CardFrame {"
        "  background-color: #162235;"
        "  border: 1px solid #263A59;"
        "  border-radius: 12px;"
        "}"
        "QFrame#TopBar {"
        "  background-color: #0B121E;"
        "  border-bottom: 1px solid #223452;"
        "}"
        "QFrame#DockBar {"
        "  background-color: #0B121E;"
        "  border-right: 1px solid #223452;"
        "}"
        "QPushButton {"
        "  background-color: #1E2F4A;"
        "  color: #E8F0FE;"
        "  border: 1px solid #2E4870;"
        "  border-radius: 8px;"
        "  padding: 6px 12px;"
        "  font-size: 13px;"
        "}"
        "QPushButton:hover {"
        "  background-color: #274066;"
        "}"
        "QPushButton:pressed {"
        "  background-color: #16253C;"
        "}"
        "QPushButton:checked {"
        "  background-color: #1877F2;"
        "  border-color: #4EA1FF;"
        "  color: #FFFFFF;"
        "}"
        "QPushButton#PrimaryBtn {"
        "  background-color: #1877F2;"
        "  border: 1px solid #4EA1FF;"
        "  color: #FFFFFF;"
        "  font-weight: bold;"
        "}"
        "QPushButton#PrimaryBtn:pressed {"
        "  background-color: #125BC0;"
        "}"
        "QPushButton#DangerBtn {"
        "  background-color: #B83232;"
        "  border: 1px solid #E05252;"
        "  color: #FFFFFF;"
        "}"
        "QPushButton#DockBtn {"
        "  background-color: transparent;"
        "  border: none;"
        "  border-radius: 10px;"
        "  color: #8BA3C7;"
        "  font-size: 12px;"
        "  padding: 6px 2px;"
        "}"
        "QPushButton#DockBtn:checked {"
        "  background-color: #1A3358;"
        "  color: #4EA1FF;"
        "  border: 1px solid #2E5B9A;"
        "  font-weight: bold;"
        "}"
        "QListWidget {"
        "  background-color: #111C2D;"
        "  border: 1px solid #243754;"
        "  border-radius: 8px;"
        "  outline: none;"
        "  font-size: 13px;"
        "}"
        "QListWidget::item {"
        "  padding: 8px 10px;"
        "  border-bottom: 1px solid #1A2940;"
        "}"
        "QListWidget::item:selected {"
        "  background-color: #1877F2;"
        "  color: #FFFFFF;"
        "  border-radius: 4px;"
        "}"
        "QSlider::groove:horizontal {"
        "  height: 8px;"
        "  background: #223554;"
        "  border-radius: 4px;"
        "}"
        "QSlider::sub-page:horizontal {"
        "  background: #2F8BFF;"
        "  border-radius: 4px;"
        "}"
        "QSlider::handle:horizontal {"
        "  width: 20px;"
        "  height: 20px;"
        "  margin: -6px 0;"
        "  border-radius: 10px;"
        "  background: #FFFFFF;"
        "  border: 2px solid #2F8BFF;"
        "}"
        "QLabel#TitleLabel {"
        "  font-size: 16px;"
        "  font-weight: bold;"
        "  color: #FFFFFF;"
        "  background: transparent;"
        "}"
        "QLabel#SubLabel {"
        "  font-size: 12px;"
        "  color: #8BA3C7;"
        "  background: transparent;"
        "}"
    );
}

} // namespace CarTheme
