#include "devicemanager.h"
#include <QDebug>
#include <QFileInfo>
#include <QDateTime>

DeviceManager::DeviceManager(QObject *parent)
    : QObject(parent)
    , m_nextIndex(0)
{
}

DeviceManager::~DeviceManager()
{
}

bool DeviceManager::loadCsvFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "Failed to open file:" << filePath;
        return false;
    }

    m_records.clear();
    m_nextIndex = 0;
    m_filePath = filePath;

    QTextStream in(&file);
    // Qt6 defaults to UTF-8, no need to set encoding

    int rowIndex = 0;
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;

        // Skip header row
        if (rowIndex == 0 && (line.contains("pid", Qt::CaseInsensitive) ||
                              line.contains("PID"))) {
            rowIndex++;
            continue;
        }

        QStringList fields = line.split(",");
        if (fields.size() >= 3) {
            QString status = fields.size() >= 4 ? fields[3].trimmed() : "";
            // 跳过状态包含"已取"的行
            if (status.contains("已取")) {
                rowIndex++;
                continue;
            }
            DeviceRecord record;
            record.pid = fields[0].trimmed();
            record.uid = fields[1].trimmed();
            record.authKey = fields[2].trimmed();
            record.status = status;
            record.rowIndex = rowIndex;
            m_records.append(record);
        }
        rowIndex++;
    }

    file.close();

    int availableCount = getAvailableCount();
    qDebug() << "Loaded" << m_records.size() << "records," << availableCount << "available";
    emit fileLoaded(m_records.size(), availableCount);

    return true;
}

bool DeviceManager::saveCsvFile(const QString &filePath)
{
    QFile file(filePath.isEmpty() ? m_filePath : filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qDebug() << "Failed to open file for writing:" << filePath;
        return false;
    }

    QTextStream out(&file);
    // Qt6 defaults to UTF-8, no need to set encoding

    // Write header
    out << "PID,UID,AuthKey,Status\n";

    // Write records
    for (const DeviceRecord &record : m_records) {
        out << record.pid << ","
            << record.uid << ","
            << record.authKey << ","
            << record.status << "\n";
    }

    file.close();
    qDebug() << "Saved" << m_records.size() << "records to" << file.fileName();
    return true;
}

bool DeviceManager::getNextDevice(DeviceRecord &record)
{
    for (int i = m_nextIndex; i < m_records.size(); ++i) {
        if (!m_records[i].status.startsWith("已取")) {
            record = m_records[i];
            m_nextIndex = i + 1;
            return true;
        }
    }
    return false;
}

bool DeviceManager::markDeviceTaken(const QString &uid)
{
    for (int i = 0; i < m_records.size(); ++i) {
        if (m_records[i].uid == uid) {
            // 获取当前时间
            QString currentTime = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
            m_records[i].status = "已取 " + currentTime;
            emit deviceTaken(uid, m_records[i].rowIndex);

            // Auto-save after marking
            if (!m_filePath.isEmpty()) {
                saveCsvFile(m_filePath);
            }
            return true;
        }
    }
    return false;
}

QVector<DeviceRecord> DeviceManager::getAvailableDevices() const
{
    QVector<DeviceRecord> available;
    for (const DeviceRecord &record : m_records) {
        if (!record.status.startsWith("已取")) {
            available.append(record);
        }
    }
    return available;
}

int DeviceManager::getAvailableCount() const
{
    int count = 0;
    for (const DeviceRecord &record : m_records) {
        if (!record.status.startsWith("已取")) {
            count++;
        }
    }
    return count;
}
