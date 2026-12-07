#ifndef MAINWINDOW_H
#define MAINWINDOW_H

// ============================================================================
//  mainwindow.h  ——  主界面（扫描设备 / 创建悬浮窗 / 全屏助手 / 向导入口）
//  同时统一管理全局热键，转发给所有已打开的悬浮窗。
// ============================================================================

#include <QMainWindow>
#include <QList>
#include <QMap>
#include <QString>
#include <QBluetoothDeviceInfo>
#include <QBluetoothDeviceDiscoveryAgent>

class QLabel;
class QPushButton;
class QComboBox;
class QProgressBar;
class QTimer;
class QCheckBox;
class QSlider;
class OverlayWindow;
class HotkeyFilter;
class HotkeyEdit;
class HeartRateHttpServer;
class QSystemTrayIcon;
class QMenu;
class QAction;
class QCloseEvent;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *e) override;
    // 收 WM_HOTKEY（窗口级注册，比线程级可靠）
    bool nativeEvent(const QByteArray &type, void *msg, qintptr *result) override;

private slots:
    void onScanClicked();
    void onDeviceDetected(const QBluetoothDeviceInfo &info);
    void onScanFinished();
    void onScanError(QBluetoothDeviceDiscoveryAgent::Error error);
    void onTickProgress();
    void onDeviceSelectionChanged(const QString &name);
    void onCreateClicked();
    void onFullscreenHelper();
    void onOpenGuide();
    void onGlobalHotkey(int id);
    void onObsToggled(bool on);
    void onPreviewClicked();
    void onPreviewTick();
    void onDisplayToggled();
    void onScaleChanged(int value);
    void onThemeToggled();
    void onWaveScaleChanged(int value);
    void applyTheme();
    void hookOverlay(OverlayWindow *o);
    void onLockToggled(bool locked);   // 主界面复选框
    void applyLockToAll(bool locked);  // 统一改所有悬浮窗
    void syncLockUi(bool locked);      // 只刷新 UI（不回头改窗口）

private:
    void buildUi();
    void createTray();
    void showMainWindow();
    void loadHotkeySettings();
    void saveHotkeySettings();
    void applyHotkeyBindings();
    void onHotkeyEdited(int id);
    QList<OverlayWindow *> overlayWindows() const;
    QList<OverlayWindow *> m_hooked;    // 已接上 OBS 推送的窗口

    QSystemTrayIcon *m_tray        = nullptr;
    QMenu           *m_trayMenu    = nullptr;
    QAction         *m_actShowMain = nullptr;
    QAction         *m_actToggleOverlay = nullptr;
    QAction         *m_actQuit     = nullptr;
    QAction         *m_actLock     = nullptr;
    QCheckBox       *m_lockCheck   = nullptr;
    HotkeyEdit      *m_lockHotkeyEdit = nullptr;
    HotkeyEdit      *m_visHotkeyEdit  = nullptr;
    void            *m_hkWindow    = nullptr;
    QString          m_lockHotkeyText;
    QString          m_visHotkeyText;
    bool             m_quitForReal = false;
    bool             m_trayHinted  = false;

    // 控件
    QComboBox    *m_deviceCombo  = nullptr;
    QPushButton  *m_scanBtn      = nullptr;
    QPushButton  *m_createBtn    = nullptr;
    QPushButton  *m_fullscreenBtn= nullptr;
    QPushButton  *m_guideBtn     = nullptr;
    QPushButton  *m_previewBtn   = nullptr;
    QCheckBox    *m_showZoneCheck = nullptr;
    QCheckBox    *m_showWaveCheck = nullptr;
    QPushButton  *m_themeBtn      = nullptr;
    QSlider      *m_scaleSlider   = nullptr;
    QSlider      *m_waveScaleSlider = nullptr;
    QLabel       *m_scaleValue    = nullptr;
    QLabel       *m_waveScaleValue = nullptr;

    // 预览（无手环也能看 7 档效果）
    QTimer *m_previewTimer = nullptr;
    int     m_previewStep  = 0;
    QProgressBar *m_progress     = nullptr;
    QLabel       *m_macLabel     = nullptr;

    // 直播 / OBS 叠加
    QCheckBox           *m_obsCheck   = nullptr;
    QLabel              *m_obsUrl     = nullptr;
    QPushButton         *m_obsCopyBtn = nullptr;
    HeartRateHttpServer *m_http       = nullptr;

    // 蓝牙扫描
    QBluetoothDeviceDiscoveryAgent *m_agent = nullptr;
    QMap<QString, QBluetoothDeviceInfo> m_devices;
    QTimer *m_progressTimer = nullptr;
    int     m_progressValue = 0;

    // 全局热键
    HotkeyFilter *m_hotkeys = nullptr;
};

#endif // MAINWINDOW_H
