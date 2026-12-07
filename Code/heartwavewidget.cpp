#include "heartwavewidget.h"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QLinearGradient>
#include <QFont>
#include <QPointF>
#include <QtMath>

HeartWaveWidget::HeartWaveWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(56);
    setAttribute(Qt::WA_TranslucentBackground, true);
}

void HeartWaveWidget::pushSample(int bpm)
{
    m_samples.append(bpm);
    while (m_samples.size() > m_capacity)
        m_samples.removeFirst();
    update();
}

void HeartWaveWidget::setCapacity(int n)
{
    m_capacity = qMax(8, n);
    while (m_samples.size() > m_capacity)
        m_samples.removeFirst();
    update();
}

void HeartWaveWidget::clear()
{
    m_samples.clear();
    update();
}

void HeartWaveWidget::setAccentColor(const QColor &c)
{
    if (m_accent != c) {
        m_accent = c;
        update();
    }
}

qreal HeartWaveWidget::mapY(int bpm, const QRectF &r, int yMin, int yMax) const
{
    qreal t = qreal(bpm - yMin) / qreal(yMax - yMin);
    t = qBound(0.0, t, 1.0);
    return r.bottom() - t * r.height();
}

void HeartWaveWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
    if (r.width() < 4 || r.height() < 4)
        return;

    // ---- 底板：透明模式下不画（直接叠在游戏画面上）----
    QPainterPath bg;
    bg.addRoundedRect(r, 10, 10);
    if (!m_transparent) {
        p.fillPath(bg, QColor(8, 11, 16, 200));
        p.setPen(QPen(QColor(255, 255, 255, 18), 1));
        p.drawPath(bg);
    }

    p.save();
    p.setClipPath(bg);

    const int yMin = 45;
    const int yMax = 185;

    // ---- 水平刻度网格 ----
    if (m_gridVisible) {
        QPen gridPen(QColor(255, 255, 255, m_transparent ? 26 : 14));
        gridPen.setWidthF(1.0);
        p.setPen(gridPen);
        for (int v = 60; v <= 180; v += 20) {
            const qreal y = mapY(v, r, yMin, yMax);
            p.drawLine(QPointF(r.left() + 4, y), QPointF(r.right() - 4, y));
        }
    }

    // ---- 构建折线 ----
    const int n = m_samples.size();
    if (n >= 1) {
        const qreal step = r.width() / qreal(qMax(1, m_capacity - 1));
        const int offset = qMax(0, m_capacity - n);

        QPainterPath line;
        QVector<QPointF> pts;
        pts.reserve(n);
        bool started = false;

        for (int i = 0; i < n; ++i) {
            const int bpm = m_samples.at(i);
            if (bpm <= 0) {           // 无效点：断线
                started = false;
                continue;
            }
            const qreal x = r.left() + (offset + i) * step;
            const qreal y = mapY(bpm, r, yMin, yMax);
            const QPointF pt(x, y);
            pts.append(pt);
            if (!started) {
                line.moveTo(pt);
                started = true;
            } else {
                line.lineTo(pt);
            }
        }

        // ---- 渐变填充（折线下方）----
        if (!line.isEmpty()) {
            // 复制路径做闭合填充：在当前路径末尾连到底部再回来
            QPainterPath fillClosed = line;
            if (!pts.isEmpty()) {
                fillClosed.lineTo(pts.last().x(), r.bottom());
                fillClosed.lineTo(pts.first().x(), r.bottom());
                fillClosed.closeSubpath();
            }

            QLinearGradient grad(r.left(), r.top(), r.left(), r.bottom());
            QColor c0 = m_accent; c0.setAlpha(90);
            QColor c1 = m_accent; c1.setAlpha(0);
            grad.setColorAt(0.0, c0);
            grad.setColorAt(1.0, c1);
            p.fillPath(fillClosed, grad);

            // ---- 折线 ----
            // 透明叠加时先描一圈深色晕，浅色场景下曲线才不会糊掉
            if (m_transparent) {
                QPen halo(QColor(0, 0, 0, 110));
                halo.setWidthF(4.5);
                halo.setCapStyle(Qt::RoundCap);
                halo.setJoinStyle(Qt::RoundJoin);
                p.setPen(halo);
                p.setBrush(Qt::NoBrush);
                p.drawPath(line);
            }

            QPen linePen(m_accent);
            linePen.setWidthF(2.0);
            linePen.setCapStyle(Qt::RoundCap);
            linePen.setJoinStyle(Qt::RoundJoin);
            p.setPen(linePen);
            p.setBrush(Qt::NoBrush);
            p.drawPath(line);

            // ---- 最新点高亮 ----
            if (!pts.isEmpty()) {
                const QPointF last = pts.last();
                p.setPen(Qt::NoPen);
                QColor glow = m_accent; glow.setAlpha(60);
                p.setBrush(glow);
                p.drawEllipse(last, 6.0, 6.0);
                p.setBrush(m_accent);
                p.drawEllipse(last, 3.2, 3.2);
            }
        }
    } else {
        // ---- 空状态提示 ----
        p.setPen(QColor(255, 255, 255, 50));
        QFont f = p.font();
        f.setPointSizeF(9.0);
        p.setFont(f);
        p.drawText(r, Qt::AlignCenter, QStringLiteral("等待心率数据 …"));
    }

    p.restore();
}
