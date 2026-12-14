QT += network
INCLUDEPATH += $$PWD

HEADERS += \
    $$PWD/v4l2_camera.h \
    $$PWD/mjpeg_server.h \
    $$PWD/camera_widget.h

SOURCES += \
    $$PWD/v4l2_camera.cpp \
    $$PWD/mjpeg_server.cpp \
    $$PWD/camera_widget.cpp
