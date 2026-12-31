#include "GaugeWidget.h"

#include <QPainter>
#include <QPropertyAnimation>
#include <QtMath>
#include <QPainterPath>
#include <QLinearGradient>

static QPointF polarPoint(double r, double deg)
{
    const double rad = qDegreesToRadians(-deg);
    return QPointF(r * qCos(rad), r * qSin(rad));
}

GaugeWidget::GaugeWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void GaugeWidget::setRange(double minV, double maxV)
{
    if (maxV <= minV) return;

    m_min = minV;
    m_max = maxV;

    setValue(m_value);
    update();
}

void GaugeWidget::setScale(double minV, double maxV, double majorStep, int minorTicks)
{
    if (maxV <= minV || majorStep <= 0.0) return;

    m_min = minV;
    m_max = maxV;
    m_majorStep = majorStep;
    m_minorTicks = qMax(0, minorTicks);

    setValue(m_value);
    update();
}

void GaugeWidget::setMajorStep(double step)
{
    if (step <= 0.0) return;
    m_majorStep = step;
    update();
}

void GaugeWidget::setMinorTicks(int n)
{
    m_minorTicks = qMax(0, n);
    update();
}

void GaugeWidget::setUnit(const QString &u)
{
    if (m_unit == u) return;
    m_unit = u;
    update();
}

void GaugeWidget::setLabel(const QString &t)
{
    if (m_label == t) return;
    m_label = t;
    update();
}

double GaugeWidget::clamp(double v) const
{
    if (v < m_min) return m_min;
    if (v > m_max) return m_max;
    return v;
}

void GaugeWidget::setValue(double v)
{
    v = clamp(v);

    if (qFuzzyCompare(v + 1.0, m_value + 1.0))
        return;

    m_value = v;
    emit valueChanged(m_value);
    update();
}

void GaugeWidget::setValueAnimated(double v, int durationMs)
{
    auto *anim = new QPropertyAnimation(this, "value");
    anim->setDuration(qMax(0, durationMs));
    anim->setStartValue(m_value);
    anim->setEndValue(clamp(v));
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

double GaugeWidget::valueToAngle(double v) const
{
    if (m_max <= m_min) return m_startAngleDeg - 90.0;

    double t = (v - m_min) / (m_max - m_min);
    t = qBound(0.0, t, 1.0);

    const double dialDeg = m_startAngleDeg + (m_endAngleDeg - m_startAngleDeg) * t;
    return dialDeg - 90.0;
}

void GaugeWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const int side = qMin(width(), height());

    p.translate(width() / 2.0, height() / 2.0 + side * 0.06);
    p.scale(side / 280.0, side / 280.0);

    drawDial(p);
    drawNeedle(p);
    drawTexts(p);
}

