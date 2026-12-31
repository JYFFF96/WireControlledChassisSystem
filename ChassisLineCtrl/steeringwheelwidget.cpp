#include "SteeringWheelWidget.h"

#include <QPainter>
#include <QConicalGradient>
#include <QRadialGradient>
#include <QLinearGradient>
#include <QPainterPath>
#include <QtMath>
#include <QTimer>

// 缝线弧：虚线 + 圆头
static void drawStitchingArc(QPainter& p, const QRectF& rect, int startDeg, int spanDeg,
                             const QColor& c, qreal width, qreal dashLen, qreal gapLen)
{
    QPen pen(c, width, Qt::CustomDashLine, Qt::RoundCap);
    pen.setDashPattern({dashLen, gapLen});
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawArc(rect, startDeg * 16, spanDeg * 16);
}

// 轻量“皮革颗粒”：固定伪随机，避免每帧变化导致闪烁
static void drawLeatherGrain(QPainter& p, const QRectF& bounds, int count, int seed = 1337)
{
    auto rnd = [seed](int i) -> quint32 {
        quint32 x = quint32(seed) ^ (quint32(i) * 1664525u + 1013904223u);
        x ^= x >> 16; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
        return x;
    };

    p.save();
    p.setPen(Qt::NoPen);

    for (int i = 0; i < count; ++i) {
        const quint32 r = rnd(i);
        const qreal fx = (r & 0xFFFF) / 65535.0;
        const qreal fy = ((r >> 16) & 0xFFFF) / 65535.0;

        const qreal x = bounds.left() + fx * bounds.width();
        const qreal y = bounds.top()  + fy * bounds.height();

        const qreal rr = 0.6 + ((r % 1000) / 1000.0) * 1.0; // 0.6~1.6
        const int a = 10 + int((r % 90) / 90.0 * 22);       // 10~32

        p.setBrush(QColor(0, 0, 0, a));
        p.drawEllipse(QPointF(x, y), rr, rr);
    }

    p.restore();
}

// 多边形三幅：金属渐变质感（线性渐变 + 高光边 + 暗边）
static void drawMetalPolygon(QPainter& p, const QPoint* pts, int n)
{
    QPolygon poly;
    poly.reserve(n);
    for (int i = 0; i < n; ++i) poly << pts[i];

    QRectF br = poly.boundingRect();
    QLinearGradient lg(br.topLeft(), br.bottomRight());
    lg.setColorAt(0.00, QColor(200,200,200)); // 强高光
    lg.setColorAt(0.18, QColor(85,85,85));    // 暗
    lg.setColorAt(0.45, QColor(235,235,235)); // 次高光
    lg.setColorAt(0.72, QColor(55,55,55));    // 深暗
    lg.setColorAt(1.00, QColor(160,160,160)); // 收尾亮

    p.setPen(Qt::NoPen);
    p.setBrush(lg);
    p.drawPolygon(poly);

    // 高光细边
    p.setPen(QPen(QColor(255,255,255,40), 1));
    p.setBrush(Qt::NoBrush);
    p.drawPolygon(poly);

    // 暗边（稍微压一下立体感）
    p.setPen(QPen(QColor(0,0,0,65), 1));
    p.drawPolyline(poly); // 少一条闭合边，观感更自然
}

SteeringWheelWidget::SteeringWheelWidget(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_wheelPixmap.load(":/images/steer.png");
    m_animTimer.setInterval(16); // 约 60 FPS
    connect(&m_animTimer, &QTimer::timeout, this, &SteeringWheelWidget::onAnimTick);
}

void SteeringWheelWidget::setWheelImage(const QString &imagePath)
{
    m_wheelPixmap.load(imagePath);
    update();
}

double SteeringWheelWidget::clamp(double a) const
{
    if (a >  m_maxAngle) return  m_maxAngle;
    if (a < -m_maxAngle) return -m_maxAngle;
    return a;
}

void SteeringWheelWidget::setAngle(double a)
{
    a = clamp(a);

    if (qAbs(a - m_angle) < 0.1)
        return;

    m_angle = a;
    emit angleChanged(m_angle);
    update();
}

void SteeringWheelWidget::setAngleAnimated(double a)
{
    a = clamp(a);
    m_targetAngle = a;

    // 目标几乎没变，不必重复启动
    if (qAbs(m_targetAngle - m_angle) < 0.1)
        return;

    if (!m_animTimer.isActive())
        m_animTimer.start();
}

void SteeringWheelWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int side = qMin(width(), height());
    p.translate(width() / 2.0, height() / 2.0);
    p.scale(side / 300.0, side / 300.0);

    drawWheel(p);
}

void SteeringWheelWidget::onAnimTick()
{
    const double diff = m_targetAngle - m_angle;

    // 已经足够接近，吸附到目标并停表
    if (qAbs(diff) < 0.2) {
        setAngle(m_targetAngle);
        m_animTimer.stop();
        return;
    }

    // 平滑追踪：
    // 每帧走差值的一部分，同时限制最大步长，避免大跳变太猛
    double step = diff * 0.22;

    const double maxStep = 12.0;   // 每帧最多 12 度，可按观感调
    if (step >  maxStep) step =  maxStep;
    if (step < -maxStep) step = -maxStep;

    setAngle(m_angle + step);
}

void SteeringWheelWidget::drawWheel(QPainter& p)
{
    p.save();
    p.rotate(m_angle);

    if (!m_wheelPixmap.isNull()) {
        QRectF target(-125, -125, 250, 250);
        p.drawPixmap(target, m_wheelPixmap, m_wheelPixmap.rect());
    }

    p.restore();
}
