#include "camera_widget.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QPainter>
#include <QBuffer>
#include <QDir>
#include <QDateTime>

CameraCanvas::CameraCanvas(QWidget *parent)
    : QWidget(parent)
    , m_hintText(QString::fromUtf8("未检测到 USB 摄像头\n插入 UVC 摄像头至 USB HOST 后点「扫描」\n（未插摄像头时也可开启「远程推流 :8080」测试浏览器拉流）"))
    , m_showGuides(true)
    , m_distCm(0.0f)
    , m_distValid(false)
{
    setMinimumSize(400, 240);
}

void CameraCanvas::setFrame(const QImage &img)
{
    m_frame = img;
    update();
}

void CameraCanvas::clearFrame(const QString &hint)
{
    m_frame = QImage();
    m_hintText = hint;
    update();
}

void CameraCanvas::setGuideLinesVisible(bool visible)
{
    m_showGuides = visible;
    update();
}

void CameraCanvas::setOverlayDistance(float distCm, bool valid)
{
    m_distCm = distCm;
    m_distValid = valid;
    update();
}

void CameraCanvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.fillRect(rect(), QColor("#060A12"));

    if (!m_frame.isNull()) {
        QSize scaledSize = m_frame.size();
        scaledSize.scale(size(), Qt::KeepAspectRatio);
        int x = (width() - scaledSize.width()) / 2;
        int y = (height() - scaledSize.height()) / 2;
        p.drawImage(QRect(x, y, scaledSize.width(), scaledSize.height()), m_frame);
    } else {
        p.setPen(QColor("#8BA3C7"));
        QFont f = font();
        f.setPointSize(12);
        p.setFont(f);
        p.drawText(rect().adjusted(20, 15, -20, -100), Qt::AlignCenter | Qt::TextWordWrap, m_hintText);
    }

    // 叠加三段式倒车辅助线
    if (m_showGuides) {
        int w = width();
        int h = height();
        int yTop = static_cast<int>(h * 0.52);
        int yMid1 = static_cast<int>(h * 0.67);
        int yMid2 = static_cast<int>(h * 0.82);
        int yBot = h - 8;

        int xLTop = static_cast<int>(w * 0.30), xRTop = static_cast<int>(w * 0.70);
        int xLMid1 = static_cast<int>(w * 0.23), xRMid1 = static_cast<int>(w * 0.77);
        int xLMid2 = static_cast<int>(w * 0.16), xRMid2 = static_cast<int>(w * 0.84);
        int xLBot = static_cast<int>(w * 0.10), xRBot = static_cast<int>(w * 0.90);

        p.setPen(QPen(QColor("#22C55E"), 3));
        p.drawLine(xLTop, yTop, xLMid1, yMid1);
        p.drawLine(xRTop, yTop, xRMid1, yMid1);
        p.drawLine(xLTop, yTop, xRTop, yTop);

        p.setPen(QPen(QColor("#FACC15"), 3));
        p.drawLine(xLMid1, yMid1, xLMid2, yMid2);
        p.drawLine(xRMid1, yMid1, xRMid2, yMid2);

        p.setPen(QPen(QColor("#EF4444"), 4));
        p.drawLine(xLMid2, yMid2, xLBot, yBot);
        p.drawLine(xRMid2, yMid2, xRBot, yBot);
        p.drawLine(xLMid2, yMid2, xRMid2, yMid2);
    }

    // 右上角叠加超声波卡尔曼滤波后的倒车距离 HUD
    if (m_distValid) {
        QColor badgeBg = (m_distCm < 30.0f) ? QColor(220, 38, 38, 220)
                       : ((m_distCm < 80.0f) ? QColor(217, 119, 6, 220) : QColor(16, 185, 129, 200));
        p.setPen(Qt::NoPen);
        p.setBrush(badgeBg);
        QRect hudRect(width() - 160, 10, 148, 34);
        p.drawRoundedRect(hudRect, 8, 8);
        p.setPen(Qt::white);
        QFont f = font();
        f.setBold(true);
        f.setPointSize(12);
        p.setFont(f);
        p.drawText(hudRect, Qt::AlignCenter, QString::fromUtf8("后距 %1 cm").arg(m_distCm, 0, 'f', 1));
    }
}

