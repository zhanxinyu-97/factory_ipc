#include "mainwindow.h"
#include "videowidget.h"
#include "rtspscanner.h"
#include <QVBoxLayout>
#include <QTimer>
#include <QHBoxLayout>
#include <QLabel>
#include <QDebug>
#include <QMessageBox>
#include <QProgressBar>
#include <QFileDialog>
#include <QUdpSocket>
#include <QNetworkInterface>
#include <QByteArray>
#include "aes.h"

// AES密钥（与设备端完全一致）
static const unsigned char AES_ENCRYPTION_KEY[16] = {
    0x4b, 0x70, 0xf5, 0xa6, 0x2e, 0xfe, 0xd2, 0xa6,
    0xab, 0xf7, 0x15, 0x98, 0x09, 0xcf, 0x7f, 0x3f
};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_scanner(nullptr)
    , m_deviceManager(nullptr)
    , m_isAuthenticated(false)
{
    setWindowTitle("RTSP 多路显示服务器");
    resize(1200, 800);
    setupUI();
}

MainWindow::~MainWindow()
{
    stopAllStreams();
    if (m_scanner) {
        m_scanner->stopScan();
        delete m_scanner;
    }
}

void MainWindow::setupUI()
{
    // 创建中心部件
    m_centralWidget = new QWidget(this);
    setCentralWidget(m_centralWidget);

    m_mainLayout = new QVBoxLayout(m_centralWidget);

    // 控制面板
    m_controlGroup = new QGroupBox("控制面板", this);
    m_controlLayout = new QGridLayout(m_controlGroup);

    // 行数设置
    m_controlLayout->addWidget(new QLabel("行数:"), 0, 0);
    m_rowsSpin = new QSpinBox(this);
    m_rowsSpin->setRange(1, 4);
    m_rowsSpin->setValue(2);
    m_controlLayout->addWidget(m_rowsSpin, 0, 1);

    // 列数设置
    m_controlLayout->addWidget(new QLabel("列数:"), 0, 2);
    m_colsSpin = new QSpinBox(this);
    m_colsSpin->setRange(1, 4);
    m_colsSpin->setValue(2);
    m_controlLayout->addWidget(m_colsSpin, 0, 3);

    // 网络类型选择
    m_controlLayout->addWidget(new QLabel("网络类型:"), 0, 4);
    m_networkTypeCombo = new QComboBox(this);
    m_networkTypeCombo->addItem("请选择网络类型");
    m_networkTypeCombo->addItem("有线网络");
    m_networkTypeCombo->addItem("无线网络");
    m_networkTypeCombo->setFixedWidth(120);
    m_controlLayout->addWidget(m_networkTypeCombo, 0, 5);

    // 网段显示标签
    m_subnetLabel = new QLabel("网段: 未选择", this);
    m_subnetLabel->setFixedWidth(150);
    m_controlLayout->addWidget(m_subnetLabel, 0, 6);

    // 加载CSV按钮
    m_loadCsvBtn = new QPushButton("加载设备表", this);
    m_controlLayout->addWidget(m_loadCsvBtn, 0, 7);

    // 应用布局按钮
    m_applyLayoutBtn = new QPushButton("应用布局", this);
    m_controlLayout->addWidget(m_applyLayoutBtn, 0, 8);

    // 扫描RTSP按钮
    m_scanBtn = new QPushButton("扫描RTSP", this);
    m_controlLayout->addWidget(m_scanBtn, 0, 9);

    // 全部开始按钮
    m_startAllBtn = new QPushButton("全部开始", this);
    m_controlLayout->addWidget(m_startAllBtn, 0, 10);

    // 全部停止按钮
    m_stopAllBtn = new QPushButton("全部停止", this);
    m_controlLayout->addWidget(m_stopAllBtn, 0, 11);

    // 音频总开关
    m_audioCheck = new QCheckBox("启用音频", this);
    m_audioCheck->setChecked(false);
    m_controlLayout->addWidget(m_audioCheck, 0, 12);

    // 修改加密按钮
    m_modifyEncryptionBtn = new QPushButton("修改加密", this);
    m_modifyEncryptionBtn->setStyleSheet("QPushButton { background-color: #ff6b6b; color: white; font-weight: bold; }");
    m_controlLayout->addWidget(m_modifyEncryptionBtn, 0, 13);

    // 扫描状态标签
    m_scanStatus = new QLabel("就绪", this);
    m_controlLayout->addWidget(m_scanStatus, 1, 0, 1, 4);

    // CSV状态标签
    m_csvStatus = new QLabel("未加载设备表", this);
    m_controlLayout->addWidget(m_csvStatus, 1, 4, 1, 4);

    // 扫描进度条
    m_scanProgress = new QProgressBar(this);
    m_scanProgress->setVisible(false);
    m_controlLayout->addWidget(m_scanProgress, 1, 8, 1, 4);

    // 设备状态标签
    m_deviceStatus = new QLabel("设备监听: 端口9968", this);
    m_controlLayout->addWidget(m_deviceStatus, 2, 0, 1, 12);

    m_mainLayout->addWidget(m_controlGroup);

    // 视频容器
    m_videoContainer = new QWidget(this);
    m_videoLayout = new QGridLayout(m_videoContainer);
    m_videoLayout->setSpacing(2);
    m_videoLayout->setContentsMargins(0, 0, 0, 0);

    m_mainLayout->addWidget(m_videoContainer, 1);

    // 连接信号槽
    connect(m_applyLayoutBtn, &QPushButton::clicked, this, &MainWindow::onApplyLayout);
    connect(m_startAllBtn, &QPushButton::clicked, this, &MainWindow::onStartAll);
    connect(m_stopAllBtn, &QPushButton::clicked, this, &MainWindow::onStopAll);
    connect(m_scanBtn, &QPushButton::clicked, this, &MainWindow::onScanRtsp);
    connect(m_loadCsvBtn, &QPushButton::clicked, this, &MainWindow::onLoadCsvFile);
    connect(m_audioCheck, &QCheckBox::stateChanged, this, &MainWindow::onGlobalAudioChanged);
    connect(m_networkTypeCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onNetworkTypeChanged);
    connect(m_modifyEncryptionBtn, &QPushButton::clicked, this, &MainWindow::onModifyEncryption);

    // 初始化扫描器
    m_scanner = new RtspScanner(this);
    connect(m_scanner, &RtspScanner::rtspFound, this, &MainWindow::onRtspFound);
    connect(m_scanner, &RtspScanner::scanFinished, this, &MainWindow::onScanFinished);
    connect(m_scanner, &RtspScanner::scanProgress, this, &MainWindow::onScanProgress);

    // 初始化设备服务器
    m_deviceServer = new DeviceServer(this);
    connect(m_deviceServer, &DeviceServer::deviceInfoReceived, this, &MainWindow::onDeviceInfoReceived);
    connect(m_deviceServer, &DeviceServer::deviceFound, this, &MainWindow::onDeviceFound);
    connect(m_deviceServer, &DeviceServer::deviceConnected, this, &MainWindow::onDeviceConnected);
    connect(m_deviceServer, &DeviceServer::deviceDisconnected, this, &MainWindow::onDeviceDisconnected);
    connect(m_deviceServer, &DeviceServer::dataReceived, this, &MainWindow::onDataReceived);
    m_deviceServer->startServer();

    // 初始化设备管理器
    m_deviceManager = new DeviceManager(this);
    connect(m_deviceManager, &DeviceManager::fileLoaded, this, &MainWindow::onCsvFileLoaded);
    connect(m_deviceManager, &DeviceManager::deviceTaken, this, &MainWindow::onDeviceTaken);

    // 初始化getDevInfo定时器
    m_devInfoTimer = new QTimer(this);
    connect(m_devInfoTimer, &QTimer::timeout, this, &MainWindow::onSendDevInfoTimer);

    // 初始化默认布局
    onApplyLayout();
}

