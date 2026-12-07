#include "overlaywindow.h"
#include "heartrateclient.h"
#include "waveoverlay.h"
#include "winoverlay.h"
#include "theme.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTimer>
#include <QMovie>
#include <QMenu>
#include <QAction>
#include <QSize>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QCloseEvent>
#include <QShowEvent>
#include <QSettings>
#include <QScreen>
#include <QGuiApplication>
#include <QGraphicsDropShadowEffect>
#include <QStyle>

namespace {

// 透明背景上的文字必须自带一圈黑影，否则遇到浅色游戏画面就看不见了
void addOutlineGlow(QLabel *l, int blur = 10, int alpha = 210)
{
    if (!l)
        return;
    auto *eff = new QGraphicsDropShadowEffect(l);
    eff->setBlurRadius(blur);
    eff->setColor(QColor(0, 0, 0, alpha));
    eff->setOffset(0, 0);
    l->setGraphicsEffect(eff);
}

constexpr int kBpmFontPx  = 54;
constexpr int kZoneFontPx = 20;

// 悬浮窗固定配色：平时近白，只有心率很高才转红；波形始终一种青色
const QColor kHudNormal(0xF2, 0xF6, 0xFC);
const QColor kHudAlert(0xFF, 0x5C, 0x5C);
// 波形颜色跟随卡片底色：深色卡片用青白，浅色卡片用深蓝灰（否则白线在白卡上看不见）
QColor waveAccentColor()
{
    return Theme::isDark() ? QColor(0xE8, 0xF6, 0xFF) : QColor(0x26, 0x31, 0x3F);
}
constexpr int kHotBpm = 125;          // 达到「高压」及以上才变红

} // namespace

OverlayWindow::OverlayWindow(const QBluetoothDeviceInfo &device, QWidget *parent)
    : QWidget(parent)
{
    m_preview = false;

    // 无边框 + 置顶 + 工具窗口（不进任务栏 / Alt-Tab）；不主动激活
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setWindowTitle(QStringLiteral("心率悬浮窗"));

    buildUi();
    initBlinkTimer();

    // ---- 蓝牙客户端 ----
    m_client = new HeartRateClient(device, this);
    connect(m_client, &HeartRateClient::bpmChanged,
            this, &OverlayWindow::onBpm);
    connect(m_client, &HeartRateClient::stateChanged,
            this, &OverlayWindow::onState);
    connect(m_client, &HeartRateClient::failed, this, [this](const QString &reason) {
        m_deviceLabel->setText(QStringLiteral("连接失败"));
        m_zoneLabel->setText(QStringLiteral("未连接"));
        m_zoneLabel->setStyleSheet(
            QString("color:#FF5C6C; font-size:%1px; font-weight:800; letter-spacing:3px;")
                .arg(zonePx()));
        Q_UNUSED(reason)
    });
    m_client->start();

    refreshLockVisual();

    // 初始状态
    onState(static_cast<int>(HeartRateClient::Connecting));

    // 先按内容确定窗口尺寸，再按真实宽度定位（否则 width() 不准）
    applyDisplayPrefs();   // 套用「显示压力值 / 显示波形图」开关 + 缩放
    applyScale();
    adjustSize();
    placeInitial();
    placeWaveInitial();
}

// ---------------------------------------------------------------------------
//  预览模式：不连蓝牙，完全靠 previewBpm() 驱动，用来在没有手环时看效果
// ---------------------------------------------------------------------------
OverlayWindow::OverlayWindow(bool previewMode, QWidget *parent)
    : QWidget(parent)
{
    Q_UNUSED(previewMode)
    m_preview = true;

    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setWindowTitle(QStringLiteral("心率悬浮窗（预览）"));

    buildUi();
    initBlinkTimer();

    m_deviceLabel->setText(QStringLiteral("预览 · 模拟数据"));
    m_statusDot->setStyleSheet(
        QStringLiteral("background:#F2D94E; border-radius:4px;"));

    refreshLockVisual();
    applyDisplayPrefs();   // 套用「显示压力值 / 显示波形图」开关 + 缩放
    applyScale();
    adjustSize();
    placeInitial();
    placeWaveInitial();
}

