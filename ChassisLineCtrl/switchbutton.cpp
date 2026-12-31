#include "SwitchButton.h"

#include <QPainter>
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QEasingCurve>

SwitchButton::SwitchButton(QWidget* parent)
    : QAbstractButton(parent)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);

    m_anim = new QPropertyAnimation(this, "offset", this);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);

    // 初始状态
    m_offset = isChecked() ? 1.0 : 0.0;
}

QSize SwitchButton::sizeHint() const
{
    return { 52, 26 };
}

void SwitchButton::setOffset(qreal v)
{
    m_offset = qBound<qreal>(0.0, v, 1.0);
    update();
}

void SwitchButton::setChecked(bool checked)
{
    if (checked == isChecked())
        return;
    QAbstractButton::setChecked(checked);
    startAnim(checked);
}

void SwitchButton::startAnim(bool checked)
{
    m_anim->stop();
    m_anim->setDuration(m_animMs);
    m_anim->setStartValue(m_offset);
    m_anim->setEndValue(checked ? 1.0 : 0.0);
    m_anim->start();
}

void SwitchButton::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // 尺寸参数
    const int w = width();
    const int h = height();
    const int margin = 2;

    const QRectF trackRect(margin, margin, w - margin*2, h - margin*2);
    const qreal radius = trackRect.height() / 2.0;

    // 轨道颜色渐变（更像UI）
    QColor base = isChecked() ? m_trackOn : m_trackOff;
    QLinearGradient trackGrad(trackRect.topLeft(), trackRect.bottomLeft());
    trackGrad.setColorAt(0.0, base.lighter(112));
    trackGrad.setColorAt(1.0, base.darker(108));

    // 画轨道
    p.setPen(Qt::NoPen);
    p.setBrush(trackGrad);
    p.drawRoundedRect(trackRect, radius, radius);

    // 轨道高光线
    p.setPen(QPen(QColor(255,255,255,70), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(trackRect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);

    // 计算滑块位置
    const qreal thumbD = trackRect.height() - 2; // 圆点直径
    const qreal x0 = trackRect.left() + 1;
    const qreal x1 = trackRect.right() - 1 - thumbD;
    const qreal x = x0 + (x1 - x0) * m_offset;
    const qreal y = trackRect.top() + (trackRect.height() - thumbD)/2.0;

    QRectF thumbRect(x, y, thumbD, thumbD);

    // 阴影
    p.setPen(Qt::NoPen);
    p.setBrush(m_shadow);
    p.drawEllipse(thumbRect.translated(0, 1.2));

    // 圆点本体（带高光）
    QRadialGradient thumbGrad(thumbRect.center() - QPointF(thumbD*0.2, thumbD*0.2), thumbD*0.8);
    thumbGrad.setColorAt(0.0, m_thumb.lighter(110));
    thumbGrad.setColorAt(1.0, m_thumb.darker(105));

    p.setBrush(thumbGrad);
    p.drawEllipse(thumbRect);

    // 圆点描边
    p.setPen(QPen(QColor(0,0,0,35), 1));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(thumbRect.adjusted(0.5, 0.5, -0.5, -0.5));
}

void SwitchButton::nextCheckState()
{
    QAbstractButton::nextCheckState();   // ✅ 让基类去切换 checked
    startAnim(isChecked());              // ✅ 切完之后启动动画
}