CameraWidget::CameraWidget(QWidget *parent)
    : CarModuleWidget(parent)
    , m_mirror(true)
    , m_bufferCount(2)
    , m_failCount(0)
    , m_frameCounter(0)
    , m_lastFps(0)
{
    m_camera = new V4l2Camera(this);
    m_streamServer = new MjpegStreamServer(this);
    connect(m_streamServer, SIGNAL(clientCountChanged(int)), this, SLOT(onStreamClientsChanged(int)));

    m_timer = new QTimer(this);
    connect(m_timer, SIGNAL(timeout()), this, SLOT(onCaptureTick()));

    setupUi();
    refreshDevices();
}

CameraWidget::~CameraWidget()
{
    stopCamera();
    m_streamServer->stopServer();
}

void CameraWidget::setupUi()
{
    QVBoxLayout *rootLay = new QVBoxLayout(this);
    rootLay->setContentsMargins(10, 6, 10, 6);
    rootLay->setSpacing(6);

    // 顶部栏：节点 + 缓冲配置 + 实时性能指标
    QFrame *topCard = new QFrame(this);
    topCard->setObjectName("CardFrame");
    QHBoxLayout *topLay = new QHBoxLayout(topCard);
    topLay->setContentsMargins(8, 5, 8, 5);
    topLay->setSpacing(6);

    m_devBox = new QComboBox(topCard);
    m_devBox->setMinimumSize(118, 32);
    m_devBox->setStyleSheet("QComboBox { background-color: #111C2D; border: 1px solid #2E4870; border-radius: 6px; padding: 2px 6px; color: #FFFFFF; }");

    QPushButton *btnScan = new QPushButton(QString::fromUtf8("扫描"), topCard);
    btnScan->setFixedHeight(32);
    connect(btnScan, SIGNAL(clicked()), this, SLOT(refreshDevices()));

    m_btnBuf = new QPushButton(QString::fromUtf8("缓冲:2帧"), topCard);
    m_btnBuf->setFixedHeight(32);
    connect(m_btnBuf, SIGNAL(clicked()), this, SLOT(onCycleBuffers()));

    m_statusLabel = new QLabel(QString::fromUtf8("V4L2 MJPEG低延迟就绪"), topCard);
    m_statusLabel->setStyleSheet("font-size: 12px; color: #38BDF8; background: transparent;");

    m_perfLabel = new QLabel("0 FPS", topCard);
    m_perfLabel->setStyleSheet("font-size: 11px; color: #34D399; font-weight: bold; background: transparent;");

    topLay->addWidget(m_devBox);
    topLay->addWidget(btnScan);
    topLay->addWidget(m_btnBuf);
    topLay->addWidget(m_statusLabel, 1);
    topLay->addWidget(m_perfLabel);

    // 中间实时预览画布
    QFrame *viewCard = new QFrame(this);
    viewCard->setObjectName("CardFrame");
    QVBoxLayout *viewLay = new QVBoxLayout(viewCard);
    viewLay->setContentsMargins(4, 4, 4, 4);
    m_canvas = new CameraCanvas(viewCard);
    viewLay->addWidget(m_canvas);

    // 底部控制栏
    QHBoxLayout *botLay = new QHBoxLayout();
    botLay->setSpacing(6);

    m_btnToggle = new QPushButton(QString::fromUtf8("开启摄像头"), this);
    m_btnToggle->setObjectName("PrimaryBtn");
    m_btnToggle->setMinimumHeight(38);

    m_btnStream = new QPushButton(QString::fromUtf8("远程推流:8080"), this);
    m_btnStream->setCheckable(true);
    m_btnStream->setMinimumHeight(38);

    m_btnGuides = new QPushButton(QString::fromUtf8("倒车线:开"), this);
    m_btnGuides->setCheckable(true);
    m_btnGuides->setChecked(true);
    m_btnGuides->setMinimumHeight(38);

    m_btnMirror = new QPushButton(QString::fromUtf8("镜像:开"), this);
    m_btnMirror->setCheckable(true);
    m_btnMirror->setChecked(true);
    m_btnMirror->setMinimumHeight(38);

    QPushButton *btnSnap = new QPushButton(QString::fromUtf8("拍照"), this);
    btnSnap->setMinimumHeight(38);

    connect(m_btnToggle, SIGNAL(clicked()), this, SLOT(toggleCamera()));
    connect(m_btnStream, SIGNAL(toggled(bool)), this, SLOT(onToggleStream(bool)));
    connect(m_btnGuides, SIGNAL(toggled(bool)), this, SLOT(onToggleGuides(bool)));
    connect(m_btnMirror, SIGNAL(toggled(bool)), this, SLOT(onToggleMirror(bool)));
    connect(btnSnap, SIGNAL(clicked()), this, SLOT(captureSnapshot()));

    botLay->addWidget(m_btnToggle, 1);
    botLay->addWidget(m_btnStream, 1);
    botLay->addWidget(m_btnGuides);
    botLay->addWidget(m_btnMirror);
    botLay->addWidget(btnSnap);

    rootLay->addWidget(topCard);
    rootLay->addWidget(viewCard, 1);
    rootLay->addLayout(botLay);
}

