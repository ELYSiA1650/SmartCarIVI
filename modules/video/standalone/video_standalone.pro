QT += core gui widgets
TARGET = video_standalone
TEMPLATE = app

include(../../../core/core.pri)
include(../video_module.pri)

SOURCES += $$PWD/main.cpp