void MainWindow::setupGridLayout(int rows, int cols)
{
    // 清除现有组件
    qDeleteAll(m_videoWidgets);
    m_videoWidgets.clear();
    m_urlEdits.clear();
    m_audioChecks.clear();
    m_deviceInfoLabels.clear();
    m_deviceRecordLabels.clear();
    m_sendBtns.clear();
    m_deleteEncryptionBtns.clear();
    m_streamSwitchBtns.clear();
    m_isMainStream.clear();
    m_deviceIps.clear();

    // 清除布局中的所有组件
    QLayoutItem *item;
    while ((item = m_videoLayout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }

    int totalCells = rows * cols;
    m_videoWidgets.reserve(totalCells);
    m_urlEdits.reserve(totalCells);
    m_audioChecks.reserve(totalCells);
    m_deviceInfoLabels.reserve(totalCells);
    m_deviceRecordLabels.reserve(totalCells);
    m_sendBtns.reserve(totalCells);
    m_deleteEncryptionBtns.reserve(totalCells);
    m_streamSwitchBtns.reserve(totalCells);
    m_isMainStream.reserve(totalCells);
    for (int i = 0; i < totalCells; ++i) {
        m_deviceIps.append("");  // 初始化空IP
    }

    for (int i = 0; i < totalCells; ++i) {
        // 创建单元容器（带蓝色边框）
        QGroupBox *unitBox = new QGroupBox(QString("通道 %1").arg(i + 1), this);
        unitBox->setStyleSheet("QGroupBox { border: 2px solid blue; border-radius: 5px; margin-top: 10px; } "
                               "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; color: blue; }");

        // 创建单元内部布局
        QHBoxLayout *unitLayout = new QHBoxLayout(unitBox);
        unitLayout->setContentsMargins(5, 10, 5, 5);
        unitLayout->setSpacing(10);

        // 左边：信息和按键窗口
        QVBoxLayout *leftLayout = new QVBoxLayout();
        leftLayout->setSpacing(3);

        // URL输入框
        QLineEdit *urlEdit = new QLineEdit(this);
        urlEdit->setPlaceholderText(QString("rtsp://192.168.x.%1:9554/liveaudio/0").arg(i + 1));
        m_urlEdits.append(urlEdit);
        leftLayout->addWidget(urlEdit);

        // 音频开关
        QCheckBox *audioCheck = new QCheckBox("启用音频", this);
        audioCheck->setChecked(false);
        audioCheck->setEnabled(m_audioCheck->isChecked());
        m_audioChecks.append(audioCheck);
        connect(audioCheck, &QCheckBox::stateChanged, [this, i](int state) {
            onChannelAudioChanged(state, i);
        });
        leftLayout->addWidget(audioCheck);

        // 按钮区域
        QHBoxLayout *buttonLayout = new QHBoxLayout();
        buttonLayout->setSpacing(5);

        // 加密发送按钮
        QPushButton *sendBtn = new QPushButton("加密发送", this);
        sendBtn->setFixedHeight(30);
        sendBtn->setEnabled(false);
        connect(sendBtn, &QPushButton::clicked, [this, i]() {
            onSendDeviceInfo(i);
        });
        m_sendBtns.append(sendBtn);
        buttonLayout->addWidget(sendBtn);

        // 删除加密按钮（初始隐藏）
        QPushButton *deleteEncryptionBtn = new QPushButton("删除加密", this);
        deleteEncryptionBtn->setFixedHeight(30);
        deleteEncryptionBtn->setStyleSheet("QPushButton { border: 2px solid red; color: red; }");
        deleteEncryptionBtn->setVisible(m_isAuthenticated);
        connect(deleteEncryptionBtn, &QPushButton::clicked, [this, i]() {
            onDeleteEncryption(i);
        });
        m_deleteEncryptionBtns.append(deleteEncryptionBtn);
        buttonLayout->addWidget(deleteEncryptionBtn);

        // 主/子码流切换按钮
        QPushButton *streamSwitchBtn = new QPushButton("切换子码流", this);
        streamSwitchBtn->setFixedHeight(30);
        m_streamSwitchBtns.append(streamSwitchBtn);
        m_isMainStream.append(true);  // 默认主码流
        connect(streamSwitchBtn, &QPushButton::clicked, [this, i]() {
            onSwitchStream(i);
        });
        buttonLayout->addWidget(streamSwitchBtn);

        leftLayout->addLayout(buttonLayout);

        // 设备记录标签
        QLabel *deviceRecordLabel = new QLabel("未分配", this);
        deviceRecordLabel->setStyleSheet("color: gray; font-size: 10px;");
        deviceRecordLabel->setWordWrap(true);
        m_deviceRecordLabels.append(deviceRecordLabel);
        leftLayout->addWidget(deviceRecordLabel);

        // 设备信息标签（左下方）
        QLabel *deviceInfoLabel = new QLabel("等待设备...", this);
        deviceInfoLabel->setStyleSheet("color: black; font-size: 11px; text-align: left; background-color: #f0f0f0; padding: 5px; border: 1px solid #ccc;");
        deviceInfoLabel->setWordWrap(true);
        deviceInfoLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        deviceInfoLabel->setMinimumHeight(100);  // 设置最小高度
        m_deviceInfoLabels.append(deviceInfoLabel);
        leftLayout->addWidget(deviceInfoLabel, 1);  // 占据剩余空间

        unitLayout->addLayout(leftLayout);

        // 右边：视频窗口（缩小20%）
        VideoWidget *videoWidget = new VideoWidget(this);
        videoWidget->setMinimumSize(192, 144);  // 从240x180缩小到192x144
        videoWidget->enableAudio(false);
        m_videoWidgets.append(videoWidget);
        unitLayout->addWidget(videoWidget, 2);  // 视频窗口占2份空间

        // 计算行列位置
        int row = i / cols;
        int col = i % cols;

        // 添加到主布局
        m_videoLayout->addWidget(unitBox, row, col);
    }

    // 更新设备记录标签
    updateDeviceRecordLabels();
}

void MainWindow::updateDeviceRecordLabels()
{
    if (!m_deviceManager) return;

    QVector<DeviceRecord> available = m_deviceManager->getAvailableDevices();

    for (int i = 0; i < m_deviceRecordLabels.size(); ++i) {
        if (i < available.size()) {
            const DeviceRecord &record = available[i];
            QString text = QString("PID: %1\nUID: %2\nKey: %3").arg(record.pid).arg(record.uid).arg(record.authKey);
            m_deviceRecordLabels[i]->setText(text);
            m_deviceRecordLabels[i]->setStyleSheet("color: blue; font-size: 10px;");
            m_sendBtns[i]->setEnabled(true);
        } else {
            m_deviceRecordLabels[i]->setText("未分配");
            m_deviceRecordLabels[i]->setStyleSheet("color: gray; font-size: 10px;");
            m_sendBtns[i]->setEnabled(false);
        }
    }
}

void MainWindow::startAllStreams()
{
    for (int i = 0; i < m_videoWidgets.size(); ++i) {
        QString url = m_urlEdits[i]->text();
        if (url.isEmpty()) {
            continue;
        }
        bool channelAudio = m_audioCheck->isChecked() && m_audioChecks[i]->isChecked();
        m_videoWidgets[i]->enableAudio(channelAudio);
        m_videoWidgets[i]->playStream(url);
    }
}

void MainWindow::stopAllStreams()
{
    for (VideoWidget *widget : m_videoWidgets) {
        widget->stopStream();
    }
}

void MainWindow::onStartAll()
{
    startAllStreams();
}

void MainWindow::onStopAll()
{
    stopAllStreams();
}

void MainWindow::onStreamCountChanged(int count)
{
    Q_UNUSED(count);
}

void MainWindow::onApplyLayout()
{
    int rows = m_rowsSpin->value();
    int cols = m_colsSpin->value();
    setupGridLayout(rows, cols);
}

void MainWindow::onGlobalAudioChanged(int state)
{
    bool enabled = (state == Qt::Checked);

    for (QCheckBox *check : m_audioChecks) {
        check->setEnabled(enabled);
        if (!enabled) {
            check->setChecked(false);
        }
    }

    for (int i = 0; i < m_videoWidgets.size(); ++i) {
        bool channelAudio = enabled && m_audioChecks[i]->isChecked();
        m_videoWidgets[i]->setAudioEnabled(channelAudio);
    }
}

void MainWindow::onChannelAudioChanged(int state, int index)
{
    if (index < 0 || index >= m_videoWidgets.size()) return;

    bool globalEnabled = m_audioCheck->isChecked();
    bool channelEnabled = (state == Qt::Checked);
    m_videoWidgets[index]->setAudioEnabled(globalEnabled && channelEnabled);
}

// 网络类型选择改变
void MainWindow::onNetworkTypeChanged(int index)
{
    if (index == 0) {
        // 未选择
        m_subnetLabel->setText("网段: 未选择");
        return;
    }

    bool isWireless = (index == 2);  // 1=有线, 2=无线
    QString subnet = getLocalSubnet(isWireless);

    if (subnet.isEmpty()) {
        m_subnetLabel->setText("网段: 未找到");
        QMessageBox::warning(this, tr("警告"),
            isWireless ? tr("未找到无线网卡，请检查网络连接") : tr("未找到有线网卡，请检查网络连接"));
        return;
    }

    m_subnetLabel->setText(QString("网段: %1").arg(subnet));

    // 自动开始扫描
    if (m_scanner->isScanning()) {
        m_scanner->stopScan();
    }

    m_scanBtn->setText("停止扫描");
    m_scanStatus->setText("正在扫描局域网RTSP服务...");
    m_scanProgress->setVisible(true);
    m_scanProgress->setRange(0, 254);
    m_scanProgress->setValue(0);

    // 清空现有URL
    for (QLineEdit *edit : m_urlEdits) {
        edit->clear();
    }

    m_scanner->startScan(subnet);
}

// 获取本地网卡网段
QString MainWindow::getLocalSubnet(bool isWireless)
{
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        // 跳过回环和未启用的接口
        if (!(iface.flags() & QNetworkInterface::IsUp) ||
            (iface.flags() & QNetworkInterface::IsLoopBack)) {
            continue;
        }

        // 判断是有线还是无线
        QString name = iface.humanReadableName().toLower();
        bool isWifi = name.contains("wireless") || name.contains("wifi") ||
                      name.contains("wlan") || name.contains("wi-fi");
        bool isEthernet = name.contains("ethernet") || name.contains("以太网") ||
                         name.contains("local area connection") || name.contains("lan");

        // 根据选择的类型过滤
        if (isWireless && !isWifi) continue;
        if (!isWireless && !isEthernet) continue;

        // 获取IPv4地址
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol) {
                QString ip = entry.ip().toString();
                // 排除回环地址和APIPA地址
                if (!ip.startsWith("127.") && !ip.startsWith("169.254.")) {
                    QStringList parts = ip.split(".");
                    if (parts.size() >= 3) {
                        return QString("%1.%2.%3").arg(parts[0]).arg(parts[1]).arg(parts[2]);
                    }
                }
            }
        }
    }
    return "";
}

