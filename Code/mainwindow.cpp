#include "mainwindow.h"
#include "overlaywindow.h"
#include "setupwizard.h"
#include "winoverlay.h"
#include "hotkeyfilter.h"
#include "hotkeyedit.h"
#include "heartratehttpserver.h"
#include "theme.h"

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QPushButton>
#include <QComboBox>
#include <QProgressBar>
#include <QFrame>
#include <QScrollArea>
#include <QStatusBar>
#include <QMessageBox>
#include <QTimer>
#include <QtMath>
#include <QCheckBox>
#include <QClipboard>
#include <QApplication>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QPainter>
#include <QPainterPath>
#include <QCloseEvent>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include <QFile>
#include <QDateTime>

#include <QVector>
#include <QSettings>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("心率悬浮窗 · HeartBeat"));
    setMinimumSize(520, 420);
    resize(560, 668);

    buildUi();
    createTray();

    // === 蓝牙扫描初始化 ===
    m_agent = new QBluetoothDeviceDiscoveryAgent(this);
    m_agent->setLowEnergyDiscoveryTimeout(3000);
    connect(m_agent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &MainWindow::onDeviceDetected);
    connect(m_agent, &QBluetoothDeviceDiscoveryAgent::finished,
            this, &MainWindow::onScanFinished);
    connect(m_agent, &QBluetoothDeviceDiscoveryAgent::errorOccurred,
            this, &MainWindow::onScanError);

    m_progressTimer = new QTimer(this);
    connect(m_progressTimer, &QTimer::timeout, this, &MainWindow::onTickProgress);

    // === 全局热键（统一注册，转发给所有悬浮窗）===
    m_hotkeys = new HotkeyFilter(this);
    qApp->installNativeEventFilter(m_hotkeys);
    connect(m_hotkeys, &HotkeyFilter::hotkeyPressed, this, &MainWindow::onGlobalHotkey);

    // 低级键盘钩子方案：不注册全局热键，因此不会被别的程序占用而失灵
    loadHotkeySettings();          // 先读用户配置，再装钩子
    const bool hookOk = m_hotkeys->installKeyboardHook();

    if (hookOk) {
        statusBar()->showMessage(
            QStringLiteral("热键：%1 锁定/编辑 · %2 显示/隐藏")
                .arg(m_lockHotkeyText, m_visHotkeyText));
    } else {
        statusBar()->showMessage(
            QStringLiteral("键盘钩子安装失败，请用界面按钮或托盘菜单操作"));
    }

    // === 直播 / OBS 叠加服务（默认关闭，记住上次选择）===
    m_http = new HeartRateHttpServer(this);
    if (QSettings().value("obs/enabled", false).toBool())
        m_obsCheck->setChecked(true);          // 触发 onObsToggled → 启动
    else
        m_obsUrl->setText(QStringLiteral("未启动"));

    // === 首次启动自动弹出向导 ===
    QSettings st;
    if (!st.value("ui/guideSeen", false).toBool()) {
        QTimer::singleShot(400, this, &MainWindow::onOpenGuide);
    }
}

MainWindow::~MainWindow()
{
    if (m_hotkeys) {
        m_hotkeys->uninstallKeyboardHook();
        qApp->removeNativeEventFilter(m_hotkeys);
    }
}

// ---------------------------------------------------------------------------
//  系统托盘：关掉主界面不退出，缩到右下角继续读心率
// ---------------------------------------------------------------------------
namespace {

QPixmap trayPixmap(int size, bool alert)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    // 深色圆底
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(QStringLiteral("#101720")));
    p.drawEllipse(QRectF(0.5, 0.5, size - 1.0, size - 1.0));

    // 一圈细边
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(alert ? QStringLiteral("#FF5C6C") : QStringLiteral("#2A3A4A")),
                  size / 22.0));
    p.drawEllipse(QRectF(1.5, 1.5, size - 3.0, size - 3.0));

    // 心跳折线
    const qreal u = size / 32.0;
    QPainterPath path;
    path.moveTo(6 * u, 16 * u);
    path.lineTo(10.5 * u, 16 * u);
    path.lineTo(13 * u, 9 * u);
    path.lineTo(18.5 * u, 23.5 * u);
    path.lineTo(21 * u, 16 * u);
    path.lineTo(26 * u, 16 * u);

    QPen pen(QColor(alert ? QStringLiteral("#FF5C6C") : QStringLiteral("#33D6C0")),
             2.2 * u, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.drawPath(path);
    p.end();
    return pm;
}

QIcon makeTrayIcon(bool alert = false)
{
    QIcon icon;
    icon.addPixmap(trayPixmap(16, alert));
    icon.addPixmap(trayPixmap(32, alert));
    icon.addPixmap(trayPixmap(64, alert));
    return icon;
}

} // namespace

