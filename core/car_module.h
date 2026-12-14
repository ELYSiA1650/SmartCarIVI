#ifndef CAR_MODULE_H
#define CAR_MODULE_H

#include <QWidget>
#include <QString>

/**
 * @brief 车载功能模块统一基类（所有独立封装的功能模块继承此类，便于统一导入主框架）
 */
class CarModuleWidget : public QWidget
{
    Q_OBJECT
public:
    explicit CarModuleWidget(QWidget *parent = 0) : QWidget(parent) {}
    virtual ~CarModuleWidget() {}

    virtual QString moduleId() const = 0;
    virtual QString moduleTitle() const = 0;
    virtual QString moduleSubtitle() const { return QString(); }

    // 模块切换生命周期钩子（如切出视频页时自动暂停、切入车控页时加速刷新）
    virtual void onModuleActivated() {}
    virtual void onModuleDeactivated() {}

signals:
    void statusMessageChanged(const QString &msg);
    void requestNavigateHome();
};

#endif // CAR_MODULE_H
