#include "rtspscanner.h"
#include <QNetworkInterface>
#include <QHostAddress>
#include <QUrl>
#include <QDebug>

// ==================== RTSPProbeTask ====================

RTSPProbeTask::RTSPProbeTask(const QString &ip, int port, RtspScanner *scanner)
    : m_ip(ip)
    , m_port(port)
    , m_scanner(scanner)
{
}

bool RTSPProbeTask::probeRTSP(const QString &fullUrl)
{
    QTcpSocket socket;
    socket.connectToHost(QUrl(fullUrl).host(), m_port);
    if (!socket.waitForConnected(500)) return false;  // 500ms timeout

    // Try DESCRIBE request to check if RTSP stream exists
    QString request = QString("DESCRIBE %1 RTSP/1.0\r\nCSeq: 1\r\nAccept: application/sdp\r\n\r\n").arg(fullUrl);
    socket.write(request.toUtf8());
    socket.waitForBytesWritten();
    socket.waitForReadyRead(1000);  // 1000ms wait

    QString response = QString::fromUtf8(socket.readAll());
    // Check for any RTSP response (200, 401, 404, etc.)
    if (response.contains("RTSP/1.0")) {
        qDebug() << "Found RTSP server at:" << fullUrl;
        return true;
    }

    return false;
}

void RTSPProbeTask::run()
{
    // Try /liveaudio/0 (main stream) path only
    // rtsp://192.168.3.161:9554/liveaudio/0 (main)
    // Each IP gets one channel, user can switch between main/sub streams
    QString url = QString("rtsp://%1:%2/liveaudio/0").arg(m_ip).arg(m_port);
    if (probeRTSP(url)) {
        int index = m_scanner->getNextIndex();
        emit m_scanner->rtspFound(url, index);
    }
}

// ==================== RtspScanner ====================

RtspScanner::RtspScanner(QObject *parent)
    : QObject(parent)
    , m_scanning(false)
    , m_port(9554)
    , m_foundCount(0)
    , m_totalToScan(0)
    , m_scannedCount(0)
    , m_nextIndex(0)
    , m_scanTimer(nullptr)
{
    m_threadPool.setMaxThreadCount(100);  // 100 threads for faster scanning
}

RtspScanner::~RtspScanner()
{
    stopScan();
}

int RtspScanner::getNextIndex()
{
    return m_nextIndex.fetchAndAddOrdered(1);
}

void RtspScanner::startScan(const QString &subnet, int port)
{
    if (m_scanning) {
        stopScan();
    }

    m_subnet = subnet;
    m_port = port;
    m_foundCount = 0;
    m_scannedCount.storeRelease(0);
    m_nextIndex.storeRelease(0);
    m_scanning = true;
    m_totalToScan = 254;

    // Create timer for continuous scanning
    m_scanTimer = new QTimer(this);
    connect(m_scanTimer, &QTimer::timeout, this, &RtspScanner::startScanRound);

    // Start first round immediately
    startScanRound();

    // Continue scanning every 10 seconds
    m_scanTimer->start(10000);

    qDebug() << "Starting continuous RTSP scan on subnet:" << subnet << "port:" << port;
}

void RtspScanner::startScanRound()
{
    if (!m_scanning) return;

    // Add LAN address tasks
    for (int i = 1; i <= 254; i++) {
        if (!m_scanning) break;
        QString ip = QString("%1.%2").arg(m_subnet).arg(i);
        auto task = new RTSPProbeTask(ip, m_port, this);
        m_threadPool.start(task);
    }
}

void RtspScanner::stopScan()
{
    m_scanning = false;
    if (m_scanTimer) {
        m_scanTimer->stop();
        m_scanTimer->deleteLater();
        m_scanTimer = nullptr;
    }
    m_threadPool.clear();
    m_threadPool.waitForDone();
    emit scanFinished(m_foundCount);
}

QString RtspScanner::getLocalSubnet()
{
    for (const auto &iface : QNetworkInterface::allInterfaces()) {
        if (iface.flags() & QNetworkInterface::IsUp &&
            !(iface.flags() & QNetworkInterface::IsLoopBack)) {
            for (const auto &entry : iface.addressEntries()) {
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol) {
                    QString ip = entry.ip().toString();
                    if (ip.startsWith("192.168.")) {
                        QStringList parts = ip.split(".");
                        if (parts.size() >= 3) {
                            return QString("%1.%2.%3").arg(parts[0]).arg(parts[1]).arg(parts[2]);
                        }
                    }
                }
            }
        }
    }
    return "192.168.31";
}
