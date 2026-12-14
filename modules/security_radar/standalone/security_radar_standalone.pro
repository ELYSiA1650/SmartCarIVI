QT += core gui widgets
TARGET = security_radar_standalone
TEMPLATE = app

include(../../../core/core.pri)
include(../security_radar_module.pri)

SOURCES += $$PWD/main.cpp