// 扫描RTSP
void MainWindow::onScanRtsp()
{
    if (m_scanner->isScanning()) {
        m_scanner->stopScan();
        m_scanBtn->setText("扫描RTSP");
        m_scanStatus->setText("扫描已停止");
        m_scanProgress->setVisible(false);
        return;
    }

    // 检查是否已选择网络类型
    int networkType = m_networkTypeCombo->currentIndex();
    if (networkType == 0) {
        QMessageBox::warning(this, tr("警告"), tr("请先选择网络类型（有线或无线）"));
        return;
    }

    bool isWireless = (networkType == 2);
    QString subnet = getLocalSubnet(isWireless);

    if (subnet.isEmpty()) {
        QMessageBox::warning(this, tr("警告"),
            isWireless ? tr("未找到无线网卡，请检查网络连接") : tr("未找到有线网卡，请检查网络连接"));
        return;
    }

    m_scanBtn->setText("停止扫描");
    m_scanStatus->setText("正在扫描局域网RTSP服务...");
    m_scanProgress->setVisible(true);
    m_scanProgress->setRange(0, 254);
    m_scanProgress->setValue(0);

    // 清空现有URL
    for (QLineEdit *edit : m_urlEdits) {
        edit->clear();
    }

    m_scanner->startScan(subnet);
}

