QT += core gui widgets
TARGET = navigation_standalone
TEMPLATE = app

include(../../../core/core.pri)
include(../navigation_module.pri)

SOURCES += $$PWD/main.cpp