void CameraWidget::onModuleActivated()
{
    refreshDevices();
    if (!m_camera->isOpened() && m_devBox->count() > 0) {
        QString firstDev = m_devBox->currentText();
        if (firstDev != "/dev/video0" && firstDev != "/dev/video1" && firstDev.startsWith("/dev/video")) {
            startCamera();
        }
    }
}

void CameraWidget::onModuleDeactivated()
{
    // 若未开启远程推流，切出页面释放摄像头；开启远程推流则后台继续推送监控画面
    if (!m_streamServer->isRunning()) {
        stopCamera();
    }
}

void CameraWidget::updateRadarDistance(float distCm, bool valid)
{
    m_canvas->setOverlayDistance(distCm, valid);
}

void CameraWidget::refreshDevices()
{
    QString prev = m_devBox->currentText();
    m_devBox->clear();

    QStringList devs = V4l2Camera::scanVideoDevices();
    if (devs.isEmpty()) {
        m_devBox->addItem(QString::fromUtf8("无USB设备"));
        return;
    }
    for (int i = 0; i < devs.size(); ++i) m_devBox->addItem(devs.at(i));
    int idx = m_devBox->findText(prev);
    if (idx >= 0) m_devBox->setCurrentIndex(idx);
}

void CameraWidget::toggleCamera()
{
    if (m_camera->isOpened()) stopCamera();
    else startCamera();
}

void CameraWidget::startCamera()
{
    QString dev = m_devBox->currentText();
    if (!dev.startsWith("/dev/video")) {
        refreshDevices();
        dev = m_devBox->currentText();
        if (!dev.startsWith("/dev/video")) {
            m_canvas->clearFrame(QString::fromUtf8("未检测到 USB 摄像头，请确认已插在 USB HOST 接口"));
            return;
        }
    }

    if (!m_camera->openAndInit(dev, 640, 480, m_bufferCount, true)) {
        m_statusLabel->setText(m_camera->lastError());
        m_canvas->clearFrame(QString::fromUtf8("初始化失败: %1").arg(m_camera->lastError()));
        return;
    }

    m_failCount = 0;
    m_frameCounter = 0;
    m_fpsTimer.start();
    m_btnToggle->setText(QString::fromUtf8("关闭摄像头"));
    m_statusLabel->setText(QString::fromUtf8("%1 | %2x%3 %4 (Buf=%5)")
                               .arg(dev)
                               .arg(m_camera->frameWidth())
                               .arg(m_camera->frameHeight())
                               .arg(m_camera->pixelFormatName())
                               .arg(m_camera->bufferCount()));
    if (!m_timer->isActive()) m_timer->start(38);
}

void CameraWidget::stopCamera()
{
    if (!m_streamServer->isRunning()) m_timer->stop();
    m_camera->closeCamera();
    m_btnToggle->setText(QString::fromUtf8("开启摄像头"));
    m_perfLabel->setText("0 FPS");
    m_canvas->clearFrame(QString::fromUtf8("摄像头已关闭\n点击「开启摄像头」实时预览，或点「远程推流:8080」浏览器远程访问"));
}

void CameraWidget::onCycleBuffers()
{
    m_bufferCount = (m_bufferCount >= 4) ? 2 : (m_bufferCount + 1);
    m_btnBuf->setText(QString::fromUtf8("缓冲:%1帧").arg(m_bufferCount));
    if (m_camera->isOpened()) {
        startCamera(); // 重新按新缓冲队列数初始化 V4L2
    }
}

