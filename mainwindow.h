/*
 * @Author: error: error: git config user.name & please set dead value or install git && error: git config user.email & please set dead value or install git & please set dead value or install git
 * @Date: 2026-03-31 17:37:31
 * @LastEditors: error: error: git config user.name & please set dead value or install git && error: git config user.email & please set dead value or install git & please set dead value or install git
 * @LastEditTime: 2026-04-04 18:49:38
 * @FilePath: \factory_ipc\mainwindow.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QGridLayout>
#include <QPushButton>
#include <QLineEdit>
#include <QSpinBox>
#include <QGroupBox>
#include <QVector>
#include <QCheckBox>
#include <QLabel>
#include <QProgressBar>
#include <QComboBox>
#include <QTimer>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include "deviceserver.h"
#include "devicemanager.h"
#include <openssl/aes.h>

class VideoWidget;
class RtspScanner;
class DeviceServer;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onStartAll();
    void onStopAll();
    void onStreamCountChanged(int count);
    void onApplyLayout();
    void onGlobalAudioChanged(int state);
    void onChannelAudioChanged(int state, int index);
    void onScanRtsp();
    void onNetworkTypeChanged(int index);
    void onSendDevInfoTimer();
    void onRtspFound(const QString &url, int index);
    void onScanFinished(int foundCount);
    void onScanProgress(int current, int total);
    void onDeviceInfoReceived(const DeviceInfo &info);
    void onDeviceFound(const QString &ip, int channelIndex);
    void onLoadCsvFile();
    void onCsvFileLoaded(int total, int available);
    void onDeviceTaken(const QString &uid, int rowIndex);
    void onSendDeviceInfo(int index);
    void onSwitchStream(int index);
    void onDeviceConnected(const QString &ip);
    void onDeviceDisconnected(const QString &ip);
    void onDataReceived(const QString &ip, const QByteArray &data);
    void onModifyEncryption();
    void onDeleteEncryption(int index);

private:
    void setupUI();
    void setupGridLayout(int rows, int cols);
    void startAllStreams();
    void stopAllStreams();
    void updateDeviceRecordLabels();
    void sendDeviceInfoToDevice(int index);
    void updateDeviceStatus(int index, const QString &status);
    QString getLocalSubnet(bool isWireless);
    QString decodeBase64Uuid(const QString &base64Uuid);
    bool authenticateUser();

    // UI组件
    QWidget *m_centralWidget;
    QGridLayout *m_videoLayout;
    QGroupBox *m_controlGroup;
    QGridLayout *m_controlLayout;
    QSpinBox *m_rowsSpin;
    QSpinBox *m_colsSpin;
    QComboBox *m_networkTypeCombo;
    QLabel *m_subnetLabel;
    QPushButton *m_applyLayoutBtn;
    QPushButton *m_startAllBtn;
    QPushButton *m_stopAllBtn;
    QPushButton *m_scanBtn;
    QPushButton *m_loadCsvBtn;
    QPushButton *m_modifyEncryptionBtn;
    QCheckBox *m_audioCheck;
    QLabel *m_scanStatus;
    QLabel *m_csvStatus;
    QLabel *m_deviceStatus;
    QProgressBar *m_scanProgress;
    DeviceServer *m_deviceServer;
    DeviceManager *m_deviceManager;
    RtspScanner *m_scanner;
    QVector<QLineEdit*> m_urlEdits;
    QVector<QCheckBox*> m_audioChecks;
    QVector<QLabel*> m_deviceInfoLabels;
    QVector<QLabel*> m_deviceRecordLabels;
    QVector<QPushButton*> m_sendBtns;
    QVector<QPushButton*> m_deleteEncryptionBtns;
    QVector<QPushButton*> m_streamSwitchBtns;
    QVector<bool> m_isMainStream;
    QVector<VideoWidget*> m_videoWidgets;
    QVector<QString> m_deviceIps;  // 每个通道对应的设备IP
    QTimer *m_devInfoTimer;  // 定时发送getDevInfo的定时器
    bool m_isAuthenticated;  // 认证状态

    // 布局
    QWidget *m_videoContainer;
    QVBoxLayout *m_mainLayout;
};

#endif // MAINWINDOW_H