void OverlayWindow::initBlinkTimer()
{
    m_blinkTimer = new QTimer(this);
    m_blinkTimer->setInterval(140);
    connect(m_blinkTimer, &QTimer::timeout, this, [this]() {
        m_blinkOn = !m_blinkOn;
        applyBpmColor();
    });
}

void OverlayWindow::placeInitial()
{
    // ---- 恢复上次位置，否则默认贴屏幕右侧 ----
    QSettings st;
    QPoint saved;
    if (!m_preview)
        saved = st.value("overlay/pos").toPoint();

    if (saved.isNull() || saved.x() < -10000 || saved.y() < -10000) {
        QScreen *scr = QGuiApplication::primaryScreen();
        if (scr) {
            const QRect g = scr->availableGeometry();
            saved = QPoint(g.right() - width() - 40, g.top() + 90);
        }
    }
    move(saved);
}

void OverlayWindow::placeWaveInitial()
{
    if (!m_wave)
        return;

    QSettings st;
    QPoint saved;
    if (!m_preview)
        saved = st.value("overlay/wavePos").toPoint();

    if (saved.isNull() || saved.x() < -10000 || saved.y() < -10000) {
        // 默认贴在主窗正下方、水平居中；额外留 20px，避开文字的黑色描边模糊
        const int cx = x() + (width() - m_wave->width()) / 2;
        saved = QPoint(cx, y() + height() + 20);
    }
    m_wave->move(saved);
    m_wave->markPlaced();      // 告诉波形窗：位置由我负责，别用兜底定位
    m_laidOut = true;

    // 用户自己拖动波形窗后，缩放时就不再自动重排
    connect(m_wave, &WaveOverlay::movedByUser, this, [this]() { m_wavePinned = true; });
}

void OverlayWindow::previewBpm(int bpm)
{
    onBpm(bpm);
}

OverlayWindow::~OverlayWindow()
{
    if (m_movie)
        m_movie->stop();
}

QString OverlayWindow::titleDevice() const
{
    return m_client ? m_client->deviceName() : QStringLiteral("心率悬浮窗");
}

