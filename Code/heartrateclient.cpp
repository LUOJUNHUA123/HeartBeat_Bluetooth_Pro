#include "heartrateclient.h"

#include <QDebug>

// ---------------------------------------------------------------------------
//  标准蓝牙心率服务 UUID（Bluetooth SIG）
// ---------------------------------------------------------------------------
static const QBluetoothUuid kHeartServiceUuid =
        QBluetoothUuid(QStringLiteral("0000180d-0000-1000-8000-00805f9b34fb"));
static const QBluetoothUuid kHeartMeasureUuid =
        QBluetoothUuid(QStringLiteral("00002a37-0000-1000-8000-00805f9b34fb"));
static const QBluetoothUuid kClientCharCfgUuid =
        QBluetoothUuid(QStringLiteral("00002902-0000-1000-8000-00805f9b34fb"));

HeartRateClient::HeartRateClient(const QBluetoothDeviceInfo &device, QObject *parent)
    : QObject(parent)
    , m_deviceInfo(device)
    , m_deviceName(device.name())
    , m_deviceAddress(device.address().toString())
{
    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, &HeartRateClient::onReconnectTimeout);

    m_watchdog = new QTimer(this);
    m_watchdog->setSingleShot(true);
    connect(m_watchdog, &QTimer::timeout, this, &HeartRateClient::onWatchdogTimeout);
}

HeartRateClient::~HeartRateClient()
{
    m_userStopped = true;
    if (m_reconnectTimer) m_reconnectTimer->stop();
    if (m_watchdog)       m_watchdog->stop();
    teardownController();
}

void HeartRateClient::start()
{
    m_userStopped = false;
    resetBackoff();
    emit logMessage(QStringLiteral("开始连接「%1」").arg(m_deviceName.isEmpty()
                                                        ? m_deviceAddress : m_deviceName));
    connectNow();
}

void HeartRateClient::stop()
{
    m_userStopped = true;
    if (m_reconnectTimer) m_reconnectTimer->stop();
    if (m_watchdog)       m_watchdog->stop();
    teardownController();
    setState(Idle);
    emit logMessage(QStringLiteral("已停止连接"));
}

void HeartRateClient::setAutoReconnect(bool on)
{
    m_autoReconnect = on;
    if (!on && m_reconnectTimer)
        m_reconnectTimer->stop();
}

void HeartRateClient::connectNow()
{
    teardownController();          // 幂等：重连前先清干净

    setState(Connecting);
    emit logMessage(QStringLiteral("正在连接 ..."));

    m_controller = QLowEnergyController::createCentral(m_deviceInfo, this);

    connect(m_controller, &QLowEnergyController::connected,
            this, &HeartRateClient::onConnected);
    connect(m_controller, &QLowEnergyController::disconnected,
            this, &HeartRateClient::onDisconnected);
    connect(m_controller, &QLowEnergyController::errorOccurred,
            this, &HeartRateClient::onControllerError);
    connect(m_controller, &QLowEnergyController::serviceDiscovered,
            this, &HeartRateClient::onServiceDiscovered);

    m_controller->connectToDevice();
}

void HeartRateClient::teardownController()
{
    if (m_watchdog) m_watchdog->stop();

    // 先尽力取消订阅，避免设备上留下通知
    if (m_subscribed && m_haveNotifyDesc && m_service)
        writeNotify(false);

    m_subscribed     = false;
    m_haveNotifyDesc = false;
    m_char           = QLowEnergyCharacteristic();
    m_notifyDesc     = QLowEnergyDescriptor();

    if (m_service) {
        m_service->deleteLater();
        m_service = nullptr;
    }
    if (m_controller) {
        QObject::disconnect(m_controller, nullptr, this, nullptr);
        m_controller->disconnectFromDevice();
        m_controller->deleteLater();
        m_controller = nullptr;
    }
}

void HeartRateClient::onConnected()
{
    emit logMessage(QStringLiteral("蓝牙已连接，正在发现服务 ..."));
    resetBackoff();
    setState(Connected);
    m_watchdog->start(kIdleTimeoutMs);
    m_controller->discoverServices();
}

void HeartRateClient::onDisconnected()
{
    emit logMessage(QStringLiteral("蓝牙已断开"));
    setState(Idle);
    teardownController();
    if (!m_userStopped)
        scheduleReconnect();
}

void HeartRateClient::onControllerError(QLowEnergyController::Error err)
{
    const QString errText = m_controller ? m_controller->errorString()
                                         : QStringLiteral("未知错误");
    emit logMessage(QStringLiteral("蓝牙错误(%1)：%2").arg(int(err)).arg(errText));
    setState(Failed);
    emit failed(errText);
    if (!m_userStopped)
        scheduleReconnect();
}