void MainWindow::createTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        m_tray = nullptr;
        return;
    }

    m_tray = new QSystemTrayIcon(makeTrayIcon(false), this);
    m_tray->setToolTip(QStringLiteral("心率悬浮窗"));

    m_trayMenu = new QMenu(this);

    m_actShowMain = m_trayMenu->addAction(QStringLiteral("显示主界面"));
    connect(m_actShowMain, &QAction::triggered, this, &MainWindow::showMainWindow);

    m_actToggleOverlay = m_trayMenu->addAction(QStringLiteral("显示 / 隐藏悬浮窗"));
    connect(m_actToggleOverlay, &QAction::triggered, this, [this]() {
        onGlobalHotkey(HotkeyConst::IdToggleVisible);
    });

    m_actLock = m_trayMenu->addAction(QStringLiteral("锁定（鼠标穿透）"));
    m_actLock->setCheckable(true);
    connect(m_actLock, &QAction::triggered, this, [this](bool on) {
        applyLockToAll(on);
    });

    m_trayMenu->addSeparator();

    m_actQuit = m_trayMenu->addAction(QStringLiteral("退出"));
    connect(m_actQuit, &QAction::triggered, this, [this]() {
        m_quitForReal = true;
        close();
        qApp->quit();
    });

    m_tray->setContextMenu(m_trayMenu);

    connect(m_tray, &QSystemTrayIcon::activated,
            this, [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::Trigger
                    || reason == QSystemTrayIcon::DoubleClick) {
                    showMainWindow();
                }
            });

    m_tray->show();

    // 初始同步：如果已经有窗口处于锁定态，菜单勾选要跟上
    const auto list = overlayWindows();
    if (!list.isEmpty())
        syncLockUi(list.first()->isLocked());
    else
        syncLockUi(false);
}

void MainWindow::showMainWindow()
{
    if (!isVisible()) {
        show();
        // 之前隐藏过，恢复成正常窗口状态
        if (isMinimized())
            setWindowState(windowState() & ~Qt::WindowMinimized);
        setWindowState(windowState() | Qt::WindowActive);
    }
    raise();
    activateWindow();
}

bool MainWindow::nativeEvent(const QByteArray &type, void *msg, qintptr *result)
{
    return QMainWindow::nativeEvent(type, msg, result);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    // 真退出：菜单「退出」或系统关机
    if (m_quitForReal || !m_tray) {
        e->accept();
        return;
    }

    hide();
    e->ignore();

    if (!m_trayHinted) {
        m_trayHinted = true;
        m_tray->showMessage(
            QStringLiteral("心率悬浮窗"),
            QStringLiteral("程序还在后台跑着，点托盘图标可以叫回界面。"),
            QSystemTrayIcon::Information, 4000);
    }
}