void MainWindow::onRtspFound(const QString &url, int index)
{
    // 检查URL是否已经存在于某个通道中，避免重复填充
    for (int i = 0; i < m_urlEdits.size(); ++i) {
        if (m_urlEdits[i]->text() == url) {
            qDebug() << "URL already exists in channel" << i + 1 << ":" << url;
            return;  // URL已存在，不重复填充
        }
    }

    // 从新URL中提取IP地址
    QString newIp;
    QUrl newRtspUrl(url);
    if (newRtspUrl.isValid()) {
        newIp = newRtspUrl.host();
    }

    // 检查是否是同一设备的不同码流（避免同一设备的主/子码流占用两个通道）
    if (!newIp.isEmpty()) {
        for (int i = 0; i < m_deviceIps.size(); ++i) {
            if (m_deviceIps[i] == newIp && !m_urlEdits[i]->text().isEmpty()) {
                qDebug() << "Device" << newIp << "already exists in channel" << i + 1
                         << ", skipping duplicate stream:" << url;
                return;  // 同一设备已存在，不添加新通道
            }
        }
    }

    // 找到第一个空闲的通道
    int targetIndex = -1;
    for (int i = 0; i < m_urlEdits.size(); ++i) {
        if (m_urlEdits[i]->text().isEmpty()) {
            targetIndex = i;
            break;
        }
    }

    // 如果没有空闲通道，使用传入的index（但要确保有效）
    if (targetIndex < 0) {
        if (index >= 0 && index < m_urlEdits.size()) {
            targetIndex = index;
        } else {
            qDebug() << "No available channel for URL:" << url;
            return;
        }
    }

    // 自动填充URL到对应的输入框
    m_urlEdits[targetIndex]->setText(url);
    m_scanStatus->setText(QString("发现RTSP: %1 (通道%2)").arg(url).arg(targetIndex + 1));

    // 自动播放该通道
    if (targetIndex < m_videoWidgets.size()) {
        bool channelAudio = m_audioCheck->isChecked() &&
                           (targetIndex < m_audioChecks.size()) &&
                           m_audioChecks[targetIndex]->isChecked();
        m_videoWidgets[targetIndex]->enableAudio(channelAudio);
        m_videoWidgets[targetIndex]->playStream(url);
        qDebug() << "Auto playing stream on channel" << targetIndex + 1 << ":" << url;
    }

    if (!newIp.isEmpty()) {
        // 记录设备IP
        if (targetIndex < m_deviceIps.size()) {
            m_deviceIps[targetIndex] = newIp;
        }

        // 向设备发送UDP消息（参考用户提供的demo）
        QByteArray searchData = "search";
        if (m_deviceServer->sendData(newIp, searchData, 9968)) {
            qDebug() << "Sent search message to" << newIp << ":9968";
            m_deviceStatus->setText(QString("已发送搜索消息到 %1").arg(newIp));
        } else {
            qDebug() << "Failed to send search message to" << newIp;
        }

        // 启动getDevInfo定时器（如果还没启动）
        if (!m_devInfoTimer->isActive()) {
            m_devInfoTimer->start(10000);  // 每10秒发送一次
            qDebug() << "Started getDevInfo timer";
        }
    }
}

