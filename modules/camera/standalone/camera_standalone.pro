QT += core gui widgets
TARGET = camera_standalone
TEMPLATE = app

include(../../../core/core.pri)
include(../camera_module.pri)

SOURCES += $$PWD/main.cpp