void MainWindow::buildUi()
{
    // 外层：滚动区 —— 小窗口 / 低分辨率屏也能完整看到所有卡片
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setCentralWidget(scroll);

    auto *central = new QWidget(scroll);
    // 宽屏最大化时不要把卡片拉成一条，内容限制在舒适的阅读宽度内
    central->setMaximumWidth(760);
    scroll->setWidget(central);

    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(22, 20, 22, 16);
    root->setSpacing(14);

    // ---------- 顶部标题 ----------
    auto *title = new QLabel(QStringLiteral("心率悬浮窗"), central);
    title->setObjectName("Title");
    auto *subtitle = new QLabel(
        QStringLiteral("连接蓝牙手环，把实时心率、心率阶段与波形叠在游戏上显示。"), central);
    subtitle->setObjectName("Subtitle");
    subtitle->setWordWrap(true);

    auto *titleRow = new QHBoxLayout();
    titleRow->setSpacing(10);
    titleRow->addWidget(title, 0, Qt::AlignVCenter);
    titleRow->addStretch(1);

    m_themeBtn = new QPushButton(central);
    m_themeBtn->setObjectName("Ghost");
    m_themeBtn->setCursor(Qt::PointingHandCursor);
    m_themeBtn->setFixedHeight(30);
    m_themeBtn->setToolTip(QStringLiteral("切换主界面的日间 / 夜间配色"));
    connect(m_themeBtn, &QPushButton::clicked, this, &MainWindow::onThemeToggled);
    titleRow->addWidget(m_themeBtn, 0, Qt::AlignVCenter);

    root->addLayout(titleRow);
    root->addWidget(subtitle);

    applyTheme();   // 按当前模式把按钮文字填好

    // ---------- 卡片①：扫描 + 创建 ----------
    auto *scanCard = new QFrame(central);
    scanCard->setObjectName("Card");
    auto *scanLay = new QVBoxLayout(scanCard);
    scanLay->setContentsMargins(16, 16, 16, 16);
    scanLay->setSpacing(10);

    auto *sec1 = new QLabel(QStringLiteral("① 选择你的设备"), scanCard);
    sec1->setObjectName("SectionLabel");
    scanLay->addWidget(sec1);

    auto *devRow = new QHBoxLayout();
    devRow->setSpacing(10);
    m_deviceCombo = new QComboBox(scanCard);
    m_deviceCombo->setMinimumHeight(38);
    m_scanBtn = new QPushButton(QStringLiteral("扫描"), scanCard);
    m_scanBtn->setMinimumHeight(38);
    m_scanBtn->setMinimumWidth(80);
    devRow->addWidget(m_deviceCombo, 1);
    devRow->addWidget(m_scanBtn);
    scanLay->addLayout(devRow);

    m_progress = new QProgressBar(scanCard);
    m_progress->setRange(0, 5000);
    m_progress->setValue(0);
    scanLay->addWidget(m_progress);

    m_macLabel = new QLabel(scanCard);
    m_macLabel->setObjectName("Hint");
    m_macLabel->setText(QStringLiteral("点击「扫描」搜索附近的心率广播设备"));
    scanLay->addWidget(m_macLabel);

    m_createBtn = new QPushButton(QStringLiteral("② 创建心率悬浮窗"), scanCard);
    m_createBtn->setObjectName("Primary");
    m_createBtn->setMinimumHeight(44);
    m_createBtn->setCursor(Qt::PointingHandCursor);
    m_createBtn->setEnabled(false);
    scanLay->addWidget(m_createBtn);

    auto *previewRow = new QHBoxLayout();
    previewRow->setSpacing(10);
    m_previewBtn = new QPushButton(QStringLiteral("先看效果（模拟心率，不用手环）"), scanCard);
    m_previewBtn->setObjectName("Ghost");
    m_previewBtn->setMinimumHeight(36);
    m_previewBtn->setCursor(Qt::PointingHandCursor);
    previewRow->addWidget(m_previewBtn);
    scanLay->addLayout(previewRow);

    // 显示内容开关：压力值 / 波形图，各自独立
    auto *dispRow = new QHBoxLayout();
    dispRow->setSpacing(16);
    m_showZoneCheck = new QCheckBox(QStringLiteral("显示压力值"), scanCard);
    m_showZoneCheck->setToolTip(
        QStringLiteral("在悬浮窗里显示「冷静 / 专注 / 紧张 / 高压…」中文阶段"));
    m_showWaveCheck = new QCheckBox(QStringLiteral("显示波形图"), scanCard);
    m_showWaveCheck->setToolTip(
        QStringLiteral("单独开一个透明波形窗口，可拖到任意位置"));
    m_lockCheck = new QCheckBox(QStringLiteral("锁定（鼠标穿透）"), scanCard);
    m_lockCheck->setToolTip(
        QStringLiteral("锁定后鼠标完全穿透，点不到、也抢不走游戏焦点。\n"
                       "再用同样的开关（或快捷键）就能解锁。"));
    connect(m_lockCheck, &QCheckBox::toggled, this, &MainWindow::onLockToggled);

    dispRow->addWidget(m_showZoneCheck);
    dispRow->addWidget(m_showWaveCheck);
    dispRow->addWidget(m_lockCheck);
    dispRow->addStretch(1);
    scanLay->addLayout(dispRow);

    // 热键：两个录制框 + 恢复默认
    auto *hkRow = new QHBoxLayout();
    hkRow->setSpacing(8);

    auto *hkTitle = new QLabel(QStringLiteral("热键"), scanCard);
    hkTitle->setObjectName("Hint");
    hkTitle->setFixedWidth(56);

    auto *lockLbl = new QLabel(QStringLiteral("锁定"), scanCard);
    lockLbl->setObjectName("Hint");
    m_lockHotkeyEdit = new HotkeyEdit(scanCard);
    m_lockHotkeyEdit->setToolTip(
        QStringLiteral("点一下框，再按下组合键即可改（必须带 Ctrl / Alt / Shift）"));

    auto *visLbl = new QLabel(QStringLiteral("显隐"), scanCard);
    visLbl->setObjectName("Hint");
    m_visHotkeyEdit = new HotkeyEdit(scanCard);
    m_visHotkeyEdit->setToolTip(
        QStringLiteral("点一下框，再按下组合键即可改（必须带 Ctrl / Alt / Shift）"));

    auto *hkReset = new QPushButton(QStringLiteral("恢复默认"), scanCard);
    hkReset->setObjectName("Ghost");
    hkReset->setCursor(Qt::PointingHandCursor);
    hkReset->setToolTip(QStringLiteral("恢复成 Ctrl+Alt+L 锁定 / Ctrl+Alt+H 显隐"));

    connect(m_lockHotkeyEdit, &HotkeyEdit::hotkeyChanged, this,
            [this](quint32, quint32) { onHotkeyEdited(HotkeyConst::IdToggleLock); });
    connect(m_visHotkeyEdit, &HotkeyEdit::hotkeyChanged, this,
            [this](quint32, quint32) { onHotkeyEdited(HotkeyConst::IdToggleVisible); });
    connect(hkReset, &QPushButton::clicked, this, [this] {
        m_hotkeys->setBindings(defaultHotkeyBindings());
        saveHotkeySettings();
        loadHotkeySettings();
        statusBar()->showMessage(QStringLiteral("热键已恢复默认"), 3000);
    });

    hkRow->addWidget(hkTitle);
    hkRow->addWidget(lockLbl);
    hkRow->addWidget(m_lockHotkeyEdit);
    hkRow->addSpacing(6);
    hkRow->addWidget(visLbl);
    hkRow->addWidget(m_visHotkeyEdit);
    hkRow->addWidget(hkReset);
    hkRow->addStretch(1);
    scanLay->addLayout(hkRow);

    // 心率大小（数字/图标/阶段）
    auto *scaleRow = new QHBoxLayout();
    scaleRow->setSpacing(10);

    auto *scaleTitle = new QLabel(QStringLiteral("心率大小"), scanCard);
    scaleTitle->setObjectName("Hint");
    scaleTitle->setFixedWidth(56);

    m_scaleSlider = new QSlider(Qt::Horizontal, scanCard);
    m_scaleSlider->setRange(60, 250);
    m_scaleSlider->setSingleStep(10);
    m_scaleSlider->setPageStep(20);
    m_scaleSlider->setFixedHeight(20);
    m_scaleSlider->setToolTip(QStringLiteral("心率数字、爱心和阶段文字的大小（60% - 250%）"));

    m_scaleValue = new QLabel(QStringLiteral("100%"), scanCard);
    m_scaleValue->setObjectName("Hint");
    m_scaleValue->setFixedWidth(42);
    m_scaleValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    scaleRow->addWidget(scaleTitle);
    scaleRow->addWidget(m_scaleSlider, 1);
    scaleRow->addWidget(m_scaleValue);
    scanLay->addLayout(scaleRow);

    // 波形大小（独立）
    auto *waveScaleRow = new QHBoxLayout();
    waveScaleRow->setSpacing(10);

    auto *waveScaleTitle = new QLabel(QStringLiteral("波形大小"), scanCard);
    waveScaleTitle->setObjectName("Hint");
    waveScaleTitle->setFixedWidth(56);

    m_waveScaleSlider = new QSlider(Qt::Horizontal, scanCard);
    m_waveScaleSlider->setRange(60, 250);
    m_waveScaleSlider->setSingleStep(10);
    m_waveScaleSlider->setPageStep(20);
    m_waveScaleSlider->setFixedHeight(20);
    m_waveScaleSlider->setToolTip(QStringLiteral("单独调整波形窗口的大小（60% - 250%）"));

    m_waveScaleValue = new QLabel(QStringLiteral("100%"), scanCard);
    m_waveScaleValue->setObjectName("Hint");
    m_waveScaleValue->setFixedWidth(42);
    m_waveScaleValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    waveScaleRow->addWidget(waveScaleTitle);
    waveScaleRow->addWidget(m_waveScaleSlider, 1);
    waveScaleRow->addWidget(m_waveScaleValue);
    scanLay->addLayout(waveScaleRow);

    root->addWidget(scanCard);

    // ---------- 卡片②：全屏游戏助手 ----------
    auto *gameCard = new QFrame(central);
    gameCard->setObjectName("Card");
    auto *gameLay = new QVBoxLayout(gameCard);
    gameLay->setContentsMargins(16, 16, 16, 16);
    gameLay->setSpacing(10);

    auto *sec2 = new QLabel(QStringLiteral("全屏游戏助手"), gameCard);
    sec2->setObjectName("SectionLabel");
    gameLay->addWidget(sec2);

    auto *gameHint = new QLabel(
        QStringLiteral("独占全屏（Exclusive Fullscreen）会挡住所有浮窗。"
                       "先切到游戏窗口，再点下面的按钮，把它一键转为「无边框全屏」，"
                       "心率悬浮窗就能叠在游戏上了。若个别游戏改不动，请在游戏内画面设置里"
                       "手动选择「无边框 / 窗口化全屏」。"),
        gameCard);
    gameHint->setObjectName("Hint");
    gameHint->setWordWrap(true);
    gameLay->addWidget(gameHint);

    m_fullscreenBtn = new QPushButton(QStringLiteral("把前台游戏转为无边框全屏"), gameCard);
    m_fullscreenBtn->setMinimumHeight(40);
    m_fullscreenBtn->setCursor(Qt::PointingHandCursor);
    gameLay->addWidget(m_fullscreenBtn);

    root->addWidget(gameCard);

    // ---------- 卡片③：直播 / OBS 叠加 ----------
    auto *obsCard = new QFrame(central);
    obsCard->setObjectName("Card");
    auto *obsLay = new QVBoxLayout(obsCard);
    obsLay->setContentsMargins(16, 16, 16, 16);
    obsLay->setSpacing(10);

    auto *sec3 = new QLabel(QStringLiteral("直播 / OBS 叠加（可选）"), obsCard);
    sec3->setObjectName("SectionLabel");
    obsLay->addWidget(sec3);

    auto *obsHint = new QLabel(
        QStringLiteral("开启后本机会跑一个只读网页，把心率叠进 OBS 直播或录屏画面。"
                       "在 OBS 里添加「浏览器」源，填下面的地址，并把「自定义 CSS」"
                       "设为允许透明即可。只监听 127.0.0.1，不出本机网络。"),
        obsCard);
    obsHint->setObjectName("Hint");
    obsHint->setWordWrap(true);
    obsLay->addWidget(obsHint);

    m_obsCheck = new QCheckBox(QStringLiteral("开启本机心率叠加页"), obsCard);
    m_obsCheck->setCursor(Qt::PointingHandCursor);
    obsLay->addWidget(m_obsCheck);

    auto *urlRow = new QHBoxLayout();
    urlRow->setSpacing(10);
    m_obsUrl = new QLabel(QStringLiteral("未启动"), obsCard);
    m_obsUrl->setObjectName("Hint");
    m_obsUrl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_obsCopyBtn = new QPushButton(QStringLiteral("复制地址"), obsCard);
    m_obsCopyBtn->setMinimumWidth(90);
    m_obsCopyBtn->setMinimumHeight(34);
    m_obsCopyBtn->setEnabled(false);
    urlRow->addWidget(m_obsUrl, 1);
    urlRow->addWidget(m_obsCopyBtn);
    obsLay->addLayout(urlRow);

    root->addWidget(obsCard);

    // ---------- 底部：向导入口 ----------
    root->addStretch(1);
    auto *bottomRow = new QHBoxLayout();
    m_guideBtn = new QPushButton(QStringLiteral("首次使用？打开使用向导"), central);
    m_guideBtn->setObjectName("Ghost");
    bottomRow->addWidget(m_guideBtn);
    bottomRow->addStretch(1);
    root->addLayout(bottomRow);

    // ---------- 连接 ----------
    connect(m_scanBtn, &QPushButton::clicked, this, &MainWindow::onScanClicked);
    connect(m_createBtn, &QPushButton::clicked, this, &MainWindow::onCreateClicked);
    connect(m_deviceCombo, &QComboBox::currentTextChanged,
            this, &MainWindow::onDeviceSelectionChanged);
    connect(m_fullscreenBtn, &QPushButton::clicked, this, &MainWindow::onFullscreenHelper);
    connect(m_guideBtn, &QPushButton::clicked, this, &MainWindow::onOpenGuide);
    connect(m_previewBtn, &QPushButton::clicked, this, &MainWindow::onPreviewClicked);

    // 读回上次的显示开关
    {
        QSettings st;
        m_showZoneCheck->blockSignals(true);
        m_showWaveCheck->blockSignals(true);
        m_showZoneCheck->setChecked(st.value("overlay/showZone", true).toBool());
        m_showWaveCheck->setChecked(st.value("overlay/showWave", true).toBool());
        m_showZoneCheck->blockSignals(false);
        m_showWaveCheck->blockSignals(false);
    }
    connect(m_showZoneCheck, &QCheckBox::toggled,
            this, [this]() { onDisplayToggled(); });
    connect(m_showWaveCheck, &QCheckBox::toggled,
            this, [this]() { onDisplayToggled(); });

    // 缩放滑块：读回上次的值
    {
        QSettings st;
        const int pct = qBound(60, qRound(st.value("overlay/scale", 1.0).toDouble() * 100.0), 250);
        m_scaleSlider->blockSignals(true);
        m_scaleSlider->setValue(pct);
        m_scaleSlider->blockSignals(false);
        m_scaleValue->setText(QStringLiteral("%1%").arg(pct));
    }
    connect(m_scaleSlider, &QSlider::valueChanged,
            this, &MainWindow::onScaleChanged);

    {
        QSettings st;
        const int wpct = qBound(60, qRound(st.value("overlay/waveScale", 1.0).toDouble() * 100.0), 250);
        m_waveScaleSlider->blockSignals(true);
        m_waveScaleSlider->setValue(wpct);
        m_waveScaleSlider->blockSignals(false);
        m_waveScaleValue->setText(QStringLiteral("%1%").arg(wpct));
    }
    connect(m_waveScaleSlider, &QSlider::valueChanged,
            this, &MainWindow::onWaveScaleChanged);

    // ---------- 直播 / OBS 叠加 ----------
    connect(m_obsCheck, &QCheckBox::toggled, this, &MainWindow::onObsToggled);
    connect(m_obsCopyBtn, &QPushButton::clicked, this, [this]() {
        if (!m_http || !m_http->isRunning())
            return;
        qApp->clipboard()->setText(m_obsUrl->text());
        statusBar()->showMessage(QStringLiteral("叠加页地址已复制"), 3000);
    });
}

