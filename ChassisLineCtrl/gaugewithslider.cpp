#include "GaugeWithSlider.h"
#include "GaugeWidget.h"

#include <QSlider>
#include <QLabel>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <QtMath>

GaugeWithSlider::GaugeWithSlider(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    m_gauge  = new GaugeWidget(this);
    m_label  = new QLabel(this);
    m_slider = new QSlider(Qt::Horizontal, this);

    // label 外观
    m_label->setAlignment(Qt::AlignCenter);
    m_label->setStyleSheet(R"(
        QLabel {
            color: #4D4D4D;
            font-size: 14px;
            font-weight: 600;
        }
    )");

    // slider 外观/手感
    m_slider->setTracking(true);          // 拖动过程中实时更新
    m_slider->setSingleStep(1);
    m_slider->setPageStep(m_scale);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);
    lay->addWidget(m_gauge, 1);
    lay->addWidget(m_label, 0);   // ✅ 中间加 label
    // lay->addWidget(m_slider, 0);
    auto *sliderWrap = new QWidget(this);
    auto *sliderLay = new QHBoxLayout(sliderWrap);
    sliderLay->setContentsMargins(20, 0, 20, 10);   // 左右5，底部10
    sliderLay->setSpacing(0);
    sliderLay->addWidget(m_slider);
    lay->addWidget(sliderWrap, 0);

    // 默认范围
    setRange(0.0, 100.0);

    // 默认单位（同时设置 gauge 单位显示，如果你 GaugeWidget 里也有 unit）
    m_gauge->setUnit(m_unitText);

    // 初始 label
    updateLabel(m_gauge->value());

    // ① gauge -> slider + label
    connect(m_gauge, &GaugeWidget::valueChanged, this, [this](double v){
        updateLabel(v);

        QSignalBlocker b(m_slider);              // 防止递归
        m_slider->setValue(valueToSlider(v));

        emit valueChanged(v);
    });
    connect(m_slider, &QSlider::sliderReleased, this, [this](){
        // emit valueChanged(m_gauge->value());
    });
    // ② slider -> gauge（label 会通过 valueChanged 自动更新）
    connect(m_slider, &QSlider::valueChanged, this, [this](int sv){
        const double v = sliderToValue(sv);
        m_gauge->setValue(v);
    });
    setMinimumSize(200, 220);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void GaugeWithSlider::setSliderInteractive(bool interactive)
{
    m_slider->setAttribute(Qt::WA_TransparentForMouseEvents, !interactive);
}

bool GaugeWithSlider::sliderInteractive() const
{
    return !m_slider->testAttribute(Qt::WA_TransparentForMouseEvents);
}

double GaugeWithSlider::clamp(double v) const
{
    if (v < m_min) return m_min;
    if (v > m_max) return m_max;
    return v;
}

void GaugeWithSlider::setRange(double minV, double maxV)
{
    if (maxV <= minV) return;
    m_min = minV;
    m_max = maxV;

    // 同步给 GaugeWidget
    m_gauge->setRange(minV, maxV);

    // slider 用整数范围
    m_slider->setMinimum(int(qRound(minV * m_scale)));
    m_slider->setMaximum(int(qRound(maxV * m_scale)));

    // 同步当前值
    QSignalBlocker b(m_slider);
    m_slider->setValue(valueToSlider(m_gauge->value()));

    updateLabel(m_gauge->value());
}

void GaugeWithSlider::setScale(double minV, double maxV, double step, int minorTicks)
{
    if (maxV <= minV || step <= 0.0)
        return;

    m_min = minV;
    m_max = maxV;

    m_gauge->setScale(minV, maxV, step, minorTicks);

    m_slider->setMinimum(int(qRound(minV * m_scale)));
    m_slider->setMaximum(int(qRound(maxV * m_scale)));

    QSignalBlocker b(m_slider);
    m_slider->setValue(valueToSlider(m_gauge->value()));

    updateLabel(m_gauge->value());
}

void GaugeWithSlider::setSliderMaximum(double maxV)
{
    if (maxV <= m_min)
        return;

    m_slider->setMaximum(int(qRound(maxV * m_scale)));
}

void GaugeWithSlider::setValue(double v)
{
    m_gauge->setValue(clamp(v));
    // slider/label 会在 valueChanged 里自动跟随
}

void GaugeWithSlider::setValueAnimated(double v, int durationMs)
{
    m_gauge->setValueAnimated(clamp(v), durationMs);
    // 动画过程中会不断 emit valueChanged，slider/label 会跟着动
}

int GaugeWithSlider::valueToSlider(double v) const
{
    return int(qRound(clamp(v) * m_scale));
}

double GaugeWithSlider::sliderToValue(int sv) const
{
    return double(sv) / double(m_scale);
}

void GaugeWithSlider::setTitleText(const QString &title)
{
    if (m_title == title) return;
    m_title = title;
    updateLabel(m_gauge->value());
}

void GaugeWithSlider::setUnitText(const QString &unit)
{
    if (m_unitText == unit) return;
    m_unitText = unit;

    // 同步给 GaugeWidget（如果你 GaugeWidget 也显示单位）
    m_gauge->setUnit(m_unitText);

    updateLabel(m_gauge->value());
}

void GaugeWithSlider::setValueDecimals(int decimals)
{
    m_decimals = qBound(0, decimals, 3);
    updateLabel(m_gauge->value());
}

void GaugeWithSlider::updateLabel(double v)
{
    // 默认显示：制动压力 1.2Mpa  （数字与单位之间你也可以加空格）
    const QString num = QString::number(v, 'f', m_decimals);
    m_label->setText(QString("%1 %2%3").arg(m_title, num, m_unitText));
}
