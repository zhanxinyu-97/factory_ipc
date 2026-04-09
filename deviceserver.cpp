#include "deviceserver.h"
#include <QDebug>
#include <QNetworkDatagram>
#include <QDateTime>

DeviceServer::DeviceServer(QObject *parent)
    : QObject(parent)
    , m_socket(nullptr)
    , m_running(false)
    , m_nextChannel(0)
    , m_timeoutTimer(nullptr)
{
}

DeviceServer::~DeviceServer()
{
    stopServer();
}

bool DeviceServer::startServer()
{
    if (m_running) {
        return true;
    }

    m_socket = new QUdpSocket(this);

    // 绑定到任意可用端口（用于接收设备响应）
    if (!m_socket->bind(QHostAddress::Any)) {
        qDebug() << "Failed to bind UDP socket";
        delete m_socket;
        m_socket = nullptr;
        return false;
    }

    connect(m_socket, &QUdpSocket::readyRead, this, &DeviceServer::readPendingDatagrams);

    m_timeoutTimer = new QTimer(this);
    connect(m_timeoutTimer, &QTimer::timeout, this, &DeviceServer::checkDeviceTimeout);
    m_timeoutTimer->start(5000);  // 每5秒检查一次超时

    m_running = true;
    m_nextChannel = 0;
    m_knownDevices.clear();
    m_lastActivity.clear();

    qDebug() << "DeviceServer started on port" << m_socket->localPort();
    return true;
}

void DeviceServer::stopServer()
{
    m_running = false;

    if (m_timeoutTimer) {
        m_timeoutTimer->stop();
        m_timeoutTimer->deleteLater();
        m_timeoutTimer = nullptr;
    }

    if (m_socket) {
        m_socket->close();
        m_socket->deleteLater();
        m_socket = nullptr;
    }

    qDebug() << "DeviceServer stopped";
}

bool DeviceServer::sendData(const QString &ip, const QByteArray &data, int port)
{
    if (!m_socket || !m_running) {
        qDebug() << "Socket not ready";
        return false;
    }

    QHostAddress destAddr(ip);
    qint64 bytesSent = m_socket->writeDatagram(data, destAddr, port);
    if (bytesSent > 0) {
        qDebug() << "Sent" << bytesSent << "bytes to" << ip << ":" << port;
        return true;
    }
    return false;
}

bool DeviceServer::isDeviceActive(const QString &ip)
{
    if (!m_lastActivity.contains(ip)) {
        return false;
    }

    qint64 lastTime = m_lastActivity[ip];
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    return (currentTime - lastTime) < 30000;  // 30秒内有活动
}

qint64 DeviceServer::getLastActivityTime(const QString &ip)
{
    return m_lastActivity.value(ip, 0);
}

void DeviceServer::readPendingDatagrams()
{
    while (m_socket && m_socket->hasPendingDatagrams()) {
        QNetworkDatagram datagram = m_socket->receiveDatagram();
        QString msg = QString::fromUtf8(datagram.data());
        QString senderIp = datagram.senderAddress().toString();
        quint16 senderPort = datagram.senderPort();

        // 移除IPv6前缀
        if (senderIp.startsWith("::ffff:")) {
            senderIp = senderIp.mid(7);
        }

        qDebug() << "Received from" << senderIp << ":" << senderPort << ":" << msg;

        // 更新最后活动时间
        m_lastActivity[senderIp] = QDateTime::currentMSecsSinceEpoch();

        emit dataReceived(senderIp, datagram.data());

        // 尝试解析JSON
        parseDeviceInfo(msg, senderIp);
    }
}

void DeviceServer::checkDeviceTimeout()
{
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    QStringList inactiveDevices;

    for (auto it = m_lastActivity.begin(); it != m_lastActivity.end(); ++it) {
        if ((currentTime - it.value()) > 30000) {  // 30秒超时
            inactiveDevices.append(it.key());
        }
    }

    for (const QString &ip : inactiveDevices) {
        qDebug() << "Device inactive:" << ip;
        m_lastActivity.remove(ip);
        emit deviceInactive(ip);
    }
}

void DeviceServer::parseDeviceInfo(const QString &msg, const QString &senderIp)
{
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(msg.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError) {
        return;
    }

    QJsonObject obj = doc.object();
    if (!obj.contains("CMD")) {
        return;
    }

    QString cmd = obj["CMD"].toString();
    if (cmd != "search") {
        return;
    }

    DeviceInfo info;
    info.ip = obj["IP"].toString();
    info.wifiMac = obj["WIFI_MAC"].toString();
    info.ethMac = obj["ETH_MAC"].toString();
    info.version = obj["VERSION"].toString();
    info.tuyaPid = obj["TUYA_PID"].toString();
    info.tuyaUuid = obj["TUYA_UUID"].toString();
    info.itemModel = obj["ITEM_MODEL"].toString();
    info.tag = obj["TAG"].toString();
    info.osd = obj["OSD"].toString();

    // 使用发送者IP
    if (info.ip.isEmpty()) {
        info.ip = senderIp;
    }

    // 检查是否已知设备
    QString deviceKey = info.tuyaUuid.isEmpty() ? info.ip : info.tuyaUuid;
    if (!m_knownDevices.contains(deviceKey)) {
        info.channelIndex = m_nextChannel++;
        m_knownDevices[deviceKey] = info;

        qDebug() << "New device found:" << info.ip << "UUID:" << info.tuyaUuid;
        emit deviceInfoReceived(info);
        emit deviceFound(info.ip, info.channelIndex);
    }

    emit deviceActive(senderIp);
}
