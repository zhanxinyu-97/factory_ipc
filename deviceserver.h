#ifndef DEVICESERVER_H
#define DEVICESERVER_H

#include <QObject>
#include <QUdpSocket>
#include <QTimer>
#include <QMap>
#include <QJsonDocument>
#include <QJsonObject>

struct DeviceInfo {
    QString ip;
    QString wifiMac;
    QString ethMac;
    QString version;
    QString tuyaPid;
    QString tuyaUuid;
    QString itemModel;
    QString tag;
    QString osd;
    int channelIndex;
};

class DeviceServer : public QObject
{
    Q_OBJECT

public:
    explicit DeviceServer(QObject *parent = nullptr);
    ~DeviceServer();

    bool startServer();
    void stopServer();
    bool isRunning() const { return m_running; }

    // 发送数据到指定IP
    bool sendData(const QString &ip, const QByteArray &data, int port = 9968);
    // 检查指定IP是否有活动
    bool isDeviceActive(const QString &ip);
    // 获取设备最后活动时间
    qint64 getLastActivityTime(const QString &ip);

signals:
    void deviceInfoReceived(const DeviceInfo &info);
    void deviceFound(const QString &ip, int channelIndex);
    void deviceActive(const QString &ip);
    void deviceInactive(const QString &ip);
    void deviceConnected(const QString &ip);
    void deviceDisconnected(const QString &ip);
    void dataReceived(const QString &ip, const QByteArray &data);

private slots:
    void readPendingDatagrams();
    void checkDeviceTimeout();

private:
    void parseDeviceInfo(const QString &msg, const QString &senderIp);

    QUdpSocket *m_socket;
    bool m_running;
    int m_nextChannel;
    QMap<QString, DeviceInfo> m_knownDevices;
    QMap<QString, qint64> m_lastActivity;  // IP -> 最后活动时间
    QTimer *m_timeoutTimer;
};

#endif // DEVICESERVER_H
