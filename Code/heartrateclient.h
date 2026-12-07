#ifndef HEARTRATECLIENT_H
#define HEARTRATECLIENT_H

// ============================================================================
//  heartrateclient.h  ——  BLE 心率客户端
//
//  连接 → 发现标准心率服务 0x180D → 订阅 0x2A37 → 吐 bpm 数值。
//  与界面完全解耦，主窗口和向导都能复用。
//
//  断线策略（吸收自 miband-heart-rate 的思路）：
//    · 断开 / 出错后自动重连，延迟指数退避 2s → 4s → … → 60s 封顶
//    · 连接成功即重置退避与次数
//    · 15 秒收不到任何特征值就判定连接已失效，主动重建
// ============================================================================

#include <QObject>
#include <QBluetoothDeviceInfo>
#include <QBluetoothUuid>
#include <QBluetoothAddress>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QLowEnergyCharacteristic>
#include <QLowEnergyDescriptor>
#include <QTimer>

class HeartRateClient : public QObject
{
    Q_OBJECT
public:
    enum State {
        Idle = 0,       // 未连接
        Connecting,     // 连接中（含重连）
        Connected,      // 已连接，正在发现服务
        Subscribed,     // 已订阅，正在接收心率
        Failed          // 出错
    };
    Q_ENUM(State)

    explicit HeartRateClient(const QBluetoothDeviceInfo &device, QObject *parent = nullptr);
    ~HeartRateClient() override;

    void start();   // 发起连接（并开启自动重连）
    void stop();    // 主动断开，停止重连

    void setAutoReconnect(bool on);
    bool autoReconnect()  const { return m_autoReconnect; }
    int  reconnectAttempt() const { return m_attempt; }

    QString deviceName()    const { return m_deviceName; }
    QString deviceAddress() const { return m_deviceAddress; }
    State   state()         const { return m_state; }

signals:
    void bpmChanged(int bpm);          // 收到心率；bpm==0 表示暂未佩戴/无效
    void stateChanged(int state);      // State 变化
    void logMessage(const QString &msg);
    void failed(const QString &reason);
    void reconnectScheduled(int delayMs, int attempt);   // 即将在 delayMs 后重连

private slots:
    void onConnected();
    void onDisconnected();
    void onControllerError(QLowEnergyController::Error err);
    void onServiceDiscovered(const QBluetoothUuid &uuid);
    void onServiceStateChanged(QLowEnergyService::ServiceState s);
    void onCharacteristicChanged(const QLowEnergyCharacteristic &c, const QByteArray &value);
    void onReconnectTimeout();
    void onWatchdogTimeout();

private:
    void setState(State s);
    void writeNotify(bool enable);
    void connectNow();
    void teardownController();
    void scheduleReconnect();
    void resetBackoff();

    static constexpr int kIdleTimeoutMs = 15000;   // 无数据判离线
    static constexpr int kBackoffMinMs  = 2000;
    static constexpr int kBackoffMaxMs  = 60000;

    QBluetoothDeviceInfo     m_deviceInfo;
    QString                  m_deviceName;
    QString                  m_deviceAddress;

    QLowEnergyController    *m_controller = nullptr;
    QLowEnergyService       *m_service    = nullptr;
    QLowEnergyCharacteristic m_char;
    QLowEnergyDescriptor     m_notifyDesc;
    bool                     m_haveNotifyDesc = false;
    bool                     m_subscribed     = false;
    State                    m_state          = Idle;

    QTimer *m_reconnectTimer = nullptr;
    QTimer *m_watchdog       = nullptr;
    bool    m_autoReconnect  = true;
    bool    m_userStopped    = false;
    int     m_backoffMs      = kBackoffMinMs;
    int     m_attempt        = 0;
};

#endif // HEARTRATECLIENT_H