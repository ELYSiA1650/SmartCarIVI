QT += core gui widgets
TARGET = music_standalone
TEMPLATE = app

include(../../../core/core.pri)
include(../music_module.pri)

SOURCES += $$PWD/main.cpp
