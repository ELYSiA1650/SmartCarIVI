#ifndef MJPEG_SERVER_H
#define MJPEG_SERVER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QList>
#include <QByteArray>

/**
 * @brief 内置轻量级 HTTP MJPEG 远程视频推流服务器（兼容 MJPG-streamer 访问协议）
 *        - http://<board-ip>:8080/               -> 浏览器实时监控主页
 *        - http://<board-ip>:8080/?action=stream -> multipart/x-mixed-replace 原始 MJPEG 视频流
 *        结合 frpc 内网穿透即可实现公网远程查看车载实时影像。
 */
class MjpegStreamServer : public QObject
{
    Q_OBJECT
public:
    explicit MjpegStreamServer(QObject *parent = 0);
    ~MjpegStreamServer();

    bool startServer(quint16 port = 8080);
    void stopServer();
    bool isRunning() const { return m_server->isListening(); }
    quint16 serverPort() const { return m_port; }
    int clientCount() const { return m_streamClients.size(); }

    // 推送一帧 JPEG 到所有正在观看的远程客户端
    void pushJpegFrame(const QByteArray &jpegBytes);

signals:
    void clientCountChanged(int count);

private slots:
    void onNewConnection();
    void onClientReadyRead();
    void onClientDisconnected();

private:
    QTcpServer *m_server;
    quint16 m_port;
    QList<QTcpSocket *> m_streamClients;
    QByteArray m_lastJpeg;
};

#endif // MJPEG_SERVER_H
