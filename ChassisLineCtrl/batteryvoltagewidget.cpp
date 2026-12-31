#include "BatteryVoltageWidget.h"
#include <QPainter>
#include <QFontMetrics>
#include <QtMath>

BatteryVoltageWidget::BatteryVoltageWidget(QWidget *parent)
    : QWidget(parent),
    m_voltage(3.7),
    m_maxVoltage(70)
{
    setMinimumSize(80, 30);
    setMaximumSize(120, 40);
}

void BatteryVoltageWidget::setVoltage(double voltage)
{
    if (qFuzzyCompare(m_voltage, voltage))
        return;

    m_voltage = voltage;
    update();
}

void BatteryVoltageWidget::setMaxVoltage(double maxVoltage)
{
    if (qFuzzyCompare(m_maxVoltage, maxVoltage))
        return;

    m_maxVoltage = maxVoltage;
    update();
}

double BatteryVoltageWidget::voltage() const
{
    return m_voltage;
}

double BatteryVoltageWidget::maxVoltage() const
{
    return m_maxVoltage;
}

QColor BatteryVoltageWidget::voltageColor() const
{
    double ratio = m_voltage / m_maxVoltage;

    if (ratio <= 0.2)
        return QColor(220, 50, 47);   // 红
    else if (ratio <= 0.5)
        return QColor(250, 166, 26);  // 橙
    else
        return QColor(46, 204, 113);  // 绿
}

void BatteryVoltageWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    QRectF r = rect().adjusted(2, 2, -2, -2);

    // ---- 电池结构 ----
    double headWidth = r.width() * 0.08;
    double bodyWidth = r.width() - headWidth - 4;

    QRectF bodyRect(r.left(), r.top(), bodyWidth, r.height());
    QRectF headRect(bodyRect.right() + 2,
                    r.top() + r.height() * 0.3,
                    headWidth,
                    r.height() * 0.4);

    double radius = 4;

    // ---- 外框 ----
    QPen pen(Qt::black);
    pen.setWidth(2);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    p.drawRoundedRect(bodyRect, radius, radius);
    p.drawRoundedRect(headRect, radius, radius);

    // ---- 填充 ----
    QRectF inner = bodyRect.adjusted(3, 3, -3, -3);

    double ratio = qBound(0.0, m_voltage / m_maxVoltage, 1.0);
    double fillWidth = inner.width() * ratio;

    QRectF fillRect(inner.left(), inner.top(), fillWidth, inner.height());

    p.setPen(Qt::NoPen);
    p.setBrush(voltageColor());

    if (fillRect.width() < 3 && ratio > 0)
        fillRect.setWidth(3);

    p.drawRoundedRect(fillRect, 3, 3);

    // ---- 文本 ----
    QString text = QString("%1V").arg(m_voltage);
    // QString text = QString("%1V / %2V")
    //                    .arg(m_voltage)
    //                    .arg(m_maxVoltage);

    p.setPen(Qt::black);
    p.drawText(bodyRect, Qt::AlignCenter, text);
}
