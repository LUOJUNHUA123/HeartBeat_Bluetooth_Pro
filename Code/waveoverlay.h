#ifndef WAVEOVERLAY_H
#define WAVEOVERLAY_H

// ============================================================================
//  waveoverlay.h  ——  独立的透明心率波形窗
//
//  和主悬浮窗分开摆放，本身就是一块纯透明区域，只有曲线和淡淡网格：
//    · 编辑模式：可拖动、可右键
//    · 游戏模式：鼠标穿透 + 不抢焦点，和主窗一起锁定
// ============================================================================

#include <QWidget>
#include <QPoint>
#include <QColor>

class HeartWaveWidget;

class WaveOverlay : public QWidget
{
    Q_OBJECT
signals:
    void movedByUser();

public:
    explicit WaveOverlay(QWidget *parent = nullptr);

    void pushSample(int bpm);
    void clear();
    void setAccentColor(const QColor &c);
    void setScale(qreal s);            // 0.6 ~ 2.5，跟主窗保持一致

    void setLocked(bool locked);
    bool isLocked() const { return m_locked; }

    void setPreviewMode(bool on) { m_preview = on; }
    bool isPreviewMode() const { return m_preview; }

    // 外部（主窗）摆好位置后调用，避免 showEvent 里的兜底定位把它挪走
    void markPlaced() { m_placed = true; }

protected:
    void showEvent(QShowEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;

private:
    void applyNativeStyles();
    void saveGeometryToSettings();

    HeartWaveWidget *m_wave = nullptr;

    bool   m_locked      = false;
    bool   m_preview     = false;
    bool   m_nativeReady = false;
    bool   m_placed      = false;
    qreal  m_scale       = 1.0;
    bool   m_dragging    = false;
    QPoint m_dragOffset;
};

#endif // WAVEOVERLAY_H