QList<OverlayWindow *> MainWindow::overlayWindows() const
{
    QList<OverlayWindow *> list;
    const auto tops = qApp->topLevelWidgets();
    for (QWidget *w : tops) {
        if (auto *o = qobject_cast<OverlayWindow *>(w))
            list.append(o);
    }
    return list;
}

// ---------------- 扫描 ----------------
void MainWindow::onScanClicked()
{
    m_devices.clear();
    m_deviceCombo->clear();
    m_macLabel->clear();
    m_createBtn->setEnabled(false);
    m_progressValue = 0;
    m_progress->setValue(0);

    statusBar()->showMessage(QStringLiteral("正在扫描附近的低功耗蓝牙设备…"));
    m_agent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
    m_progressTimer->start(100);
}

void MainWindow::onDeviceDetected(const QBluetoothDeviceInfo &info)
{
    const QString name = info.name();
    if (name.isEmpty() || name.contains(QStringLiteral("Bluetooth"), Qt::CaseInsensitive))
        return;

    for (auto it = m_devices.constBegin(); it != m_devices.constEnd(); ++it) {
        if (it.value().address() == info.address())
            return;
    }
    m_devices.insert(name, info);
}

void MainWindow::onScanFinished()
{
    // 实际收尾在进度条走完时进行（保持 UI 一致的 5s 扫描节奏）
}

