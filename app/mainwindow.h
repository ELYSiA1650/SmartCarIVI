#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QStackedWidget>
#include <QButtonGroup>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QMap>
#include <QVector>

#include "car_module.h"
#include "home_widget.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = 0);
    ~MainWindow();

    // 统一模块导入入口：后续新增任何独立模块只需调用此函数注册即可接入主框架
    void registerModule(CarModuleWidget *module, const QString &shortTag);

public slots:
    void switchToHome();
    void switchToModule(const QString &moduleId);

private slots:
    void onDockClicked(int idx);
    void onClockTick();
    void onEnvUpdated(float tempC, float humPct, bool hwValid);
    void onGlobalAlarmChanged(int level, float tempC, const QString &reason);
    void onPirAlertTriggered(bool humanDetected, const QString &summary);
    void onAlarmBadgeClicked();

private:
    void setupShellUi();
    void loadDefaultModules();

    QLabel *m_topTitleLabel;
    QPushButton *m_topAlarmBtn;
    QLabel *m_topEnvLabel;
    QLabel *m_topClockLabel;

    QVBoxLayout *m_dockLayout;
    QButtonGroup *m_dockGroup;
    QStackedWidget *m_stack;
    HomeWidget *m_homeWidget;

    QVector<CarModuleWidget *> m_modules;
    QMap<QString, int> m_moduleStackIndex;
    int m_lastStackIndex;

    QTimer *m_clockTimer;
};

#endif // MAINWINDOW_H