void OverlayWindow::buildUi()
{
    // 根布局完全透明，没有卡片、没有边框
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(4);
    setMinimumWidth(196);

    // ---------- 顶部状态行（只在编辑模式出现）----------
    m_topRow = new QWidget(this);
    auto *topRow = new QHBoxLayout(m_topRow);
    topRow->setContentsMargins(2, 0, 2, 0);
    topRow->setSpacing(7);

    m_statusDot = new QLabel(m_topRow);
    m_statusDot->setFixedSize(9, 9);
    m_statusDot->setStyleSheet("background:#8A97AB; border-radius:4px;");

    m_deviceLabel = new QLabel(m_topRow);
    m_deviceLabel->setText(QStringLiteral("准备连接…"));
    m_deviceLabel->setStyleSheet(
        QString("color:#D7E1F0; font-size:%1px; font-weight:600;")
            .arg(qMax(9, qRound(11 * m_scale))));
    addOutlineGlow(m_deviceLabel, 8, 220);

    m_lockBtn = new QPushButton(QStringLiteral("🔒 锁定"), m_topRow);
    m_lockBtn->setObjectName("Ghost");
    m_lockBtn->setFixedHeight(24);
    m_lockBtn->setCursor(Qt::PointingHandCursor);
    m_lockBtn->setToolTip(QStringLiteral("进入游戏模式：鼠标穿透、不抢焦点"));
    connect(m_lockBtn, &QPushButton::clicked, this, &OverlayWindow::toggleLocked);

    m_closeBtn = new QPushButton(QStringLiteral("✕"), m_topRow);
    m_closeBtn->setObjectName("Ghost");
    m_closeBtn->setFixedSize(24, 24);
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setToolTip(QStringLiteral("关闭悬浮窗"));
    connect(m_closeBtn, &QPushButton::clicked, this, &QWidget::close);

    topRow->addWidget(m_statusDot);
    topRow->addWidget(m_deviceLabel, 1);
    topRow->addWidget(m_lockBtn);
    topRow->addWidget(m_closeBtn);
    root->addWidget(m_topRow);

    // ---------- 主数值区：♥ + 数字 + 阶段 ----------
    auto *midRow = new QHBoxLayout();
    midRow->setContentsMargins(2, 0, 2, 0);
    midRow->setSpacing(8);

    const int gifPx = qMax(24, qRound(46 * m_scale));
    m_gifLabel = new QLabel(this);
    m_gifLabel->setFixedSize(gifPx, gifPx);
    m_gifLabel->setAlignment(Qt::AlignCenter);
    m_movie = new QMovie(QStringLiteral(":/resource/HeartBeat.gif"), QByteArray(), this);
    if (m_movie->isValid()) {
        m_movie->setScaledSize(QSize(gifPx, gifPx));
        m_gifLabel->setMovie(m_movie);
        m_movie->start();
    } else {
        m_gifLabel->setText(QStringLiteral("♥"));
        m_gifLabel->setStyleSheet("color:#FF5C6C; font-size:34px;");
    }

    auto *numCol = new QVBoxLayout();
    numCol->setSpacing(0);
    numCol->setContentsMargins(0, 0, 0, 0);

    auto *numRow = new QHBoxLayout();
    numRow->setSpacing(4);
    numRow->setContentsMargins(0, 0, 0, 0);

    m_bpmLabel = new QLabel(QStringLiteral("--"), this);
    m_bpmLabel->setStyleSheet(
        QString("color:#8A97AB; font-size:%1px; font-weight:800;").arg(bpmPx()));
    m_bpmLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    addOutlineGlow(m_bpmLabel, 14, 230);

    numRow->addWidget(m_bpmLabel);
    numRow->addStretch(1);

    m_zoneLabel = new QLabel(QStringLiteral("未佩戴"), this);
    m_zoneLabel->setStyleSheet(
        QString("color:#8A97AB; font-size:%1px; font-weight:800; letter-spacing:3px;")
            .arg(zonePx()));
    addOutlineGlow(m_zoneLabel, 12, 230);

    numCol->addLayout(numRow);
    numCol->addWidget(m_zoneLabel);

    midRow->addWidget(m_gifLabel, 0, Qt::AlignVCenter);
    midRow->addLayout(numCol, 1);
    root->addLayout(midRow);

    // ---------- 独立波形窗 ----------
    m_wave = new WaveOverlay(this);
    m_wave->setPreviewMode(m_preview);
    m_wave->setAccentColor(waveAccentColor());
    m_wave->show();
}

void OverlayWindow::refreshTheme()
{
    if (m_wave)
        m_wave->setAccentColor(waveAccentColor());
    update();
}

void OverlayWindow::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    if (!m_nativeReady) {
        // 延后一拍，确保原生窗口句柄已创建
        QTimer::singleShot(0, this, [this]() { applyNativeStyles(); });
    }
}

void OverlayWindow::applyNativeStyles()
{
    if (m_nativeReady)
        return;
    m_nativeReady = true;
    void *h = reinterpret_cast<void *>(winId());
    WinOverlay::makeOverlayWindow(h);
    WinOverlay::setClickThrough(h, m_locked);
}

void OverlayWindow::setLocked(bool locked)
{
    m_locked = locked;
    refreshLockVisual();
    // 状态行 / 提示语显隐会改变高度，重新贴合内容
    adjustSize();
    if (m_nativeReady)
        WinOverlay::setClickThrough(reinterpret_cast<void *>(winId()), m_locked);
    if (m_wave)
        m_wave->setLocked(m_locked);
    emit lockChanged(m_locked);
}

void OverlayWindow::setZoneVisible(bool on)
{
    m_showZone = on;
    if (m_zoneLabel)
        m_zoneLabel->setVisible(on);
    adjustSize();
}