void MainWindow::onScanFinished(int foundCount)
{
    m_scanBtn->setText("扫描RTSP");
    m_scanProgress->setVisible(false);

    if (foundCount > 0) {
        m_scanStatus->setText(QString("扫描完成，发现 %1 个RTSP服务").arg(foundCount));
    } else {
        m_scanStatus->setText("扫描完成，未发现RTSP服务");
    }
}

void MainWindow::onScanProgress(int current, int total)
{
    m_scanProgress->setRange(0, total);
    m_scanProgress->setValue(current);
    m_scanStatus->setText(QString("正在扫描: %1/%2").arg(current).arg(total));
}

void MainWindow::onDeviceInfoReceived(const DeviceInfo &info)
{
    qDebug() << "Device info received:" << info.ip << "UUID:" << info.tuyaUuid;
    m_deviceStatus->setText(QString("收到设备: %1 (UUID: %2)").arg(info.ip).arg(info.tuyaUuid));
}

void MainWindow::onDeviceFound(const QString &ip, int channelIndex)
{
    qDebug() << "Device found:" << ip << "Channel:" << channelIndex;

    if (channelIndex >= 0 && channelIndex < m_deviceInfoLabels.size()) {
        // 自动填充RTSP URL
        QString url = QString("rtsp://%1:9554/liveaudio/0").arg(ip);
        if (channelIndex < m_urlEdits.size()) {
            m_urlEdits[channelIndex]->setText(url);
        }

        // 记录设备IP
        if (channelIndex < m_deviceIps.size()) {
            m_deviceIps[channelIndex] = ip;
        }

        // 更新设备信息标签
        QString infoText = QString("IP: %1\n通道: %2").arg(ip).arg(channelIndex);
        m_deviceInfoLabels[channelIndex]->setText(infoText);
        m_deviceInfoLabels[channelIndex]->setStyleSheet("color: green; font-size: 10px;");
    }

    m_deviceStatus->setText(QString("设备已连接: %1 (通道%2)").arg(ip).arg(channelIndex + 1));
}

// 加载CSV文件
void MainWindow::onLoadCsvFile()
{
    QString filePath = QFileDialog::getOpenFileName(this,
        tr("选择设备表格"), "", tr("CSV Files (*.csv);;Excel Files (*.xlsx);;All Files (*)"));

    if (filePath.isEmpty()) {
        return;
    }

    // Check if it's an xlsx file
    if (filePath.endsWith(".xlsx", Qt::CaseInsensitive)) {
        QMessageBox::information(this, tr("提示"),
            tr("当前不支持.xlsx格式，请在Excel中将文件另存为CSV格式后再加载。\n\n"
               "保存方法：文件 → 另存为 → 选择CSV(逗号分隔)格式"));
        return;
    }

    if (m_deviceManager->loadCsvFile(filePath)) {
        QMessageBox::information(this, tr("成功"), tr("设备表加载成功!"));
    } else {
        QMessageBox::warning(this, tr("错误"), tr("无法加载设备表文件!"));
    }
}

void MainWindow::onCsvFileLoaded(int total, int available)
{
    m_csvStatus->setText(QString("设备表: 共%1条, 可用%2条").arg(total).arg(available));
    updateDeviceRecordLabels();
}

void MainWindow::onDeviceTaken(const QString &uid, int rowIndex)
{
    qDebug() << "Device taken:" << uid << "Row:" << rowIndex;
    updateDeviceRecordLabels();
    m_csvStatus->setText(QString("设备表: 共%1条, 可用%2条").arg(m_deviceManager->getTotalCount()).arg(m_deviceManager->getAvailableCount()));
}

// 加密发送按钮点击
void MainWindow::onSendDeviceInfo(int index)
{
    sendDeviceInfoToDevice(index);
}

// 发送设备信息到设备端
void MainWindow::sendDeviceInfoToDevice(int index)
{
    // 获取当前通道的设备记录
    if (index >= m_deviceRecordLabels.size()) {
        QMessageBox::warning(this, tr("错误"), tr("当前通道没有可用的设备记录"));
        return;
    }

    // 获取设备信息
    QVector<DeviceRecord> available = m_deviceManager->getAvailableDevices();
    if (index >= available.size()) {
        QMessageBox::warning(this, tr("错误"), tr("当前通道没有分配设备"));
        return;
    }

    const DeviceRecord &record = available[index];

    // 获取设备IP地址
    QString deviceIp;
    if (index < m_deviceIps.size() && !m_deviceIps[index].isEmpty()) {
        deviceIp = m_deviceIps[index];
    } else if (index < m_deviceInfoLabels.size()) {
        QString infoText = m_deviceInfoLabels[index]->text();
        // 解析IP地址
        if (infoText.contains("IP:")) {
            QStringList parts = infoText.split("\n");
            for (const QString &part : parts) {
                if (part.startsWith("IP:")) {
                    deviceIp = part.mid(3).trimmed();
                    break;
                }
            }
        }
    }

        if (deviceIp.isEmpty()) {
            // 如果没有设备IP，使用当前选择的网段的第一个IP
            int networkType = m_networkTypeCombo->currentIndex();
            if (networkType > 0) {
                bool isWireless = (networkType == 2);
                QString subnet = getLocalSubnet(isWireless);
                if (!subnet.isEmpty()) {
                    deviceIp = subnet + ".1";
                } else {
                    deviceIp = "192.168.1.1";
                }
            } else {
                deviceIp = "192.168.1.1";
            }
        }

    // 构建发送数据 - 按照用户要求的格式
    // 格式: uid="xx",pid="xx",authkey="xx"
    QString jsonData = QString("uid=\"%1\",pid=\"%2\",authkey=\"%3\"")
                           .arg(record.uid)
                           .arg(record.pid)
                           .arg(record.authKey);

    // 使用DeviceServer发送UDP数据到当前通道的设备IP
    if (m_deviceServer->sendData(deviceIp, jsonData.toUtf8(), 9968)) {
        qDebug() << "Sent device info to" << deviceIp << ":" << jsonData;
        m_deviceStatus->setText(QString("已发送设备信息到 %1: UID=%2, PID=%3").arg(deviceIp).arg(record.uid).arg(record.pid));

        // 标记为已取
        m_deviceManager->markDeviceTaken(record.uid);
    } else {
        qDebug() << "Failed to send device info to" << deviceIp;
        QMessageBox::warning(this, tr("发送失败"), tr("无法发送设备信息到 %1").arg(deviceIp));
    }
}