void MainWindow::onScanError(QBluetoothDeviceDiscoveryAgent::Error error)
{
    Q_UNUSED(error)
    statusBar()->showMessage(QStringLiteral("扫描出错，请确认电脑蓝牙已开启并允许本程序访问"));
}

void MainWindow::onTickProgress()
{
    m_progressValue += 100;
    m_progress->setValue(m_progressValue);

    if (m_progressValue >= 5000) {
        m_progressTimer->stop();
        m_progress->setValue(5000);

        m_deviceCombo->clear();
        for (auto it = m_devices.constBegin(); it != m_devices.constEnd(); ++it)
            m_deviceCombo->addItem(it.key());

        statusBar()->showMessage(
            QStringLiteral("扫描完成，共找到 %1 个设备").arg(m_devices.size()));

        if (m_devices.isEmpty()) {
            m_macLabel->setText(QStringLiteral("没有找到设备。请打开手环的「心率广播」后重试"));
        }
    }
}

void MainWindow::onDeviceSelectionChanged(const QString &name)
{
    if (name.isEmpty()) {
        m_macLabel->clear();
        m_createBtn->setEnabled(false);
        return;
    }
    auto it = m_devices.constFind(name);
    if (it != m_devices.constEnd()) {
        m_macLabel->setText(QStringLiteral("MAC：%1").arg(it.value().address().toString()));
        m_createBtn->setEnabled(true);
    } else {
        m_createBtn->setEnabled(false);
    }
}

