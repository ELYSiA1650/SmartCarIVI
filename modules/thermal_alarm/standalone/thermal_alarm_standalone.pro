QT += core gui widgets
TARGET = thermal_alarm_standalone
TEMPLATE = app

include(../../../core/core.pri)
include(../thermal_alarm_module.pri)

SOURCES += $$PWD/main.cpp