void CameraWidget::onToggleStream(bool checked)
{
    if (checked) {
        if (m_streamServer->startServer(8080)) {
            m_btnStream->setText(QString::fromUtf8("推流中:8080"));
            m_statusLabel->setText(QString::fromUtf8("远程访问: http://192.168.0.232:8080/?action=stream"));
            if (!m_timer->isActive()) m_timer->start(100);
        } else {
            m_btnStream->setChecked(false);
            m_statusLabel->setText(QString::fromUtf8("8080端口启动失败"));
        }
    } else {
        m_streamServer->stopServer();
        m_btnStream->setText(QString::fromUtf8("远程推流:8080"));
        if (!m_camera->isOpened()) m_timer->stop();
    }
}

void CameraWidget::onStreamClientsChanged(int count)
{
    if (m_streamServer->isRunning()) {
        m_btnStream->setText(QString::fromUtf8("推流中(%1人)").arg(count));
    }
}

QByteArray CameraWidget::renderDemoJpegFrame()
{
    QImage img(480, 272, QImage::Format_RGB888);
    img.fill(QColor("#0E1A2E"));
    QPainter p(&img);
    p.setPen(QColor("#38BDF8"));
    QFont f = font();
    f.setPointSize(16);
    f.setBold(true);
    p.setFont(f);
    p.drawText(QRect(0, 50, 480, 40), Qt::AlignCenter, QString::fromUtf8("ELF 1 智能车载远程 MJPEG 实时流"));
    p.setPen(QColor("#FFFFFF"));
    f.setPointSize(22);
    p.setFont(f);
    p.drawText(QRect(0, 115, 480, 50), Qt::AlignCenter, QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    p.setPen(QColor("#94A3B8"));
    f.setPointSize(11);
    p.setFont(f);
    p.drawText(QRect(0, 185, 480, 30), Qt::AlignCenter, QString::fromUtf8("插入 USB 摄像头后将自动切换为真实 V4L2 MJPEG 画面"));
    p.end();

    QByteArray ba;
    QBuffer buf(&ba);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPG", 80);
    return ba;
}

void CameraWidget::onCaptureTick()
{
    if (m_camera->isOpened()) {
        QImage frame;
        QByteArray rawJpeg;
        bool needJpeg = m_streamServer->isRunning() && m_streamServer->clientCount() > 0;
        if (m_camera->grabFrame(frame, m_mirror, needJpeg ? &rawJpeg : 0)) {
            m_failCount = 0;
            m_lastFrame = frame;
            m_canvas->setFrame(frame);
            if (needJpeg && !rawJpeg.isEmpty()) {
                m_streamServer->pushJpegFrame(rawJpeg);
            }
            m_frameCounter++;
            if (m_fpsTimer.elapsed() >= 1000) {
                m_lastFps = m_frameCounter;
                m_frameCounter = 0;
                m_fpsTimer.restart();
                m_perfLabel->setText(QString("%1 FPS").arg(m_lastFps));
            }
        } else {
            m_failCount++;
            if (m_failCount > 50) {
                m_statusLabel->setText(QString::fromUtf8("摄像头读帧超时，可能已拔出"));
                stopCamera();
            }
        }
    } else if (m_streamServer->isRunning() && m_streamServer->clientCount() > 0) {
        // 未插摄像头时推送实时演示帧，方便直接验证浏览器与内网穿透链路
        m_streamServer->pushJpegFrame(renderDemoJpegFrame());
    }
}

void CameraWidget::onToggleGuides(bool checked)
{
    m_canvas->setGuideLinesVisible(checked);
    m_btnGuides->setText(checked ? QString::fromUtf8("倒车线:开") : QString::fromUtf8("倒车线:关"));
}

void CameraWidget::onToggleMirror(bool checked)
{
    m_mirror = checked;
    m_btnMirror->setText(checked ? QString::fromUtf8("镜像:开") : QString::fromUtf8("镜像:关"));
}

void CameraWidget::captureSnapshot()
{
    if (m_lastFrame.isNull()) {
        m_statusLabel->setText(QString::fromUtf8("当前无画面，请先开启摄像头"));
        return;
    }
    QString saveDir = "/home/root/camera_shots";
    QDir().mkpath(saveDir);
    QString filePath = saveDir + "/shot_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".jpg";
    if (m_lastFrame.save(filePath, "JPG", 90)) {
        m_statusLabel->setText(QString::fromUtf8("已抓拍: %1").arg(filePath));
    }
}