// ---------------- 悬浮窗 → OBS 推送 ----------------
void MainWindow::hookOverlay(OverlayWindow *o)
{
    if (!o || m_hooked.contains(o))
        return;

    // 用 lambda 转发：m_http 可能还没创建（先开窗后勾选），此时静默丢弃即可
    // 悬浮窗上点 🔒 也要让主界面/托盘跟着变
    connect(o, &OverlayWindow::lockChanged, this, [this](bool locked) {
        syncLockUi(locked);
    });

    connect(o, &OverlayWindow::bpmUpdated, this,
            [this](int bpm, const QString &zone, const QString &color) {
                if (m_http)
                    m_http->publish(bpm, zone, color);
                if (m_tray) {
                    if (bpm > 0) {
                        m_tray->setToolTip(
                            QStringLiteral("心率 %1 BPM · %2").arg(bpm).arg(zone));
                        // 高压时托盘图标跟着变红，瞥一眼就知道
                        m_tray->setIcon(makeTrayIcon(bpm >= 125));
                    } else {
                        m_tray->setToolTip(QStringLiteral("心率悬浮窗 · 未检测到心率"));
                        m_tray->setIcon(makeTrayIcon(false));
                    }
                }
            });
    connect(o, &QObject::destroyed, this,
            [this, o]() { m_hooked.removeAll(o); });

    m_hooked.append(o);
}

// ---------------- 创建悬浮窗 ----------------
void MainWindow::onCreateClicked()
{
    const QString name = m_deviceCombo->currentText();
    auto it = m_devices.constFind(name);
    if (it == m_devices.constEnd()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先扫描并选择一个设备。"));
        return;
    }

    auto *overlay = new OverlayWindow(it.value());
    overlay->setAttribute(Qt::WA_DeleteOnClose);
    hookOverlay(overlay);
    overlay->show();

    QSettings st;
    st.setValue("ui/lastDevice", name);

    statusBar()->showMessage(
        QStringLiteral("已为「%1」创建悬浮窗，拖动摆好位置后点「锁定」进入游戏模式")
            .arg(name));
}

// ---------------- 全屏助手 ----------------
void MainWindow::onFullscreenHelper()
{
    if (!WinOverlay::foregroundIsFullscreen()) {
        QMessageBox::information(
            this, QStringLiteral("全屏助手"),
            QStringLiteral("当前前台窗口不是全屏游戏。\n请先切换到游戏（窗口铺满整个屏幕）再点此按钮。"));
        return;
    }

    const QString title = WinOverlay::foregroundWindowTitle();
    const bool ok = WinOverlay::forceBorderlessFullscreen();
    if (ok) {
        QMessageBox::information(
            this, QStringLiteral("全屏助手"),
            QStringLiteral("已把「%1」转为无边框全屏。\n现在心率悬浮窗可以叠加在它上面了。")
                .arg(title.isEmpty() ? QStringLiteral("游戏") : title));
    } else {
        QMessageBox::warning(
            this, QStringLiteral("全屏助手"),
            QStringLiteral("转换失败：该窗口可能是独占全屏且不允许修改。\n"
                           "请在游戏内画面设置里手动选择「无边框 / Borderless Fullscreen」。"));
    }
}

// ---------------- 向导 / 热键 ----------------
void MainWindow::onOpenGuide()
{
    SetupWizard wiz(this);
    wiz.exec();
    QSettings st;
    st.setValue("ui/guideSeen", true);
}

void MainWindow::onPreviewClicked()
{
    // 已经有一个预览窗就只重启播放
    OverlayWindow *preview = nullptr;
    const auto list = overlayWindows();
    for (OverlayWindow *o : list) {
        if (o->isPreviewMode()) {
            preview = o;
            break;
        }
    }

    if (!preview) {
        preview = new OverlayWindow(true);
        preview->setAttribute(Qt::WA_DeleteOnClose);
        preview->show();
        hookOverlay(preview);        // 预览数据也要推给 OBS 叠加页
        statusBar()->showMessage(
            QStringLiteral("预览中：7 档心率阶段循环演示，右上角可拖动 / 锁定"), 6000);
    } else {
        preview->show();
        preview->raise();
    }

    if (!m_previewTimer) {
        m_previewTimer = new QTimer(this);
        m_previewTimer->setInterval(400);
        connect(m_previewTimer, &QTimer::timeout, this, &MainWindow::onPreviewTick);
    }
    m_previewStep = 0;
    if (!m_previewTimer->isActive())
        m_previewTimer->start();
}

void MainWindow::onPreviewTick()
{
    // 7 档各停留 6 个 tick（约 2.4 秒），带一点正弦抖动，波形才有起伏
    static const int kStages[7] = { 48, 58, 74, 96, 116, 138, 162 };

    const int total  = 7 * 6;
    const int idx    = (m_previewStep / 6) % 7;
    const int base   = kStages[idx];
    const int wobble = int(qSin(m_previewStep * 0.85) * 4.0);
    const int bpm    = qBound(35, base + wobble, 199);

    m_previewStep = (m_previewStep + 1) % total;

    bool any = false;
    const auto list = overlayWindows();
    for (OverlayWindow *o : list) {
        if (o->isPreviewMode()) {
            o->previewBpm(bpm);
            any = true;
        }
    }
    if (!any) {
        m_previewTimer->stop();
        m_previewStep = 0;
    }
}