void OverlayWindow::setWaveVisible(bool on)
{
    m_showWave = on;
    if (!m_wave)
        return;
    if (on) {
        m_wave->show();
        m_wave->setLocked(m_locked);
    } else {
        m_wave->hide();
    }
}

bool OverlayWindow::isZoneVisible() const
{
    return m_showZone;
}

bool OverlayWindow::isWaveVisible() const
{
    return m_showWave;
}

// 读界面上的显示开关 + 缩放（新建窗口时套用）
void OverlayWindow::applyDisplayPrefs()
{
    QSettings st;
    setZoneVisible(st.value("overlay/showZone", true).toBool());
    setWaveVisible(st.value("overlay/showWave", true).toBool());
    m_scale = qBound(0.6, st.value("overlay/scale", 1.0).toDouble(), 2.5);
    m_waveScale = qBound(0.6, st.value("overlay/waveScale", 1.0).toDouble(), 2.5);
}

int OverlayWindow::bpmPx() const
{
    return qRound(kBpmFontPx * m_scale);
}

int OverlayWindow::zonePx() const
{
    return qRound(kZoneFontPx * m_scale);
}

void OverlayWindow::setScale(qreal s)
{
    m_scale = qBound(0.6, s, 2.5);
    applyScale();
    if (!m_preview)
        QSettings().setValue("overlay/scale", m_scale);
}

void OverlayWindow::applyScale()
{
    // 数字、阶段、图标、心跳动画一起放大缩小
    const int bpmF  = bpmPx();
    const int zoneF = zonePx();
    const int gifPx = qMax(24, qRound(46 * m_scale));

    if (m_gifLabel) {
        m_gifLabel->setFixedSize(gifPx, gifPx);
        if (m_movie && m_movie->isValid())
            m_movie->setScaledSize(QSize(gifPx, gifPx));
        m_gifLabel->setStyleSheet(
            QString("color:#FF5C6C; font-size:%1px;").arg(qRound(34 * m_scale)));
    }
    if (m_deviceLabel)
        m_deviceLabel->setStyleSheet(
            QString("color:#D7E1F0; font-size:%1px; font-weight:600;")
                .arg(qMax(9, qRound(11 * m_scale))));
    if (m_lockBtn)
        m_lockBtn->setFixedHeight(qMax(18, qRound(24 * m_scale)));
    if (m_closeBtn)
        m_closeBtn->setFixedSize(qMax(18, qRound(24 * m_scale)),
                                 qMax(18, qRound(24 * m_scale)));
    if (m_statusDot)
        m_statusDot->setFixedSize(qMax(6, qRound(9 * m_scale)),
                                  qMax(6, qRound(9 * m_scale)));

    if (m_zoneLabel) {
        m_zoneLabel->setStyleSheet(
            QString("color:%1; font-size:%2px; font-weight:800; letter-spacing:3px;")
                .arg(m_alert ? kHudAlert.name() : kHudNormal.name())
                .arg(zoneF));
    }
    if (m_bpmLabel) {
        const QColor c = (m_alert && m_blinkOn) ? QColor(QStringLiteral("#FFFFFF"))
                                                : (m_alert ? kHudAlert : kHudNormal);
        m_bpmLabel->setStyleSheet(
            QString("color:%1; font-size:%2px; font-weight:800;")
                .arg(c.name())
                .arg(bpmF));
    }

    setMinimumWidth(qRound(196 * m_scale));
    adjustSize();

    clampToScreen();

    if (m_wave) {
        m_wave->setScale(m_waveScale);
        if (m_laidOut && !m_wavePinned)
            repositionWaveBelow();
    }
}

// 放大后别让窗口跑出屏幕
void OverlayWindow::clampToScreen()
{
    QScreen *scr = QGuiApplication::screenAt(frameGeometry().center());
    if (!scr)
        scr = QGuiApplication::primaryScreen();
    if (!scr)
        return;
    const QRect g = scr->availableGeometry();
    QPoint p = pos();
    p.setX(qBound(g.left(), p.x(), qMax(g.left(), g.right() - width())));
    p.setY(qBound(g.top(),  p.y(), qMax(g.top(),  g.bottom() - height())));
    if (p != pos())
        move(p);
}