// 主/子码流切换
void MainWindow::onSwitchStream(int index)
{
    if (index < 0 || index >= m_urlEdits.size()) return;

    QString currentUrl = m_urlEdits[index]->text();
    if (currentUrl.isEmpty()) {
        QMessageBox::warning(this, tr("错误"), tr("当前通道没有RTSP URL"));
        return;
    }

    // 切换主/子码流
    QString newUrl;
    if (m_isMainStream[index]) {
        // 从主码流切换到子码流
        newUrl = currentUrl.replace("/liveaudio/0", "/liveaudio/1");
        m_streamSwitchBtns[index]->setText("切换主码流");
        m_isMainStream[index] = false;
    } else {
        // 从子码流切换到主码流
        newUrl = currentUrl.replace("/liveaudio/1", "/liveaudio/0");
        m_streamSwitchBtns[index]->setText("切换子码流");
        m_isMainStream[index] = true;
    }

    // 更新URL
    m_urlEdits[index]->setText(newUrl);

    // 如果正在播放，重新播放
    if (m_videoWidgets[index]->isPlaying()) {
        m_videoWidgets[index]->stopStream();
        m_videoWidgets[index]->playStream(newUrl);
    }

    qDebug() << "Switched stream for channel" << index + 1 << "to" << newUrl;
}