void HeartRateClient::onServiceDiscovered(const QBluetoothUuid &uuid)
{
    if (uuid != kHeartServiceUuid)
        return;

    if (m_service)
        return;            // 只建一次

    emit logMessage(QStringLiteral("发现心率服务，正在读取特征 ..."));
    m_service = m_controller->createServiceObject(kHeartServiceUuid, this);
    if (!m_service) {
        emit logMessage(QStringLiteral("无法创建心率服务对象"));
        return;
    }
    connect(m_service, &QLowEnergyService::stateChanged,
            this, &HeartRateClient::onServiceStateChanged);
    connect(m_service, &QLowEnergyService::characteristicChanged,
            this, &HeartRateClient::onCharacteristicChanged);
    m_service->discoverDetails();
}

void HeartRateClient::onServiceStateChanged(QLowEnergyService::ServiceState s)
{
    if (s != QLowEnergyService::RemoteServiceDiscovered)
        return;

    const QLowEnergyCharacteristic ch = m_service->characteristic(kHeartMeasureUuid);
    if (!ch.isValid()) {
        emit logMessage(QStringLiteral("此设备没有心率测量特征(0x2A37)，可能不支持标准心率服务"));
        return;
    }
    if (!ch.properties().testFlag(QLowEnergyCharacteristic::Notify)) {
        emit logMessage(QStringLiteral("心率特征不支持通知(Notify)"));
        return;
    }

    m_char = ch;
    m_notifyDesc = m_char.descriptor(kClientCharCfgUuid);
    m_haveNotifyDesc = m_notifyDesc.isValid();

    writeNotify(true);
    m_subscribed = true;
    m_watchdog->start(kIdleTimeoutMs);
    setState(Subscribed);
    emit logMessage(QStringLiteral("已订阅心率通知，等待数据 ..."));
}

void HeartRateClient::onCharacteristicChanged(const QLowEnergyCharacteristic &c,
                                              const QByteArray &value)
{
    if (c.uuid() != kHeartMeasureUuid || value.isEmpty())
        return;

    // 标准心率测量格式（Bluetooth GATT 0x2A37）：
    //   byte0 = flags
    //     bit0 = 1 → 心率是 uint16 小端；= 0 → uint8
    const quint8 flags = quint8(value.at(0));
    int bpm = 0;
    if (flags & 0x01) {
        if (value.size() >= 3)
            bpm = int(quint8(value.at(1))) | (int(quint8(value.at(2))) << 8);
    } else {
        if (value.size() >= 2)
            bpm = int(quint8(value.at(1)));
    }

    if (bpm <= 0 || bpm > 250)
        bpm = 0;                       // 无效读数（未佩戴 / 传感器抖动）

    if (bpm > 0)
        resetBackoff();                // 连接确实活着

    m_watchdog->start(kIdleTimeoutMs); // 收到任何特征值都算心跳
    emit bpmChanged(bpm);
}

void HeartRateClient::onReconnectTimeout()
{
    emit logMessage(QStringLiteral("正在重连（第 %1 次）...").arg(m_attempt));
    connectNow();
}

void HeartRateClient::onWatchdogTimeout()
{
    emit logMessage(QStringLiteral("%1 秒没有心率数据，判定连接失效，准备重连")
                        .arg(kIdleTimeoutMs / 1000));
    setState(Failed);
    teardownController();
    scheduleReconnect();
}

void HeartRateClient::scheduleReconnect()
{
    if (m_userStopped || !m_autoReconnect)
        return;
    if (!m_reconnectTimer || m_reconnectTimer->isActive())
        return;                        // 已经在排队了，别叠

    const int delay = m_backoffMs;
    ++m_attempt;
    emit reconnectScheduled(delay, m_attempt);
    emit logMessage(QStringLiteral("%1 秒后自动重连（第 %2 次）")
                        .arg(delay / 1000).arg(m_attempt));
    m_reconnectTimer->start(delay);
    m_backoffMs = qMin(m_backoffMs * 2, kBackoffMaxMs);
}

void HeartRateClient::resetBackoff()
{
    m_backoffMs = kBackoffMinMs;
    m_attempt   = 0;
}

void HeartRateClient::writeNotify(bool enable)
{
    if (!m_service)
        return;

    QByteArray value(2, '\0');
    if (enable)
        value[0] = char(0x01);         // 0x0001 = 开启通知

    if (m_haveNotifyDesc) {
        m_service->writeDescriptor(m_notifyDesc, value);
    } else if (m_char.isValid() && m_char.properties().testFlag(QLowEnergyCharacteristic::Notify)) {
        // 个别设备没有 CCCD，直接靠特征本身的通知属性
        m_service->writeCharacteristic(m_char, value);
    }
}

void HeartRateClient::setState(State s)
{
    if (m_state == s)
        return;
    m_state = s;
    emit stateChanged(int(s));
}