void OverlayWindow::setWaveScale(qreal s)
{
    m_waveScale = qBound(0.6, s, 2.5);
    if (!m_wave)
        return;
    m_wave->setScale(m_waveScale);
    if (m_laidOut && !m_wavePinned)
        repositionWaveBelow();
    if (!m_preview)
        QSettings().setValue("overlay/waveScale", m_waveScale);
}

// 缩放后把波形窗重新贴到主窗下方（用户没手动拖过时）
void OverlayWindow::repositionWaveBelow()
{
    if (!m_wave)
        return;
    QScreen *scr = QGuiApplication::screenAt(frameGeometry().center());
    if (!scr)
        scr = QGuiApplication::primaryScreen();
    const QRect g = scr ? scr->availableGeometry()
                        : QRect(0, 0, 1920, 1080);

    int cx = x() + (width() - m_wave->width()) / 2;
    int cy = y() + height() + qRound(20 * m_scale);

    cx = qBound(g.left(), cx, qMax(g.left(), g.right() - m_wave->width()));
    cy = qBound(g.top(),  cy, qMax(g.top(),  g.bottom() - m_wave->height()));
    m_wave->move(cx, cy);
}

void OverlayWindow::toggleLocked()
{
    setLocked(!m_locked);
}

void OverlayWindow::toggleVisibleSafe()
{
    const bool showing = isVisible();
    if (showing) {
        saveGeometryToSettings();
        hide();
        if (m_wave)
            m_wave->hide();
    } else {
        show();
        if (m_nativeReady)
            WinOverlay::setClickThrough(reinterpret_cast<void *>(winId()), m_locked);
        if (m_wave) {
            m_wave->show();
            m_wave->setLocked(m_locked);
        }
    }
}

void OverlayWindow::refreshLockVisual()
{
    const bool editing = !m_locked;
    if (m_topRow)
        m_topRow->setVisible(editing);     // 游戏模式下设备名/按钮全部消失
}

void OverlayWindow::onState(int state)
{
    switch (static_cast<HeartRateClient::State>(state)) {
    case HeartRateClient::Connecting:
        m_statusDot->setStyleSheet("background:#5B8DEF; border-radius:4px;");
        m_deviceLabel->setText(QStringLiteral("连接中…"));
        break;
    case HeartRateClient::Connected:
        m_statusDot->setStyleSheet("background:#F2D94E; border-radius:4px;");
        m_deviceLabel->setText(QStringLiteral("发现服务…"));
        break;
    case HeartRateClient::Subscribed:
        m_statusDot->setStyleSheet("background:#3DDC84; border-radius:4px;");
        m_deviceLabel->setText(titleDevice());
        break;
    case HeartRateClient::Failed:
        m_statusDot->setStyleSheet("background:#FF5C6C; border-radius:4px;");
        m_deviceLabel->setText(QStringLiteral("连接失败"));
        break;
    default:
        m_statusDot->setStyleSheet("background:#8A97AB; border-radius:4px;");
        m_deviceLabel->setText(QStringLiteral("未连接"));
        break;
    }
}

void OverlayWindow::onBpm(int bpm)
{
    if (bpm <= 0) {
        m_bpmLabel->setText(QStringLiteral("--"));
        m_bpmLabel->setStyleSheet(
            QString("color:#8A97AB; font-size:%1px; font-weight:800;").arg(bpmPx()));
        m_zoneLabel->setText(QStringLiteral("未佩戴"));
        m_zoneLabel->setStyleSheet(
            QString("color:#8A97AB; font-size:%1px; font-weight:800; letter-spacing:3px;")
                .arg(zonePx()));
        m_alert = false;
        m_blinkTimer->stop();
        if (m_wave)
            m_wave->pushSample(0);
        emit bpmUpdated(0, QStringLiteral("未佩戴"), QStringLiteral("#8A97AB"));
        return;
    }

    m_bpm = bpm;
    m_bpmLabel->setText(QString::number(bpm));
    updateZoneVisual(bpm);
    if (m_wave)
        m_wave->pushSample(bpm);
    emit bpmUpdated(bpm, m_zone.name, m_zone.color.name());
}