void MainWindow::onDataReceived(const QString &ip, const QByteArray &data)
{
    // 处理接收到的数据
    QString msg = QString::fromUtf8(data);
    qDebug() << "Data received from" << ip << ":" << msg;

    // 查找对应的通道
    int channelIndex = -1;
    for (int i = 0; i < m_deviceIps.size(); ++i) {
        if (m_deviceIps[i] == ip) {
            channelIndex = i;
            break;
        }
    }

    // 如果找不到对应的通道，自动分配一个空闲通道
    if (channelIndex < 0) {
        for (int i = 0; i < m_deviceIps.size(); ++i) {
            if (m_deviceIps[i].isEmpty()) {
                channelIndex = i;
                m_deviceIps[i] = ip;
                qDebug() << "Auto-assigned IP" << ip << "to channel" << i;
                break;
            }
        }
    }

    if (channelIndex < 0 || channelIndex >= m_deviceInfoLabels.size()) {
        qDebug() << "No available channel for IP:" << ip;
        return;
    }

    // 检查是否是 delete_info 消息
    if (msg.contains("msg=\"delete_info\"")) {
        qDebug() << "Received delete_info message from" << ip;

        // 解析 TUYA_UUID, TUYA_AUTHKEY, TUYA_PID
        QString uuid, authKey, pid;

        QRegularExpression uuidRegex("TUYA_UUID=\"([^\"]+)\"");
        QRegularExpressionMatch uuidMatch = uuidRegex.match(msg);
        if (uuidMatch.hasMatch()) {
            uuid = uuidMatch.captured(1);
        }

        QRegularExpression authKeyRegex("TUYA_AUTHKEY=\"([^\"]+)\"");
        QRegularExpressionMatch authKeyMatch = authKeyRegex.match(msg);
        if (authKeyMatch.hasMatch()) {
            authKey = authKeyMatch.captured(1);
        }

        QRegularExpression pidRegex("TUYA_PID=\"([^\"]+)\"");
        QRegularExpressionMatch pidMatch = pidRegex.match(msg);
        if (pidMatch.hasMatch()) {
            pid = pidMatch.captured(1);
        }

        // 创建 data_backup 文件夹（如果不存在）
        QDir dir;
        QString backupDir = QDir::currentPath() + "/data_backup";
        if (!dir.exists(backupDir)) {
            if (dir.mkpath(backupDir)) {
                qDebug() << "Created backup directory:" << backupDir;
            } else {
                qWarning() << "Failed to create backup directory:" << backupDir;
                return;
            }
        }

        // 生成备份文件名（使用当前日期）
        QString dateStr = QDateTime::currentDateTime().toString("yyyyMMdd");
        QString backupFile = QString("%1/backup_%2.csv").arg(backupDir).arg(dateStr);

        // 检查文件是否已存在
        QFile file(backupFile);
        bool fileExists = file.exists();

        // 以追加模式打开文件
        if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            QTextStream out(&file);
            out.setEncoding(QStringConverter::Utf8);

            // 如果文件是新创建的，写入表头
            if (!fileExists) {
                out << "PID,UID,AuthKey,Status\n";
            }

            // 写入数据行
            QString status = QString("已删除 %1").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
            out << QString("%1,%2,%3,%4\n").arg(pid).arg(uuid).arg(authKey).arg(status);

            file.close();
            qDebug() << "Backup saved to:" << backupFile;

            // 更新设备信息标签
            m_deviceInfoLabels[channelIndex]->setText(QString("加密已删除\n备份文件: %1").arg(backupFile));
            m_deviceInfoLabels[channelIndex]->setStyleSheet("color: red; font-size: 10px;");

            m_deviceStatus->setText(QString("设备 %1 加密已删除").arg(ip));
        } else {
            qWarning() << "Failed to open backup file:" << backupFile;
        }
        return;
    }

    // 检查是否是 dont_match 消息
    if (msg.contains("msg=\"dont_match\"")) {
        qDebug() << "Received dont_match message from" << ip;

        // 在当前通道显示弹窗
        QMessageBox::warning(this, tr("警告"),
            tr("设备 %1 的加密信息不匹配！").arg(ip));

        // 更新设备信息标签
        m_deviceInfoLabels[channelIndex]->setText("加密信息不匹配");
        m_deviceInfoLabels[channelIndex]->setStyleSheet("color: orange; font-size: 10px;");

        return;
    }

    // 尝试解析JSON数据
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError) {
        qDebug() << "JSON parse error:" << error.errorString();
        // 如果JSON解析失败，直接显示原始数据
        m_deviceInfoLabels[channelIndex]->setText(msg);
        m_deviceInfoLabels[channelIndex]->setStyleSheet("color: green; font-size: 10px;");
        return;
    }

    QJsonObject obj = doc.object();

    // 获取当前已有的设备信息
    QString currentText = m_deviceInfoLabels[channelIndex]->text();
    QMap<QString, QString> infoMap;

    // 解析当前已有的信息到Map中
    if (currentText != "等待设备...") {
        QStringList lines = currentText.split("\n");
        for (const QString &line : lines) {
            int colonPos = line.indexOf(":");
            if (colonPos > 0) {
                QString key = line.left(colonPos).trimmed();
                QString value = line.mid(colonPos + 1).trimmed();
                if (!value.isEmpty()) {
                    infoMap[key] = value;
                }
            }
        }
    }

    // 更新或添加新接收到的字段（只更新非空值）
    if (obj.contains("CMD")) {
        QString cmd = obj["CMD"].toString();
        if (!cmd.isEmpty()) infoMap["CMD"] = cmd;
    }
    if (obj.contains("LEN")) {
        int len = obj["LEN"].toInt();
        if (len > 0) infoMap["LEN"] = QString::number(len);
    }
    if (obj.contains("IP")) {
        QString ip = obj["IP"].toString();
        if (!ip.isEmpty()) infoMap["IP"] = ip;
    }
    if (obj.contains("WIFI_MAC")) {
        QString mac = obj["WIFI_MAC"].toString();
        if (!mac.isEmpty()) infoMap["WiFi"] = mac;
    }
    if (obj.contains("ETH_MAC")) {
        QString ethMac = obj["ETH_MAC"].toString();
        if (!ethMac.isEmpty()) infoMap["ETH"] = ethMac;
    }
    if (obj.contains("VERSION")) {
        QString version = obj["VERSION"].toString();
        if (!version.isEmpty()) infoMap["版本"] = version;
    }
    if (obj.contains("TUYA_PID")) {
        QString pid = obj["TUYA_PID"].toString();
        if (!pid.isEmpty()) infoMap["PID"] = pid;
    }
    if (obj.contains("TUYA_UUID")) {
        QString uuid = obj["TUYA_UUID"].toString();
        if (!uuid.isEmpty()){
            QString decodedUUid = decodeBase64Uuid(uuid);
             infoMap["UUID"] = decodedUUid;
              qDebug() << "Decoded UID from" << uuid << "to" << decodedUUid;
        }

    }
    if (obj.contains("TUYA_UID")) {
        QString uid = obj["TUYA_UID"].toString();
        if (!uid.isEmpty()) {
            // 对UID进行Base64解码
            QString decodedUid = decodeBase64Uuid(uid);
            infoMap["UID"] = decodedUid;
            qDebug() << "Decoded UID from" << uid << "to" << decodedUid;
        }
    }
    if (obj.contains("TUYA_AUTHKEY")) {
        QString authKey = obj["TUYA_AUTHKEY"].toString();
        if (!authKey.isEmpty()) {
             QString decodedAuthKey = decodeBase64Uuid(authKey);
             infoMap["AuthKey"] = decodedAuthKey;
              qDebug() << "Decoded AuthKey from" << authKey << "to" << decodedAuthKey;
        }
    }
    if (obj.contains("ITEM_MODEL")) {
        QString model = obj["ITEM_MODEL"].toString();
        if (!model.isEmpty()) infoMap["型号"] = model;
    }

    // 更新时间戳
    infoMap["时间"] = QDateTime::currentDateTime().toString("hh:mm:ss");

    // 构建显示文本
    QString infoText;
    // 按照固定顺序显示字段
    QStringList fieldOrder = {"CMD", "LEN", "IP", "WiFi", "ETH", "版本", "PID", "UUID", "UID", "AuthKey", "型号", "标签", "OSD", "时间"};
    for (const QString &field : fieldOrder) {
        if (infoMap.contains(field)) {
            infoText += QString("%1: %2\n").arg(field).arg(infoMap[field]);
        }
    }

    // 更新设备信息标签
    m_deviceInfoLabels[channelIndex]->setText(infoText.trimmed());
    m_deviceInfoLabels[channelIndex]->setStyleSheet("color: green; font-size: 10px;");

    // 更新状态标签
    m_deviceStatus->setText(QString("收到来自 %1 的数据").arg(ip));
}

void MainWindow::onDeviceConnected(const QString &ip)
{
    qDebug() << "Device connected:" << ip;
    // 更新设备状态
    for (int i = 0; i < m_deviceIps.size(); ++i) {
        if (m_deviceIps[i] == ip) {
            updateDeviceStatus(i, "已连接");
            break;
        }
    }
}

void MainWindow::onDeviceDisconnected(const QString &ip)
{
    qDebug() << "Device disconnected:" << ip;
    // 更新设备状态
    for (int i = 0; i < m_deviceIps.size(); ++i) {
        if (m_deviceIps[i] == ip) {
            updateDeviceStatus(i, "已断开");
            break;
        }
    }
}

