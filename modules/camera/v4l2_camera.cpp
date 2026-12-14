#include "v4l2_camera.h"

#include <QDir>
#include <QBuffer>
#include <QDebug>

#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <linux/videodev2.h>

static int xioctl(int fd, unsigned long request, void *arg)
{
    int r;
    do {
        r = ::ioctl(fd, request, arg);
    } while (r == -1 && errno == EINTR);
    return r;
}

static inline unsigned char clampByte(int v)
{
    if (v < 0) return 0;
    if (v > 255) return 255;
    return static_cast<unsigned char>(v);
}

V4l2Camera::V4l2Camera(QObject *parent)
    : QObject(parent)
    , m_fd(-1)
    , m_streaming(false)
    , m_pixelFormat(0)
    , m_width(0)
    , m_height(0)
{
}

V4l2Camera::~V4l2Camera()
{
    closeCamera();
}

QStringList V4l2Camera::scanVideoDevices()
{
    QStringList usbFirst;
    QStringList others;

    QDir devDir("/dev");
    QStringList entries = devDir.entryList(QStringList() << "video*", QDir::System | QDir::Readable, QDir::Name);
    for (int i = 0; i < entries.size(); ++i) {
        QString devPath = "/dev/" + entries.at(i);
        int fd = ::open(devPath.toLocal8Bit().constData(), O_RDWR | O_NONBLOCK);
        if (fd < 0) continue;

        struct v4l2_capability cap;
        memset(&cap, 0, sizeof(cap));
        bool validCapture = false;
        bool isUsb = false;
        if (xioctl(fd, VIDIOC_QUERYCAP, &cap) == 0) {
            unsigned int caps = (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ? cap.device_caps : cap.capabilities;
            if ((caps & V4L2_CAP_VIDEO_CAPTURE) && (caps & V4L2_CAP_STREAMING)) {
                validCapture = true;
                QString bus = QString::fromLatin1(reinterpret_cast<const char *>(cap.bus_info));
                QString drv = QString::fromLatin1(reinterpret_cast<const char *>(cap.driver));
                if (bus.contains("usb", Qt::CaseInsensitive) || drv.contains("uvc", Qt::CaseInsensitive)) {
                    isUsb = true;
                }
            }
        }
        ::close(fd);

        if (validCapture) {
            if (isUsb || (entries.at(i) != "video0" && entries.at(i) != "video1")) {
                usbFirst << devPath;
            } else {
                others << devPath;
            }
        }
    }

    return usbFirst + others;
}

bool V4l2Camera::openAndInit(const QString &devicePath, int reqWidth, int reqHeight,
                             int bufferCount, bool preferMjpeg)
{
    closeCamera();
    m_devicePath = devicePath;
    m_lastError.clear();

    if (bufferCount < 2) bufferCount = 2;
    if (bufferCount > 4) bufferCount = 4;

    m_fd = ::open(devicePath.toLocal8Bit().constData(), O_RDWR | O_NONBLOCK);
    if (m_fd < 0) {
        m_lastError = QString::fromUtf8("无法打开 %1 (%2)").arg(devicePath, QString::fromLocal8Bit(strerror(errno)));
        return false;
    }

    struct v4l2_capability cap;
    memset(&cap, 0, sizeof(cap));
    if (xioctl(m_fd, VIDIOC_QUERYCAP, &cap) < 0) {
        m_lastError = QString::fromUtf8("查询 V4L2 能力失败");
        closeCamera();
        return false;
    }
    unsigned int caps = (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ? cap.device_caps : cap.capabilities;
    if (!(caps & V4L2_CAP_VIDEO_CAPTURE) || !(caps & V4L2_CAP_STREAMING)) {
        m_lastError = QString::fromUtf8("%1 不支持视频采集/MMAP流").arg(devicePath);
        closeCamera();
        return false;
    }
    m_cardName = QString::fromUtf8(reinterpret_cast<const char *>(cap.card));

    // 像素格式协商：优先 MJPEG（低带宽、低延迟、支持直接推流），其次 YUYV
    unsigned int tryFmts[2];
    if (preferMjpeg) {
        tryFmts[0] = V4L2_PIX_FMT_MJPEG;
        tryFmts[1] = V4L2_PIX_FMT_YUYV;
    } else {
        tryFmts[0] = V4L2_PIX_FMT_YUYV;
        tryFmts[1] = V4L2_PIX_FMT_MJPEG;
    }
    int trySizes[2][2] = { { reqWidth, reqHeight }, { 320, 240 } };

    bool fmtOk = false;
    struct v4l2_format fmt;
    for (int f = 0; f < 2 && !fmtOk; ++f) {
        for (int s = 0; s < 2 && !fmtOk; ++s) {
            memset(&fmt, 0, sizeof(fmt));
            fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            fmt.fmt.pix.width = static_cast<unsigned int>(trySizes[s][0]);
            fmt.fmt.pix.height = static_cast<unsigned int>(trySizes[s][1]);
            fmt.fmt.pix.pixelformat = tryFmts[f];
            fmt.fmt.pix.field = V4L2_FIELD_ANY;
            if (xioctl(m_fd, VIDIOC_S_FMT, &fmt) == 0) {
                if (fmt.fmt.pix.pixelformat == V4L2_PIX_FMT_MJPEG ||
                    fmt.fmt.pix.pixelformat == V4L2_PIX_FMT_YUYV) {
                    m_pixelFormat = fmt.fmt.pix.pixelformat;
                    m_width = static_cast<int>(fmt.fmt.pix.width);
                    m_height = static_cast<int>(fmt.fmt.pix.height);
                    m_pixFmtName = (m_pixelFormat == V4L2_PIX_FMT_MJPEG) ? "MJPEG" : "YUYV";
                    fmtOk = true;
                }
            }
        }
    }

    if (!fmtOk) {
        m_lastError = QString::fromUtf8("协商 MJPEG/YUYV 格式失败");
        closeCamera();
        return false;
    }

    // 帧率设为 25fps
    struct v4l2_streamparm sparm;
    memset(&sparm, 0, sizeof(sparm));
    sparm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    sparm.parm.capture.timeperframe.numerator = 1;
    sparm.parm.capture.timeperframe.denominator = 25;
    xioctl(m_fd, VIDIOC_S_PARM, &sparm);

    // 申请低延迟 MMAP 缓冲队列（默认 2 缓冲，减少帧排队延迟）
    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.count = static_cast<unsigned int>(bufferCount);
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    if (xioctl(m_fd, VIDIOC_REQBUFS, &req) < 0 || req.count < 2) {
        m_lastError = QString::fromUtf8("申请 MMAP 视频缓冲区失败");
        closeCamera();
        return false;
    }

    m_buffers.resize(static_cast<int>(req.count));
    for (unsigned int i = 0; i < req.count; ++i) {
        m_buffers[i].start = MAP_FAILED;
        m_buffers[i].length = 0;

        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        if (xioctl(m_fd, VIDIOC_QUERYBUF, &buf) < 0) {
            m_lastError = QString::fromUtf8("VIDIOC_QUERYBUF 失败");
            closeCamera();
            return false;
        }

        void *ptr = ::mmap(NULL, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, m_fd, buf.m.offset);
        if (ptr == MAP_FAILED) {
            m_lastError = QString::fromUtf8("mmap 映射失败");
            closeCamera();
            return false;
        }
        m_buffers[i].start = ptr;
        m_buffers[i].length = buf.length;

        if (xioctl(m_fd, VIDIOC_QBUF, &buf) < 0) {
            m_lastError = QString::fromUtf8("VIDIOC_QBUF 入队失败");
            closeCamera();
            return false;
        }
    }

    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (xioctl(m_fd, VIDIOC_STREAMON, &type) < 0) {
        m_lastError = QString::fromUtf8("VIDIOC_STREAMON 失败");
        closeCamera();
        return false;
    }

    if (m_pixelFormat == V4L2_PIX_FMT_YUYV) {
        m_rgbScratch.resize(m_width * m_height * 3);
    }
    m_streaming = true;
    return true;
}

void V4l2Camera::closeCamera()
{
    if (m_fd >= 0 && m_streaming) {
        enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        xioctl(m_fd, VIDIOC_STREAMOFF, &type);
    }
    m_streaming = false;

    for (int i = 0; i < m_buffers.size(); ++i) {
        if (m_buffers[i].start != MAP_FAILED && m_buffers[i].start != NULL) {
            ::munmap(m_buffers[i].start, m_buffers[i].length);
        }
    }
    m_buffers.clear();

    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
}

bool V4l2Camera::grabFrame(QImage &outImage, bool mirrorHorizontal, QByteArray *outRawJpeg)
{
    if (!isOpened()) return false;

    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(m_fd, &fds);

    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 60000;

    int r = ::select(m_fd + 1, &fds, NULL, NULL, &tv);
    if (r <= 0) return false;

    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;

    if (xioctl(m_fd, VIDIOC_DQBUF, &buf) < 0) return false;

    // 低延迟策略：若内核队列还有更新的帧，丢弃旧帧直接取最新帧
    struct v4l2_buffer newer;
    while (true) {
        memset(&newer, 0, sizeof(newer));
        newer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        newer.memory = V4L2_MEMORY_MMAP;
        if (::ioctl(m_fd, VIDIOC_DQBUF, &newer) == 0) {
            xioctl(m_fd, VIDIOC_QBUF, &buf);
            buf = newer;
        } else {
            break;
        }
    }

    bool ok = false;
    if (static_cast<int>(buf.index) < m_buffers.size()) {
        const unsigned char *data = static_cast<const unsigned char *>(m_buffers[buf.index].start);
        if (m_pixelFormat == V4L2_PIX_FMT_MJPEG) {
            if (outRawJpeg) {
                *outRawJpeg = QByteArray(reinterpret_cast<const char *>(data), static_cast<int>(buf.bytesused));
            }
            QImage img;
            if (img.loadFromData(data, static_cast<int>(buf.bytesused), "JPG")) {
                outImage = mirrorHorizontal ? img.mirrored(true, false) : img;
                ok = true;
            }
        } else if (m_pixelFormat == V4L2_PIX_FMT_YUYV) {
            if (static_cast<int>(buf.bytesused) >= m_width * m_height * 2) {
                unsigned char *dst = reinterpret_cast<unsigned char *>(m_rgbScratch.data());
                convertYuyvToRgb888(data, dst, m_width, m_height, mirrorHorizontal);
                outImage = QImage(dst, m_width, m_height, m_width * 3, QImage::Format_RGB888).copy();
                if (outRawJpeg) {
                    QBuffer jbuf(outRawJpeg);
                    jbuf.open(QIODevice::WriteOnly);
                    outImage.save(&jbuf, "JPG", 75);
                }
                ok = true;
            }
        }
    }

    xioctl(m_fd, VIDIOC_QBUF, &buf);
    return ok;
}

void V4l2Camera::convertYuyvToRgb888(const unsigned char *yuyv, unsigned char *rgb,
                                     int width, int height, bool mirrorHorizontal)
{
    for (int row = 0; row < height; ++row) {
        const unsigned char *srcRow = yuyv + row * width * 2;
        unsigned char *dstRow = rgb + row * width * 3;
        for (int col = 0; col < width; col += 2) {
            int y0 = srcRow[col * 2 + 0];
            int u  = srcRow[col * 2 + 1] - 128;
            int y1 = srcRow[col * 2 + 2];
            int v  = srcRow[col * 2 + 3] - 128;

            int rOff = (359 * v) >> 8;
            int gOff = (88 * u + 183 * v) >> 8;
            int bOff = (454 * u) >> 8;

            int dstCol0 = mirrorHorizontal ? (width - 1 - col) : col;
            int dstCol1 = mirrorHorizontal ? (width - 2 - col) : (col + 1);

            dstRow[dstCol0 * 3 + 0] = clampByte(y0 + rOff);
            dstRow[dstCol0 * 3 + 1] = clampByte(y0 - gOff);
            dstRow[dstCol0 * 3 + 2] = clampByte(y0 + bOff);

            dstRow[dstCol1 * 3 + 0] = clampByte(y1 + rOff);
            dstRow[dstCol1 * 3 + 1] = clampByte(y1 - gOff);
            dstRow[dstCol1 * 3 + 2] = clampByte(y1 + bOff);
        }
    }
}
