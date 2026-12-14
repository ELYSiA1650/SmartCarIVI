#ifndef CAMERA_WIDGET_H
#define CAMERA_WIDGET_H

#include "car_module.h"
#include "v4l2_camera.h"
#include "mjpeg_server.h"

#include <QTimer>
#include <QElapsedTimer>
#include <QImage>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>

class CameraCanvas : public QWidget
{
    Q_OBJECT
public:
    explicit CameraCanvas(QWidget *parent = 0);

    void setFrame(const QImage &img);
    void clearFrame(const QString &hint);
    void setGuideLinesVisible(bool visible);
    void setOverlayDistance(float distCm, bool valid);

protected:
    void paintEvent(QPaintEvent *event);

private:
    QImage m_frame;
    QString m_hintText;
    bool m_showGuides;
    float m_distCm;
    bool m_distValid;
};

class CameraWidget : public CarModuleWidget
{
    Q_OBJECT
public:
    explicit CameraWidget(QWidget *parent = 0);
    ~CameraWidget();

    QString moduleId() const { return "camera"; }
    QString moduleTitle() const { return QString::fromUtf8("倒车影像"); }
    QString moduleSubtitle() const { return QString::fromUtf8("V4L2低延迟与远程推流"); }

    void onModuleActivated();
    void onModuleDeactivated();

public slots:
    void refreshDevices();
    void toggleCamera();
    void captureSnapshot();
    void updateRadarDistance(float distCm, bool valid);

private slots:
    void onCaptureTick();
    void onToggleGuides(bool checked);
    void onToggleMirror(bool checked);
    void onToggleStream(bool checked);
    void onCycleBuffers();
    void onStreamClientsChanged(int count);

private:
    void setupUi();
    void startCamera();
    void stopCamera();
    QByteArray renderDemoJpegFrame();

    CameraCanvas *m_canvas;
    QComboBox *m_devBox;
    QLabel *m_statusLabel;
    QLabel *m_perfLabel;
    QPushButton *m_btnToggle;
    QPushButton *m_btnGuides;
    QPushButton *m_btnMirror;
    QPushButton *m_btnBuf;
    QPushButton *m_btnStream;

    V4l2Camera *m_camera;
    MjpegStreamServer *m_streamServer;
    QTimer *m_timer;
    QElapsedTimer m_fpsTimer;
    QImage m_lastFrame;

    bool m_mirror;
    int m_bufferCount;
    int m_failCount;
    int m_frameCounter;
    int m_lastFps;
};

#endif // CAMERA_WIDGET_H