void MainWindow::updateDeviceStatus(int index, const QString &status)
{
    if (index >= 0 && index < m_deviceInfoLabels.size()) {
        QString currentText = m_deviceInfoLabels[index]->text();
        // 更新状态部分
        if (currentText.contains("状态:")) {
            QStringList lines = currentText.split("\n");
            for (int i = 0; i < lines.size(); ++i) {
                if (lines[i].startsWith("状态:")) {
                    lines[i] = "状态: " + status;
                    break;
                }
            }
            m_deviceInfoLabels[index]->setText(lines.join("\n"));
        } else {
            m_deviceInfoLabels[index]->setText(currentText + "\n状态: " + status);
        }
    }
}

// 定时发送getDevInfo命令
void MainWindow::onSendDevInfoTimer()
{
    // 遍历所有已连接的设备，发送getDevInfo命令
    for (int i = 0; i < m_deviceIps.size(); ++i) {
        if (!m_deviceIps[i].isEmpty()) {
            QByteArray cmdData = "getDevInfo";
            if (m_deviceServer->sendData(m_deviceIps[i], cmdData, 9968)) {
                qDebug() << "Sent getDevInfo to" << m_deviceIps[i];
            }
        }
    }
}

// AES解密UUID函数（设备端使用AES-128 ECB加密后Base64编码）
QString MainWindow::decodeBase64Uuid(const QString &base64Uuid)
{
    if (base64Uuid.isEmpty()) {
        return "";
    }

    // 1. Base64 解码
    QByteArray encrypted_data = QByteArray::fromBase64(base64Uuid.toUtf8());

    if (encrypted_data.isEmpty()) {
        qWarning() << "Base64解码失败";
        return base64Uuid;
    }

    // 检查数据长度是否为16的倍数（AES块大小）
    if (encrypted_data.size() % 16 != 0) {
        qWarning() << "无效的加密数据长度（必须是16的整数倍）:" << encrypted_data.size();
        return base64Uuid;
    }

    // 2. 设置 AES-128 ECB 解密密钥
    AES_KEY aes_key_struct;
    if (AES_set_decrypt_key(AES_ENCRYPTION_KEY, 128, &aes_key_struct) != 0) {
        qWarning() << "设置 AES 密钥失败";
        return base64Uuid;
    }

    // 3. AES ECB 解密（逐块处理）
    QByteArray decrypted_data(encrypted_data.size(), 0);
    for (int i = 0; i < encrypted_data.size(); i += 16) {
        AES_decrypt(reinterpret_cast<const unsigned char*>(encrypted_data.constData() + i),
                    reinterpret_cast<unsigned char*>(decrypted_data.data() + i),
                    &aes_key_struct);
    }

    // 4. 去除末尾的 0x00 填充
    while (!decrypted_data.isEmpty() && decrypted_data.back() == '\0') {
        decrypted_data.chop(1);
    }

    // 5. 转为 UTF-8 QString
    QString result = QString::fromUtf8(decrypted_data);

    if (result.isEmpty()) {
        qWarning() << "AES解密后结果为空";
        return base64Uuid;
    }

    qDebug() << "AES解密成功:" << base64Uuid << "->" << result;
    return result;
}

// 认证用户
bool MainWindow::authenticateUser()
{
    QDialog dialog(this);
    dialog.setWindowTitle("身份验证");
    dialog.setFixedSize(300, 150);

    QFormLayout *layout = new QFormLayout(&dialog);

    QLineEdit *usernameEdit = new QLineEdit(&dialog);
    QLineEdit *passwordEdit = new QLineEdit(&dialog);
    passwordEdit->setEchoMode(QLineEdit::Password);

    layout->addRow("用户名:", usernameEdit);
    layout->addRow("密码:", passwordEdit);

    QDialogButtonBox *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        QString username = usernameEdit->text();
        QString password = passwordEdit->text();

        // 验证账号密码
        if (username == "admin" && password == "zhanxinyu01") {
            m_isAuthenticated = true;
            // 显示所有删除加密按钮
            for (QPushButton *btn : m_deleteEncryptionBtns) {
                btn->setVisible(true);
            }
            QMessageBox::information(this, tr("成功"), tr("身份验证成功！"));
            return true;
        } else {
            QMessageBox::warning(this, tr("错误"), tr("用户名或密码错误！"));
            return false;
        }
    }
    return false;
}

// 修改加密按钮点击
void MainWindow::onModifyEncryption()
{
    if (authenticateUser()) {
        QMessageBox::information(this, tr("提示"), tr("认证成功，现在可以使用删除加密功能"));
    }
}

// 删除加密按钮点击
void MainWindow::onDeleteEncryption(int index)
{
    if (!m_isAuthenticated) {
        QMessageBox::warning(this, tr("错误"), tr("请先进行身份验证"));
        return;
    }

    // 确认对话框
    QMessageBox::StandardButton reply = QMessageBox::question(this,
        tr("确认删除"),
        tr("是否删除加密？"),
        QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        // 获取设备IP
        QString deviceIp;
        if (index < m_deviceIps.size() && !m_deviceIps[index].isEmpty()) {
            deviceIp = m_deviceIps[index];
        }

        if (deviceIp.isEmpty()) {
            QMessageBox::warning(this, tr("错误"), tr("当前通道没有连接的设备"));
            return;
        }

        // 发送删除加密命令
        QByteArray cmdData = "delete_TuyaKey";
        if (m_deviceServer->sendData(deviceIp, cmdData, 9968)) {
            qDebug() << "Sent delete_TuyaKey to" << deviceIp;
            m_deviceStatus->setText(QString("已发送删除加密命令到 %1").arg(deviceIp));
            QMessageBox::information(this, tr("成功"), tr("删除加密命令已发送"));
        } else {
            qDebug() << "Failed to send delete_TuyaKey to" << deviceIp;
            QMessageBox::warning(this, tr("失败"), tr("无法发送删除加密命令到 %1").arg(deviceIp));
        }
    }
}
