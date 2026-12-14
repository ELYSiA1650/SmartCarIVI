#include "pir_fasync_client.h"

#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <sys/socket.h>
#include <string.h>

struct PirKernelEvent {
    int state;
    unsigned int count;
};

int PirFasyncClient::s_sigFd[2] = { -1, -1 };

PirFasyncClient::PirFasyncClient(QObject *parent)
    : QObject(parent)
    , m_fd(-1)
    , m_notifier(0)
{
}

PirFasyncClient::~PirFasyncClient()
{
    closeDevice();
}

void PirFasyncClient::sigioHandler(int)
{
    if (s_sigFd[0] >= 0) {
        char b = 1;
        ssize_t unused = ::write(s_sigFd[0], &b, 1);
        (void)unused;
    }
}

bool PirFasyncClient::openDevice(const QString &devPath)
{
    closeDevice();

    m_fd = ::open(devPath.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK);
    if (m_fd < 0) {
        return false;
    }

    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, s_sigFd) != 0) {
        ::close(m_fd);
        m_fd = -1;
        return false;
    }

    m_notifier = new QSocketNotifier(s_sigFd[1], QSocketNotifier::Read, this);
    connect(m_notifier, SIGNAL(activated(int)), this, SLOT(onSigioPipeActivated()));

    // 注册 POSIX SIGIO 信号处理函数并开启驱动 FASYNC 异步通知
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = PirFasyncClient::sigioHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    ::sigaction(SIGIO, &sa, NULL);

    ::fcntl(m_fd, F_SETOWN, ::getpid());
    int flags = ::fcntl(m_fd, F_GETFL);
    ::fcntl(m_fd, F_SETFL, flags | FASYNC);

    // 读取初始状态
    onSigioPipeActivated();
    return true;
}

void PirFasyncClient::closeDevice()
{
    if (m_notifier) {
        m_notifier->setEnabled(false);
        delete m_notifier;
        m_notifier = 0;
    }
    if (m_fd >= 0) {
        int flags = ::fcntl(m_fd, F_GETFL);
        if (flags >= 0) {
            ::fcntl(m_fd, F_SETFL, flags & ~FASYNC);
        }
        ::close(m_fd);
        m_fd = -1;
    }
    if (s_sigFd[0] >= 0) { ::close(s_sigFd[0]); s_sigFd[0] = -1; }
    if (s_sigFd[1] >= 0) { ::close(s_sigFd[1]); s_sigFd[1] = -1; }
}

void PirFasyncClient::onSigioPipeActivated()
{
    if (s_sigFd[1] >= 0) {
        char drain[16];
        ::recv(s_sigFd[1], drain, sizeof(drain), MSG_DONTWAIT);
    }
    if (m_fd < 0) return;

    PirKernelEvent ev;
    ssize_t n = ::read(m_fd, &ev, sizeof(ev));
    if (n == static_cast<ssize_t>(sizeof(ev))) {
        emit pirEventReceived(ev.state != 0, ev.count, true);
    }
}