// ---------------- 显示开关：压力值 / 波形图 ----------------
void MainWindow::onDisplayToggled()
{
    const bool showZone = m_showZoneCheck->isChecked();
    const bool showWave = m_showWaveCheck->isChecked();

    QSettings st;
    st.setValue("overlay/showZone", showZone);
    st.setValue("overlay/showWave", showWave);

    const auto list = overlayWindows();
    for (OverlayWindow *o : list) {
        o->setZoneVisible(showZone);
        o->setWaveVisible(showWave);
    }

    QStringList on;
    if (showZone) on << QStringLiteral("压力值");
    if (showWave) on << QStringLiteral("波形图");
    statusBar()->showMessage(
        on.isEmpty() ? QStringLiteral("悬浮窗只显示心率数字")
                     : QStringLiteral("显示：♥ 数字 + %1").arg(on.join(QStringLiteral(" + "))),
        3000);
}

void MainWindow::onScaleChanged(int value)
{
    m_scaleValue->setText(QStringLiteral("%1%").arg(value));

    const qreal s = value / 100.0;
    QSettings().setValue("overlay/scale", s);

    const auto list = overlayWindows();
    for (OverlayWindow *o : list)
        o->setScale(s);
}

void MainWindow::onWaveScaleChanged(int value)
{
    m_waveScaleValue->setText(QStringLiteral("%1%").arg(value));

    const qreal s = value / 100.0;
    QSettings().setValue("overlay/waveScale", s);

    const auto list = overlayWindows();
    for (OverlayWindow *o : list)
        o->setWaveScale(s);
}

void MainWindow::onThemeToggled()
{
    Theme::setMode(Theme::isDark() ? Theme::Mode::Light : Theme::Mode::Dark);
    QSettings().setValue("ui/dark", Theme::isDark());
    qApp->setStyleSheet(Theme::styleSheet());
    applyTheme();
    for (OverlayWindow *o : overlayWindows())
        o->refreshTheme();
}

// 只更新按钮上的字与提示，不发样式表
void MainWindow::applyTheme()
{
    if (!m_themeBtn)
        return;
    if (Theme::isDark()) {
        m_themeBtn->setText(QStringLiteral("☀ 日间"));
        m_themeBtn->setToolTip(QStringLiteral("当前是夜间配色，点一下换日间"));
    } else {
        m_themeBtn->setText(QStringLiteral("🌙 夜间"));
        m_themeBtn->setToolTip(QStringLiteral("当前是日间配色，点一下换夜间"));
    }
}

void MainWindow::onGlobalHotkey(int id)
{
    const auto list = overlayWindows();
    if (id == HotkeyConst::IdToggleLock) {
        // 以第一个窗口的当前状态取反再统一应用，
        // 保证按钮、热键、托盘三处永远一致
        const bool target = list.isEmpty() ? false : !list.first()->isLocked();
        applyLockToAll(target);
        return;
    }
    for (OverlayWindow *o : list)
        o->toggleVisibleSafe();
}

// ===========================================================================
//  热键配置
// ===========================================================================
void MainWindow::loadHotkeySettings()
{
    QList<HotkeyBinding> defs = defaultHotkeyBindings();

    QSettings st;
    auto read = [&st](const char *key, quint32 fallback) -> quint32 {
        bool ok = false;
        const uint v = st.value(QLatin1String(key), fallback).toUInt(&ok);
        return ok ? v : fallback;
    };

    HotkeyBinding lockB{ HotkeyConst::IdToggleLock, 0, 0 };
    HotkeyBinding visB { HotkeyConst::IdToggleVisible, 0, 0 };

    for (const HotkeyBinding &d : defs) {
        if (d.id == HotkeyConst::IdToggleLock)  lockB = d;
        if (d.id == HotkeyConst::IdToggleVisible) visB = d;
    }

    const quint32 lockVkSaved = read("hotkey/lockVk", lockB.vk);
    const quint32 lockModsSaved = read("hotkey/lockMods", lockB.mods);
    if (lockVkSaved)
        lockB.vk = lockVkSaved;
    if (lockModsSaved)
        lockB.mods = lockModsSaved;

    const quint32 visVkSaved = read("hotkey/visVk", visB.vk);
    const quint32 visModsSaved = read("hotkey/visMods", visB.mods);
    if (visVkSaved)
        visB.vk = visVkSaved;
    if (visModsSaved)
        visB.mods = visModsSaved;

    if (m_hotkeys)
        m_hotkeys->setBindings({ lockB, visB });

    m_lockHotkeyText = hotkeyText(lockB.mods, lockB.vk);
    m_visHotkeyText  = hotkeyText(visB.mods, visB.vk);

    if (m_lockHotkeyEdit)
        m_lockHotkeyEdit->setHotkey(lockB.mods, lockB.vk);
    if (m_visHotkeyEdit)
        m_visHotkeyEdit->setHotkey(visB.mods, visB.vk);
}

