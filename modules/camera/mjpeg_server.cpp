#include "mjpeg_server.h"

#include <QHostAddress>

MjpegStreamServer::MjpegStreamServer(QObject *parent)
    : QObject(parent)
    , m_port(8080)
{
    m_server = new QTcpServer(this);
    connect(m_server, SIGNAL(newConnection()), this, SLOT(onNewConnection()));
}

MjpegStreamServer::~MjpegStreamServer()
{
    stopServer();
}

bool MjpegStreamServer::startServer(quint16 port)
{
    stopServer();
    m_port = port;
    return m_server->listen(QHostAddress::Any, m_port);
}

void MjpegStreamServer::stopServer()
{
    for (int i = 0; i < m_streamClients.size(); ++i) {
        m_streamClients.at(i)->disconnectFromHost();
        m_streamClients.at(i)->deleteLater();
    }
    m_streamClients.clear();
    if (m_server->isListening()) {
        m_server->close();
    }
    emit clientCountChanged(0);
}

void MjpegStreamServer::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QTcpSocket *sock = m_server->nextPendingConnection();
        connect(sock, SIGNAL(readyRead()), this, SLOT(onClientReadyRead()));
        connect(sock, SIGNAL(disconnected()), this, SLOT(onClientDisconnected()));
    }
}

void MjpegStreamServer::onClientReadyRead()
{
    QTcpSocket *sock = qobject_cast<QTcpSocket *>(sender());
    if (!sock) return;

    QByteArray req = sock->readAll();
    if (req.contains("action=stream") || req.contains("GET /stream")) {
        QByteArray hdr =
            "HTTP/1.0 200 OK\r\n"
            "Connection: close\r\n"
            "Server: ELF1-SmartCar-MJPEG/1.0\r\n"
            "Cache-Control: no-store, no-cache, must-revalidate\r\n"
            "Pragma: no-cache\r\n"
            "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n";
        sock->write(hdr);
        sock->flush();
        if (!m_streamClients.contains(sock)) {
            m_streamClients.append(sock);
            emit clientCountChanged(m_streamClients.size());
        }
        if (!m_lastJpeg.isEmpty()) {
            pushJpegFrame(m_lastJpeg);
        }
    } else if (req.contains("action=snapshot")) {
        QByteArray hdr = "HTTP/1.0 200 OK\r\nContent-Type: image/jpeg\r\nContent-Length: "
                       + QByteArray::number(m_lastJpeg.size()) + "\r\n\r\n";
        sock->write(hdr);
        sock->write(m_lastJpeg);
        sock->flush();
        sock->disconnectFromHost();
    } else {
        // 监控网页主页
        QByteArray html =
            "<!DOCTYPE html><html><head><meta charset='utf-8'>"
            "<title>ELF 1 智能车载远程视频监控</title>"
            "<style>body{background:#0E1624;color:#E8F0FE;font-family:sans-serif;text-align:center;margin:20px;}"
            "img{max-width:95%;border:2px solid #2F8BFF;border-radius:10px;background:#000;}</style></head>"
            "<body><h2>ELF 1 智能车载远程 MJPEG 监控流</h2>"
            "<p>实时推流地址：<code>/?action=stream</code> ｜ 抓拍：<code>/?action=snapshot</code></p>"
            "<img src='/?action=stream' alt='Live Stream'/></body></html>";
        QByteArray hdr =
            "HTTP/1.0 200 OK\r\n"
            "Content-Type: text/html; charset=utf-8\r\n"
            "Content-Length: " + QByteArray::number(html.size()) + "\r\n\r\n";
        sock->write(hdr);
        sock->write(html);
        sock->flush();
        sock->disconnectFromHost();
    }
}

void MjpegStreamServer::onClientDisconnected()
{
    QTcpSocket *sock = qobject_cast<QTcpSocket *>(sender());
    if (!sock) return;
    if (m_streamClients.removeAll(sock) > 0) {
        emit clientCountChanged(m_streamClients.size());
    }
    sock->deleteLater();
}

void MjpegStreamServer::pushJpegFrame(const QByteArray &jpegBytes)
{
    if (jpegBytes.isEmpty()) return;
    m_lastJpeg = jpegBytes;
    if (m_streamClients.isEmpty()) return;

    QByteArray packet;
    packet.reserve(jpegBytes.size() + 128);
    packet.append("--frame\r\nContent-Type: image/jpeg\r\nContent-Length: ");
    packet.append(QByteArray::number(jpegBytes.size()));
    packet.append("\r\n\r\n");
    packet.append(jpegBytes);
    packet.append("\r\n");

    for (int i = m_streamClients.size() - 1; i >= 0; --i) {
        QTcpSocket *c = m_streamClients.at(i);
        if (c->state() == QAbstractSocket::ConnectedState && c->bytesToWrite() < 256 * 1024) {
            c->write(packet);
        }
    }
}