void OverlayWindow::updateZoneVisual(int bpm)
{
    m_zone = zoneForBpm(bpm);
    m_zoneLabel->setText(m_zone.name);

    // 只有心率特别高才变红，其余一律近白；波形永远保持青色
    const bool hot = (bpm >= kHotBpm);
    m_alert = hot;
    const QColor hud = hot ? kHudAlert : kHudNormal;

    m_zoneLabel->setStyleSheet(
        QString("color:%1; font-size:%2px; font-weight:800; letter-spacing:3px;")
            .arg(hud.name())
            .arg(zonePx()));

    if (hot) {
        // 心跳越快，闪得越急；红色与亮白交替
        const int interval = qBound(120, (60000 / qMax(60, bpm)) / 2, 420);
        m_blinkTimer->setInterval(interval);
        if (!m_blinkTimer->isActive()) {
            m_blinkOn = true;
            m_blinkTimer->start();
        }
        applyBpmColor();
    } else {
        m_blinkTimer->stop();
        m_blinkOn = false;
        m_bpmLabel->setStyleSheet(
            QString("color:%1; font-size:%2px; font-weight:800;")
                .arg(hud.name())
                .arg(bpmPx()));
    }
}

void OverlayWindow::applyBpmColor()
{
    QColor c = m_alert ? kHudAlert : kHudNormal;
    if (m_alert && m_blinkOn)
        c = QColor(QStringLiteral("#FFFFFF"));
    m_bpmLabel->setStyleSheet(
        QString("color:%1; font-size:%2px; font-weight:800;")
            .arg(c.name())
            .arg(bpmPx()));
}

// ---------------- 鼠标拖动（仅编辑模式；游戏模式已穿透收不到事件）----------------
void OverlayWindow::mousePressEvent(QMouseEvent *e)
{
    if (!m_locked && e->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragOffset = e->globalPosition().toPoint() - frameGeometry().topLeft();
    }
    QWidget::mousePressEvent(e);
}

void OverlayWindow::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_locked && m_dragging && (e->buttons() & Qt::LeftButton)) {
        const QPoint from = pos();
        move(e->globalPosition().toPoint() - m_dragOffset);
        // 波形窗跟着走，保持相对位置
        if (m_wave && m_wave->isVisible())
            m_wave->move(m_wave->pos() + (pos() - from));
    }
    QWidget::mouseMoveEvent(e);
}

void OverlayWindow::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        if (m_dragging)
            saveGeometryToSettings();
        m_dragging = false;
    }
    QWidget::mouseReleaseEvent(e);
}

void OverlayWindow::contextMenuEvent(QContextMenuEvent *e)
{
    if (m_locked) {
        QWidget::contextMenuEvent(e);
        return;
    }
    QMenu menu(this);
    QAction *actLock = menu.addAction(QStringLiteral("🔒 锁定 · 游戏模式（鼠标穿透）"));
    menu.addSeparator();
    QAction *actHide = menu.addAction(QStringLiteral("隐藏悬浮窗"));
    QAction *actClose = menu.addAction(QStringLiteral("关闭悬浮窗"));

    QAction *chosen = menu.exec(e->globalPos());
    if (chosen == actLock)
        toggleLocked();
    else if (chosen == actHide)
        toggleVisibleSafe();
    else if (chosen == actClose)
        close();
}

void OverlayWindow::closeEvent(QCloseEvent *e)
{
    saveGeometryToSettings();
    if (m_wave)
        m_wave->close();
    if (m_client)
        m_client->stop();
    emit closed();
    QWidget::closeEvent(e);
}

void OverlayWindow::saveGeometryToSettings()
{
    if (m_preview)
        return;              // 预览窗口不要污染真实悬浮窗的位置
    QSettings st;
    st.setValue("overlay/pos", pos());
}