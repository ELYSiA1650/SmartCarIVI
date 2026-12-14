QT += core gui widgets
TARGET = vehicle_standalone
TEMPLATE = app

include(../../../core/core.pri)
include(../vehicle_module.pri)

SOURCES += $$PWD/main.cpp
