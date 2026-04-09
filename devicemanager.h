/*
 * @Author: error: error: git config user.name & please set dead value or install git && error: git config user.email & please set dead value or install git & please set dead value or install git
 * @Date: 2026-04-01 11:50:36
 * @LastEditors: error: error: git config user.name & please set dead value or install git && error: git config user.email & please set dead value or install git & please set dead value or install git
 * @LastEditTime: 2026-04-01 11:50:44
 * @FilePath: \factory_ipc\devicemanager.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#ifndef DEVICEMANAGER_H
#define DEVICEMANAGER_H

#include <QObject>
#include <QString>
#include <QVector>
#include <QFile>
#include <QTextStream>

struct DeviceRecord {
    QString pid;
    QString uid;
    QString authKey;
    QString status;  // "已取" or empty
    int rowIndex;
};

class DeviceManager : public QObject
{
    Q_OBJECT

public:
    explicit DeviceManager(QObject *parent = nullptr);
    ~DeviceManager();

    // 加载CSV文件（Excel可以保存为CSV格式）
    bool loadCsvFile(const QString &filePath);
    // 保存CSV文件
    bool saveCsvFile(const QString &filePath);
    // 获取下一个未取用的设备记录
    bool getNextDevice(DeviceRecord &record);
    // 标记设备为已取
    bool markDeviceTaken(const QString &uid);
    // 获取所有未取用的设备
    QVector<DeviceRecord> getAvailableDevices() const;
    // 获取文件路径
    QString getFilePath() const { return m_filePath; }
    // 获取记录总数
    int getTotalCount() const { return m_records.size(); }
    // 获取可用记录数
    int getAvailableCount() const;

signals:
    void fileLoaded(int total, int available);
    void deviceTaken(const QString &uid, int rowIndex);

private:
    QString m_filePath;
    QVector<DeviceRecord> m_records;
    int m_nextIndex;
};

#endif // DEVICEMANAGER_H
