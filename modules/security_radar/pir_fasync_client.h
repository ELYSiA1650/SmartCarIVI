#ifndef PIR_FASYNC_CLIENT_H
#define PIR_FASYNC_CLIENT_H

#include <QObject>
#include <QSocketNotifier>

/**
 * @brief /dev/pir_sensor 异步通知客户端（基于 POSIX fasync + SIGIO + socketpair -> Qt Signal）
 */
class PirFasyncClient : public QObject
{
    Q_OBJECT
public:
    explicit PirFasyncClient(QObject *parent = 0);
    ~PirFasyncClient();

    bool openDevice(const QString &devPath = "/dev/pir_sensor");
    void closeDevice();
    bool isHardwareConnected() const { return m_fd >= 0; }

signals:
    void pirEventReceived(bool humanDetected, unsigned int count, bool fromHardware);

private slots:
    void onSigioPipeActivated();

private:
    static void sigioHandler(int signum);

    int m_fd;
    QSocketNotifier *m_notifier;
    static int s_sigFd[2];
};

#endif // PIR_FASYNC_CLIENT_H
