#include "waveoverlay.h"
#include "heartwavewidget.h"
#include "winoverlay.h"

#include <QVBoxLayout>
#include <QTimer>
#include <QMenu>
#include <QAction>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QShowEvent>
#include <QSettings>
#include <QScreen>
#include <QGuiApplication>

WaveOverlay::WaveOverlay(QWidget *parent)
    : QWidget(parent)
{
    // 和主窗同款：无边框、置顶、工具窗口、背景完全透明
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setWindowTitle(QStringLiteral("心率波形"));

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(6, 6, 6, 6);   // 留一点边给描边/点光晕
    lay->setSpacing(0);

    m_wave = new HeartWaveWidget(this);
    m_wave->setTransparent(true);          // 不要底板，纯曲线
    lay->addWidget(m_wave);

    setScale(1.0);
}

void WaveOverlay::setScale(qreal s)
{
    m_scale = qBound(0.6, s, 2.5);
    const int w = qRound(260 * m_scale);
    const int h = qMax(40, qRound(84 * m_scale));
    if (m_wave)
        m_wave->setFixedSize(w, h);
    setFixedSize(w + 12, h + 12);          // 留出描边/光晕的余量
}

void WaveOverlay::pushSample(int bpm)
{
    if (m_wave)
        m_wave->pushSample(bpm);
}

void WaveOverlay::clear()
{
    if (m_wave)
        m_wave->clear();
}

void WaveOverlay::setAccentColor(const QColor &c)
{
    if (m_wave)
        m_wave->setAccentColor(c);
}

void WaveOverlay::setLocked(bool locked)
{
    m_locked = locked;
    if (m_nativeReady)
        WinOverlay::setClickThrough(reinterpret_cast<void *>(winId()), m_locked);
}

void WaveOverlay::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    if (!m_nativeReady) {
        QTimer::singleShot(0, this, [this]() {
            applyNativeStyles();
            if (m_placed)
                return;            // 主窗已经摆好了，别再动
            // 兜底：主窗没管我时自己贴屏幕右侧
            QSettings st;
            QPoint saved;
            if (!m_preview)
                saved = st.value("overlay/wavePos").toPoint();
            if (saved.isNull() || saved.x() < -10000 || saved.y() < -10000) {
                if (QScreen *scr = QGuiApplication::primaryScreen()) {
                    const QRect g = scr->availableGeometry();
                    saved = QPoint(g.right() - width() - 40, g.top() + 240);
                }
            }
            move(saved);
        });
    }
}

void WaveOverlay::applyNativeStyles()
{
    if (m_nativeReady)
        return;
    m_nativeReady = true;
    void *h = reinterpret_cast<void *>(winId());
    WinOverlay::makeOverlayWindow(h);
    WinOverlay::setClickThrough(h, m_locked);
}

void WaveOverlay::mousePressEvent(QMouseEvent *e)
{
    if (!m_locked && e->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragOffset = e->globalPosition().toPoint() - frameGeometry().topLeft();
    }
    QWidget::mousePressEvent(e);
}

void WaveOverlay::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_locked && m_dragging && (e->buttons() & Qt::LeftButton))
        move(e->globalPosition().toPoint() - m_dragOffset);
    QWidget::mouseMoveEvent(e);
}

void WaveOverlay::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        if (m_dragging) {
            saveGeometryToSettings();
            emit movedByUser();     // 用户定过位了，之后缩放不再自动重排
        }
        m_dragging = false;
    }
    QWidget::mouseReleaseEvent(e);
}

void WaveOverlay::contextMenuEvent(QContextMenuEvent *e)
{
    if (m_locked) {
        QWidget::contextMenuEvent(e);
        return;
    }
    QMenu menu(this);
    QAction *actHide = menu.addAction(QStringLiteral("隐藏波形"));
    if (menu.exec(e->globalPos()) == actHide) {
        saveGeometryToSettings();
        hide();
    }
}

void WaveOverlay::saveGeometryToSettings()
{
    if (m_preview)
        return;
    QSettings st;
    st.setValue("overlay/wavePos", pos());
}