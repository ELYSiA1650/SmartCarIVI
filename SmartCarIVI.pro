QT += core gui widgets
TARGET = SmartCarIVI
TEMPLATE = app

# 1. 导入公共核心层（统一模块接口、暗色主题、ELF1 硬件抽象层）
include(core/core.pri)

# 2. 按模块导入（每个模块均已独立封装，可按需增删）
include(modules/music/music_module.pri)
include(modules/navigation/navigation_module.pri)
include(modules/video/video_module.pri)
include(modules/vehicle/vehicle_module.pri)
include(modules/camera/camera_module.pri)
include(modules/security_radar/security_radar_module.pri)
include(modules/thermal_alarm/thermal_alarm_module.pri)

# 3. 车载主壳程序
INCLUDEPATH += $$PWD/app
HEADERS += \
    $$PWD/app/home_widget.h \
    $$PWD/app/mainwindow.h
SOURCES += \
    $$PWD/app/home_widget.cpp \
    $$PWD/app/mainwindow.cpp \
    $$PWD/app/main.cpp