void MainWindow::saveHotkeySettings()
{
    if (!m_hotkeys)
        return;
    QSettings st;
    for (const HotkeyBinding &b : m_hotkeys->bindings()) {
        if (b.id == HotkeyConst::IdToggleLock) {
            st.setValue(QStringLiteral("hotkey/lockVk"),   b.vk);
            st.setValue(QStringLiteral("hotkey/lockMods"), b.mods);
        } else if (b.id == HotkeyConst::IdToggleVisible) {
            st.setValue(QStringLiteral("hotkey/visVk"),   b.vk);
            st.setValue(QStringLiteral("hotkey/visMods"), b.mods);
        }
    }
}

void MainWindow::applyHotkeyBindings()
{
    if (!m_hotkeys)
        return;
    m_hotkeys->setBindings({ HotkeyBinding{ HotkeyConst::IdToggleLock,
                                            m_lockHotkeyEdit ? m_lockHotkeyEdit->hotkeyVk() : 'L',
                                            m_lockHotkeyEdit ? m_lockHotkeyEdit->hotkeyMods() : (HotkeyConst::ModControl | HotkeyConst::ModAlt) },
                             HotkeyBinding{ HotkeyConst::IdToggleVisible,
                                            m_visHotkeyEdit ? m_visHotkeyEdit->hotkeyVk() : 'H',
                                            m_visHotkeyEdit ? m_visHotkeyEdit->hotkeyMods() : (HotkeyConst::ModControl | HotkeyConst::ModAlt) } });
    saveHotkeySettings();

    for (const HotkeyBinding &b : m_hotkeys->bindings()) {
        const QString text = hotkeyText(b.mods, b.vk);
        if (b.id == HotkeyConst::IdToggleLock)
            m_lockHotkeyText = text;
        else if (b.id == HotkeyConst::IdToggleVisible)
            m_visHotkeyText = text;
    }
}

void MainWindow::onHotkeyEdited(int id)
{
    HotkeyEdit *edited = (id == HotkeyConst::IdToggleLock) ? m_lockHotkeyEdit : m_visHotkeyEdit;
    HotkeyEdit *other  = (id == HotkeyConst::IdToggleLock) ? m_visHotkeyEdit : m_lockHotkeyEdit;
    if (!edited)
        return;

    const quint32 vk   = edited->hotkeyVk();
    const quint32 mods = edited->hotkeyMods();

    // 冲突：两个功能不能共用一个组合键
    if (other && other->hotkeyVk() == vk && other->hotkeyMods() == mods) {
        // 回滚到保存过的那份配置
        quint32 oldVk = (id == HotkeyConst::IdToggleLock) ? 'L' : 'H';
        quint32 oldMods = HotkeyConst::ModControl | HotkeyConst::ModAlt;
        if (m_hotkeys) {
            for (const HotkeyBinding &b : m_hotkeys->bindings()) {
                if (b.id == id) { oldVk = b.vk; oldMods = b.mods; break; }
            }
        }
        edited->setHotkey(oldMods, oldVk);
        statusBar()->showMessage(
            QStringLiteral("这个组合键已经用于另一个功能了，换一个吧"), 4000);
        return;
    }

    applyHotkeyBindings();
    statusBar()->showMessage(
        QStringLiteral("热键已更新：%1 锁定/编辑 · %2 显示/隐藏")
            .arg(m_lockHotkeyText, m_visHotkeyText), 4000);
}

void MainWindow::applyLockToAll(bool locked)
{
    const auto list = overlayWindows();
    for (OverlayWindow *o : list)
        o->setLocked(locked);        // setLocked → emit lockChanged → syncLockUi
    syncLockUi(locked);
}

void MainWindow::syncLockUi(bool locked)
{
    if (m_lockCheck) {
        m_lockCheck->blockSignals(true);
        m_lockCheck->setChecked(locked);
        m_lockCheck->blockSignals(false);
    }
    if (m_actLock) {
        m_actLock->blockSignals(true);
        m_actLock->setChecked(locked);
        m_actLock->setText(locked ? QStringLiteral("解除锁定（恢复编辑）")
                                  : QStringLiteral("锁定（鼠标穿透）"));
        m_actLock->blockSignals(false);
    }
}

void MainWindow::onLockToggled(bool locked)
{
    applyLockToAll(locked);
}

void MainWindow::onObsToggled(bool on)
{
    if (!m_http)
        return;

    if (on) {
        if (!m_http->start()) {
            m_obsCheck->blockSignals(true);
            m_obsCheck->setChecked(false);
            m_obsCheck->blockSignals(false);
            m_obsUrl->setText(QStringLiteral("启动失败：端口被占用"));
            m_obsCopyBtn->setEnabled(false);
            QMessageBox::warning(this, QStringLiteral("提示"),
                                 QStringLiteral("叠加页没能启动：18700-18709 端口都被占用了。"));
            return;
        }
        const QString url = QStringLiteral("http://127.0.0.1:%1").arg(m_http->port());
        m_obsUrl->setText(url);
        m_obsCopyBtn->setEnabled(true);
        QSettings().setValue("obs/enabled", true);
        // 已经开着的悬浮窗补接推送（先开窗、后勾选的情况）
        const auto existing = overlayWindows();
        for (OverlayWindow *o : existing)
            hookOverlay(o);
        statusBar()->showMessage(QStringLiteral("叠加页已启动：%1").arg(url), 5000);
    } else {
        m_http->stop();
        m_obsUrl->setText(QStringLiteral("未启动"));
        m_obsCopyBtn->setEnabled(false);
        QSettings().setValue("obs/enabled", false);
        statusBar()->showMessage(QStringLiteral("叠加页已关闭"), 3000);
    }
}