void GaugeWidget::drawDial(QPainter &p)
{
    const double outerR = 118.0;
    const double span = m_endAngleDeg - m_startAngleDeg;

    QRectF outerRect(-outerR, -outerR, outerR * 2, outerR * 2);

    // 外层白色大弧
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(245, 246, 249), 26, Qt::SolidLine, Qt::FlatCap));
    p.drawArc(outerRect, int(m_startAngleDeg * 16), int(span * 16));

    // 外圈细描边
    p.setPen(QPen(QColor(255, 255, 255, 160), 2));
    p.drawArc(QRectF(-128, -128, 256, 256), int(m_startAngleDeg * 16), int(span * 16));

    p.setPen(QPen(QColor(215, 218, 224), 1));
    p.drawArc(QRectF(-124, -124, 248, 248), int(m_startAngleDeg * 16), int(span * 16));

    // 内部浅灰扇形表盘
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(228, 230, 235));
    p.drawPie(QRectF(-92, -92, 184, 184), int(m_startAngleDeg * 16), int(span * 16));

    // 中间圆形区域
    p.setBrush(QColor(218, 221, 227));
    p.drawEllipse(QPointF(0, 0), 58, 58);

    // 蓝色弧：从最小值位置画到当前指针对应位置
    double progress = 0.0;
    if (m_max > m_min) {
        progress = (m_value - m_min) / (m_max - m_min);
    }
    progress = qBound(0.0, progress, 1.0);

    // 当前蓝色弧跨度，和指针角度完全一致
    const double blueSpan = (m_endAngleDeg - m_startAngleDeg) * progress;

    QRectF blueRect(-116, -116, 232, 232);

    p.setPen(QPen(QColor(45, 85, 215), 18, Qt::SolidLine, Qt::FlatCap));
    p.setBrush(Qt::NoBrush);
    p.drawArc(
        blueRect,
        int(m_startAngleDeg * 16),
        int(blueSpan * 16)
        );

    // 白色小帽：放在蓝色弧末端，也就是指针对应角度
    if (progress > 0.001) {
        const double capAngle = m_startAngleDeg + blueSpan;

        // 小帽沿半径方向画，方向就不会歪
        QPointF p1 = polarPoint(106, capAngle);
        QPointF p2 = polarPoint(126, capAngle);

        p.setPen(QPen(QColor(255, 255, 255), 8, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(p1, p2);
    }

    if (m_majorStep <= 0.0 || m_max <= m_min)
        return;

    const int majorCount = qRound((m_max - m_min) / m_majorStep);
    if (majorCount <= 0)
        return;

    for (int i = 0; i <= majorCount; ++i) {
        double value = m_min + i * m_majorStep;
        if (value > m_max) value = m_max;

        const double t = (value - m_min) / (m_max - m_min);
        const double ang = m_startAngleDeg + span * t;

        // 主刻度
        p.setPen(QPen(QColor(115, 118, 125), 2, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(polarPoint(83, ang), polarPoint(95, ang));

        // 数字
        QPointF pos = polarPoint(68, ang);
        QRectF tr(pos.x() - 26, pos.y() - 13, 52, 26);

        QFont f = p.font();
        f.setBold(false);
        f.setPointSize(10);
        p.setFont(f);
        p.setPen(QColor(115, 118, 125));

        QString text;
        if (qFuzzyCompare(m_majorStep, double(int(m_majorStep))))
            text = QString::number(value, 'f', 0);
        else
            text = QString::number(value, 'f', 1);

        p.drawText(tr, Qt::AlignCenter, text);

        // 小刻度
        if (i < majorCount && m_minorTicks > 0) {
            p.setPen(QPen(QColor(115, 118, 125), 1, Qt::SolidLine, Qt::FlatCap));

            for (int k = 1; k <= m_minorTicks; ++k) {
                const double tt = double(k) / double(m_minorTicks + 1);
                const double subValue = value + m_majorStep * tt;
                const double subT = (subValue - m_min) / (m_max - m_min);
                const double subAng = m_startAngleDeg + span * subT;

                p.drawLine(polarPoint(89, subAng), polarPoint(95, subAng));
            }
        }
    }
}

void GaugeWidget::drawNeedle(QPainter &p)
{
    const double ang = valueToAngle(m_value);

    p.save();
    p.rotate(-ang);

    QPainterPath needle;
    needle.moveTo(-7, 2);
    needle.lineTo(7, -2);
    needle.lineTo(0, -76);
    needle.closeSubpath();

    QLinearGradient grad(QPointF(0, 0), QPointF(0, -76));
    grad.setColorAt(0.0, QColor(40, 75, 200));
    grad.setColorAt(1.0, QColor(65, 105, 235));

    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawPath(needle);

    p.restore();

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(45, 85, 215));
    p.drawEllipse(QPointF(0, 0), 12, 12);

    p.setBrush(QColor(230, 232, 236));
    p.drawEllipse(QPointF(0, 0), 5, 5);
}

void GaugeWidget::drawTexts(QPainter &p)
{
    QFont f = p.font();
    f.setBold(false);
    f.setPointSize(12);
    p.setFont(f);
    p.setPen(QColor(110, 113, 120));

    p.drawText(QRectF(-50, 50, 100, 28), Qt::AlignCenter, m_unit);
}
