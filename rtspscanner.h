/*
 * @Author: error: error: git config user.name & please set dead value or install git && error: git config user.email & please set dead value or install git & please set dead value or install git
 * @Date: 2026-04-01 00:12:18
 * @LastEditors: error: error: git config user.name & please set dead value or install git && error: git config user.email & please set dead value or install git & please set dead value or install git
 * @LastEditTime: 2026-04-02 12:59:11
 * @FilePath: \factory_ipc\rtspscanner.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#ifndef RTSPSCANNER_H
#define RTSPSCANNER_H

#include <QObject>
#include <QTcpSocket>
#include <QRunnable>
#include <QThreadPool>
#include <QString>
#include <QStringList>
#include <QMutex>
#include <QAtomicInteger>
#include <QTimer>

class RtspScanner;

// RTSP探测任务
class RTSPProbeTask : public QRunnable
{
public:
    RTSPProbeTask(const QString &ip, int port, RtspScanner *scanner);
    void run() override;

private:
    QString m_ip;
    int m_port;
    RtspScanner *m_scanner;
    bool probeRTSP(const QString &fullUrl);
};

class RtspScanner : public QObject
{
    Q_OBJECT

public:
    explicit RtspScanner(QObject *parent = nullptr);
    ~RtspScanner();

    // 开始扫描局域网RTSP服务
    void startScan(const QString &subnet = "192.168.31", int port = 9554);
    // 停止扫描
    void stopScan();
    // 是否正在扫描
    bool isScanning() const { return m_scanning; }
    // 获取下一个可用索引
    int getNextIndex();

signals:
    // 发现RTSP服务
    void rtspFound(const QString &url, int index);
    // 扫描完成
    void scanFinished(int foundCount);
    // 扫描进度
    void scanProgress(int current, int total);

private slots:
    void startScanRound();

private:
    QString getLocalSubnet();

    bool m_scanning;
    QString m_subnet;
    int m_port;
    int m_foundCount;
    int m_totalToScan;
    QAtomicInteger<int> m_scannedCount;
    QAtomicInteger<int> m_nextIndex;
    QMutex m_mutex;
    QThreadPool m_threadPool;
    QTimer *m_scanTimer;
};

#endif // RTSPSCANNER_H
