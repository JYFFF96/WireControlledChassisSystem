#include "SteeringWheelWithSlider.h"
#include "SteeringWheelWidget.h"

#include <QSlider>
#include <QLabel>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <QtMath>

SteeringWheelWithSlider::SteeringWheelWithSlider(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    m_wheel  = new SteeringWheelWidget(this);
    m_label  = new QLabel(this);
    m_slider = new QSlider(Qt::Horizontal, this);

    // 文本样式（你可按 UI 风格改）
    m_label->setAlignment(Qt::AlignCenter);
    m_label->setText("转向角度 0°");
    m_label->setStyleSheet(R"(
        QLabel {
            color: #4D4D4D;
            font-size: 14px;
            font-weight: 600;
        }
    )");

    m_slider->setTracking(true);
    m_slider->setSingleStep(1);
    m_slider->setPageStep(10);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);
    lay->addWidget(m_wheel, 1);
    lay->addWidget(m_label, 0);   // ✅ 插入中间文字
    // lay->addWidget(m_slider, 0);

    auto *sliderWrap = new QWidget(this);
    auto *sliderLay = new QHBoxLayout(sliderWrap);
    sliderLay->setContentsMargins(20, 0, 20, 10);   // 左右5，底部10
    sliderLay->setSpacing(0);
    sliderLay->addWidget(m_slider);

    lay->addWidget(sliderWrap, 0);

    setMaxAngle(540.0);

    // ① 方向盘变化 -> slider & 文本 跟随
    connect(m_wheel, &SteeringWheelWidget::angleChanged, this, [this](double a){
        updateAngleText(a);

        const int sv = angleToSlider(a);
        if (m_slider->value() != sv) {
            QSignalBlocker b(m_slider);
            m_slider->setValue(sv);
        }

        // 如果你后面要把实时角度往外发，可以打开
        emit angleChanged(a);
    });

    connect(m_slider, &QSlider::sliderReleased, this, [this](){
        double a = m_wheel->angle();
        // emit angleChanged(a);   // ✅ 只在松手时发
    });

    // ② slider 拖动 -> 方向盘转动（文本会通过 angleChanged 更新）
    connect(m_slider, &QSlider::valueChanged, this, [this](int v){
        const double a = sliderToAngle(v);
        m_wheel->setAngle(a);
    });

    // 初始同步
    updateAngleText(m_wheel->angle());
    {
        QSignalBlocker b(m_slider);
        m_slider->setValue(angleToSlider(m_wheel->angle()));
    }
    setMinimumSize(200, 220);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void SteeringWheelWithSlider::setSliderEnabled(bool enabled)
{
    m_slider->setAttribute(Qt::WA_TransparentForMouseEvents, !enabled);
}

bool SteeringWheelWithSlider::sliderEnabled() const
{
    return !m_slider->testAttribute(Qt::WA_TransparentForMouseEvents);
}

double SteeringWheelWithSlider::clamp(double a) const
{
    if (a >  m_maxAngle) return  m_maxAngle;
    if (a < -m_maxAngle) return -m_maxAngle;
    return a;
}

void SteeringWheelWithSlider::setMaxAngle(double maxAngle)
{
    m_maxAngle = qMax(1.0, maxAngle);

    const int minV = int(qRound(-m_maxAngle * m_scale));
    const int maxV = int(qRound( m_maxAngle * m_scale));
    m_slider->setRange(minV, maxV);

    // 同步当前值
    QSignalBlocker b(m_slider);
    m_slider->setValue(angleToSlider(m_wheel->angle()));
    updateAngleText(m_wheel->angle());
}

int SteeringWheelWithSlider::angleToSlider(double a) const
{
    return int(qRound(clamp(a) * m_scale));
}

double SteeringWheelWithSlider::sliderToAngle(int v) const
{
    return clamp(double(v) / double(m_scale));
}

void SteeringWheelWithSlider::setAngle(double a)
{
    m_wheel->setAngle(clamp(a));          // angleChanged 会更新 label/slider
}

void SteeringWheelWithSlider::setAngleAnimated(double a)
{
    m_wheel->setAngleAnimated(clamp(a));  // 动画过程 label/slider 也会跟着刷新
}

void SteeringWheelWithSlider::updateAngleText(double a)
{
    // 整数显示：123°
    const int ia = int(qRound(a));
    const QString text = QString("转向角度 %1°").arg(ia);

    if (m_label->text() != text)
        m_label->setText(text);
}
