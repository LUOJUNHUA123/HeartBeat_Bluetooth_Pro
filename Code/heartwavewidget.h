#ifndef HEARTWAVEWIDGET_H
#define HEARTWAVEWIDGET_H

// ============================================================================
//  heartwavewidget.h  ——  自绘滚动心率波形图（零第三方依赖）
//
//  绿色 / 区间色折线 + 渐变填充 + 刻度网格，数据从右侧流入、超出容量自动左移。
// ============================================================================

#include <QWidget>
#include <QColor>
#include <QVector>
#include <QRectF>

class HeartWaveWidget : public QWidget
{
    Q_OBJECT
public:
    explicit HeartWaveWidget(QWidget *parent = nullptr);

    void pushSample(int bpm);          // 追加一个采样；bpm<=0 表示无效（断开）
    void setCapacity(int n);           // 波形保留的采样点数
    void clear();
    void setAccentColor(const QColor &c); // 当前心率区间色（曲线高亮）
    // 透明模式：不画底板和边框，只有折线 + 渐变，直接叠在游戏画面上
    void setTransparent(bool on) { m_transparent = on; update(); }
    // 透明模式下是否还画刻度网格（默认画，淡淡一层便于读数）
    void setGridVisible(bool on) { m_gridVisible = on; update(); }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    qreal mapY(int bpm, const QRectF &r, int yMin, int yMax) const;

    QVector<int> m_samples;
    int          m_capacity = 120;
    QColor       m_accent   = QColor(0x33, 0xD6, 0xC0);
    bool         m_transparent = false;
    bool         m_gridVisible = true;
};

#endif // HEARTWAVEWIDGET_H
