#ifndef V4L2_CAMERA_H
#define V4L2_CAMERA_H

#include <QObject>
#include <QImage>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

struct V4l2Buffer {
    void *start;
    size_t length;
};

/**
 * @brief Linux V4L2 USB 摄像头低延迟采集封装类
 *        - 优先协商 V4L2_PIX_FMT_MJPEG（降低 USB 带宽占用，并支持零重编码直接 MJPEG 远程推流）
 *        - 自动回退 V4L2_PIX_FMT_YUYV 并使用定点整数加速转换
 *        - 支持动态配置 VIDIOC_REQBUFS 环形缓冲区数量（推荐 2 缓冲低延迟模式）
 */
class V4l2Camera : public QObject
{
    Q_OBJECT
public:
    explicit V4l2Camera(QObject *parent = 0);
    ~V4l2Camera();

    static QStringList scanVideoDevices();

    // bufferCount: 默认 2（低延迟优化），可选 2~4
    bool openAndInit(const QString &devicePath, int reqWidth = 640, int reqHeight = 480,
                     int bufferCount = 2, bool preferMjpeg = true);
    void closeCamera();

    bool isOpened() const { return m_fd >= 0 && m_streaming; }
    QString devicePath() const { return m_devicePath; }
    QString cardName() const { return m_cardName; }
    QString pixelFormatName() const { return m_pixFmtName; }
    int frameWidth() const { return m_width; }
    int frameHeight() const { return m_height; }
    int bufferCount() const { return m_buffers.size(); }
    QString lastError() const { return m_lastError; }

    // 抓取最新一帧（若 outRawJpeg 非空且当前为 MJPEG 格式，则直接输出原始 JPEG 帧用于零延迟推流）
    bool grabFrame(QImage &outImage, bool mirrorHorizontal = false, QByteArray *outRawJpeg = 0);

private:
    static void convertYuyvToRgb888(const unsigned char *yuyv, unsigned char *rgb,
                                    int width, int height, bool mirrorHorizontal);

    int m_fd;
    bool m_streaming;
    QString m_devicePath;
    QString m_cardName;
    QString m_pixFmtName;
    QString m_lastError;
    unsigned int m_pixelFormat;
    int m_width;
    int m_height;
    QVector<V4l2Buffer> m_buffers;
    QByteArray m_rgbScratch;
};

#endif // V4L2_CAMERA_H
