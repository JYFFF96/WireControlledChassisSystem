#include "BatteryWidget.h"
#include <QPainter>
#include <QPaintEvent>
#include <QFontMetrics>
#include <QtMath>

BatteryWidget::BatteryWidget(QWidget *parent)
    : QWidget(parent),
    m_value(15),
    m_showTextInside(true)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    setMinimumSize(80, 30);
    setMaximumSize(120, 40);
}

int BatteryWidget::value() const
{
    return m_value;
}

void BatteryWidget::setValue(int value)
{
    value = qBound(0, value, 100);
    if (m_value == value)
        return;

    m_value = value;
    update();
}

bool BatteryWidget::showTextInside() const
{
    return m_showTextInside;
}

void BatteryWidget::setShowTextInside(bool show)
{
    if (m_showTextInside == show)
        return;

    m_showTextInside = show;
    update();
}

QSize BatteryWidget::sizeHint() const
{
    return QSize(120, 50);
}

QSize BatteryWidget::minimumSizeHint() const
{
    return QSize(80, 30);
}

QColor BatteryWidget::batteryColor() const
{
    if (m_value <= 20)
        return QColor(220, 50, 47);   // 红
    else if (m_value <= 50)
        return QColor(250, 166, 26);  // 橙
    else
        return QColor(46, 204, 113);  // 绿
}

void BatteryWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    QRectF r = rect().adjusted(2, 2, -2, -2);

    // ---- 百分比文本区域 ----
    QString text = QString("%1%").arg(m_value);

    QFont f = font();
    f.setBold(true);
    p.setFont(f);

    QFontMetrics fm(f);

    qreal spacing = 8.0;
    qreal textWidth = fm.horizontalAdvance(text);
    qreal textHeight = fm.height();

    QRectF batteryRect;
    QRectF textRect;

    if (m_showTextInside) {
        batteryRect = r;
    } else {
        qreal textAreaWidth = textWidth + 6;
        batteryRect = QRectF(r.left(), r.top(), r.width() - textAreaWidth - spacing, r.height());
        textRect = QRectF(batteryRect.right() + spacing, r.top(), textAreaWidth, r.height());
    }

    // ---- 电池主体和电池头尺寸 ----
    qreal headWidth = qMax(6.0, batteryRect.width() * 0.08);
    qreal bodyWidth = batteryRect.width() - headWidth - 4.0;

    QRectF bodyRect(batteryRect.left(), batteryRect.top(), bodyWidth, batteryRect.height());
    QRectF headRect(bodyRect.right() + 2.0,
                    batteryRect.top() + batteryRect.height() * 0.28,
                    headWidth,
                    batteryRect.height() * 0.44);

    // 圆角半径
    qreal radius = qMin(bodyRect.width(), bodyRect.height()) * 0.10;

    // ---- 画电池外框 ----
    QPen borderPen(QColor(60, 60, 60));
    borderPen.setWidthF(2.0);
    p.setPen(borderPen);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(bodyRect, radius, radius);
    p.drawRoundedRect(headRect, radius * 0.5, radius * 0.5);

    // ---- 画内部电量 ----
    QRectF innerRect = bodyRect.adjusted(3, 3, -3, -3);

    qreal fillWidth = innerRect.width() * m_value / 100.0;
    QRectF fillRect(innerRect.left(), innerRect.top(), fillWidth, innerRect.height());

    QColor fillColor = batteryColor();

    if (m_value > 0) {
        p.setPen(Qt::NoPen);
        p.setBrush(fillColor);

        // 电量过低时也至少显示一点点，避免看不见
        if (m_value > 0 && fillRect.width() < 4)
            fillRect.setWidth(4);

        qreal fillRadius = qMin(radius, fillRect.height() / 2.0);
        p.drawRoundedRect(fillRect, fillRadius, fillRadius);
    }

    // ---- 电池内部百分比 ----
    if (m_showTextInside) {
        QColor textColor = (m_value <= 35) ? QColor(30, 30, 30) : Qt::white;
        p.setPen(textColor);
        p.drawText(bodyRect, Qt::AlignCenter, text);
    } else {
        p.setPen(QColor(40, 40, 40));
        p.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);
    }
}
