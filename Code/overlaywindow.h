#ifndef OVERLAYWINDOW_H
#define OVERLAYWINDOW_H

// ============================================================================
//  overlaywindow.h  ——  心率悬浮层（替代原 HeartBeatListenWindow）
//
//  视觉：完全透明，没有卡片底板。画面上只留
//        ♥ 心跳图标 + 心率数字 + BPM + 心率阶段中文（冷静/紧张/高压…）
//        波形图在另一个独立透明窗口 WaveOverlay 里，可单独摆放。
//
//  两种模式：
//    · 编辑模式：不穿透，可拖动、可右键，显示设备名 / 锁定 / 关闭
//    · 游戏模式：鼠标穿透 + 不抢焦点，鼠标滑过不会再切出游戏，只留心率和阶段
//
//  进入高压 / 爆表区间时数字呼吸闪烁，适合 FPS / 恐怖游戏氛围。
// ============================================================================

#include <QWidget>
#include <QPoint>
#include <QColor>
#include <QBluetoothDeviceInfo>

#include "heartratezones.h"

class QLabel;
class QPushButton;
class QTimer;
class QMovie;
class WaveOverlay;
class HeartRateClient;

class OverlayWindow : public QWidget
{
    Q_OBJECT
public:
    explicit OverlayWindow(const QBluetoothDeviceInfo &device, QWidget *parent = nullptr);
    // 预览模式：不连蓝牙，由外部用 previewBpm() 灌数据，用来在没有手环时看效果
    explicit OverlayWindow(bool previewMode, QWidget *parent = nullptr);
    ~OverlayWindow() override;

    // 调试 / 预览：直接注入一个心率值（0 表示未佩戴）
    void previewBpm(int bpm);
    bool isPreviewMode() const { return m_preview; }

    void setLocked(bool locked);
    bool isLocked() const { return m_locked; }
    void toggleLocked();
    void toggleVisibleSafe();
    // 主题切换后刷新配色（波形线条颜色跟着卡片底色走）
    void refreshTheme();

    // 显示开关：压力值（心率阶段中文）/ 波形图，可独立开关
    void setZoneVisible(bool on);
    void setWaveVisible(bool on);
    bool isZoneVisible() const;
    bool isWaveVisible() const;

    // 整体缩放（0.6 ~ 2.5），字体、心跳图标、波形窗一起放大缩小
    void setScale(qreal s);          // 心率数字/图标/阶段的大小
    qreal scale() const { return m_scale; }

    void setWaveScale(qreal s);     // 波形窗单独的大小
    qreal waveScale() const { return m_waveScale; }

    QString titleDevice() const;

signals:
    void closed();
    // 每次心率/区间变化都广播一次，供 OBS 叠加等外部消费者使用
    void bpmUpdated(int bpm, const QString &zoneName, const QString &colorHex);
    // 锁定状态变化（点按钮、热键、主界面/托盘切换都会广播，供外部同步 UI）
    void lockChanged(bool locked);

protected:
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void showEvent(QShowEvent *e) override;

private:
    void buildUi();
    void initBlinkTimer();
    void placeInitial();
    void placeWaveInitial();
    void applyNativeStyles();
    void onBpm(int bpm);
    void onState(int state);
    void updateZoneVisual(int bpm);
    void applyBpmColor();
    void refreshLockVisual();
    void saveGeometryToSettings();
    void applyDisplayPrefs();
    void applyScale();
    void repositionWaveBelow();
    void clampToScreen();
    int bpmPx() const;
    int zonePx() const;

    // 控件（全部直接放在透明窗口上，没有底板）
    QLabel        *m_statusDot   = nullptr;
    QLabel        *m_deviceLabel = nullptr;
    QLabel        *m_gifLabel    = nullptr;
    QLabel        *m_bpmLabel    = nullptr;
    QLabel        *m_zoneLabel   = nullptr;
    QPushButton   *m_lockBtn     = nullptr;
    QPushButton   *m_closeBtn    = nullptr;
    QWidget       *m_topRow      = nullptr;

    // 独立波形窗（parent 是本窗，主窗关闭 / 隐藏时一起走）
    WaveOverlay   *m_wave        = nullptr;

    // 逻辑
    HeartRateClient *m_client = nullptr;
    bool             m_preview = false;
    QMovie          *m_movie  = nullptr;
    QTimer          *m_blinkTimer = nullptr;

    HeartZone m_zone{};
    bool      m_blinkOn     = false;
    bool      m_alert       = false;
    bool      m_locked      = false;
    bool      m_nativeReady = false;
    bool      m_dragging    = false;
    bool      m_showZone    = true;
    bool      m_showWave    = true;
    qreal     m_scale       = 1.0;
    qreal     m_waveScale   = 1.0;
    bool      m_wavePinned  = false;   // 用户手动拖过波形窗
    bool      m_laidOut     = false;
    QPoint    m_dragOffset;
    int       m_bpm = 0;
};

#endif // OVERLAYWINDOW_H