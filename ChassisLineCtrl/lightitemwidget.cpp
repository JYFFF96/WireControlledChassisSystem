#include "LightItemWidget.h"

#include <QLabel>
#include <QCheckBox>
#include <QTimer>
#include <QVBoxLayout>
#include <QPixmap>
#include <QSignalBlocker>

LightItemWidget::LightItemWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    m_iconLabel = new QLabel(this);
    m_textLabel = new QLabel(this);
    m_switch    = new SwitchButton(this);
    m_blinkTimer = new QTimer(this);

    m_textLabel->setAlignment(Qt::AlignCenter);

    m_iconLabel->setAlignment(Qt::AlignCenter);
    m_iconLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);

    m_opacity = new QGraphicsOpacityEffect(m_iconLabel);
    m_opacity->setOpacity(1.0);
    m_iconLabel->setGraphicsEffect(m_opacity);

    // 布局
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0,0,0,10);
    lay->setSpacing(10);
    lay->addWidget(m_iconLabel, 0, Qt::AlignCenter);
    lay->addWidget(m_textLabel, 0, Qt::AlignCenter);
    lay->addWidget(m_switch,    0, Qt::AlignCenter);

    m_switch->setChecked(false);

    connect(m_switch, &QCheckBox::toggled, this, &LightItemWidget::onSwitchChanged);
    connect(m_blinkTimer, &QTimer::timeout, this, &LightItemWidget::onBlinkTimeout);

    m_blinkTimer->setInterval(m_blinkIntervalMs);
}

void LightItemWidget::initLighting(const QString &text, const QString &grayImgPath, const QString &colorImgPath)
{
    m_textLabel->setText(text);

    m_pixGray  = QPixmap(grayImgPath);
    m_pixColor = QPixmap(colorImgPath);

    if (m_pixGray.isNull())
        m_pixGray  = QPixmap(64,64);

    if (m_pixColor.isNull())
        m_pixColor = QPixmap(64,64);

    applyIcon();
}

bool LightItemWidget::isOn() const
{
    return m_switch->isChecked();
}

void LightItemWidget::setOn(bool on)
{
    if (m_switch->isChecked() == on)
        return;

    QSignalBlocker b(m_switch);
    m_switch->setChecked(on);

    updateBlinkState();

    m_blinkPhaseOn = true;
    m_opacity->setOpacity(1.0);

    applyIcon();

    emit stateChanged(on);
}

void LightItemWidget::setBlinkEnabled(bool en)
{
    if (m_blinkEnabled == en) return;
    m_blinkEnabled = en;
    updateBlinkState();
}

void LightItemWidget::setBlinkInterval(int ms)
{
    m_blinkIntervalMs = qMax(50, ms);
    m_blinkTimer->setInterval(m_blinkIntervalMs);
}

void LightItemWidget::onSwitchChanged(bool on)
{
    updateBlinkState();

    // 无论当前是否处于“灭帧”，切换时都强制恢复可见
    m_blinkPhaseOn = true;
    m_opacity->setOpacity(1.0);

    applyIcon();

    emit toggled(on);
    emit stateChanged(on);
}

void LightItemWidget::applyIcon()
{
    const QPixmap& src = m_switch->isChecked() ? m_pixColor : m_pixGray;

    const int target = 96;
    m_iconLabel->setPixmap(src.scaled(target, target, Qt::KeepAspectRatio, Qt::SmoothTransformation));

    // 使用透明度闪烁时，这里要恢复透明度，而不是 setVisible
    m_opacity->setOpacity(1.0);
}

void LightItemWidget::updateBlinkState()
{
    const bool shouldBlink = m_blinkEnabled && m_switch->isChecked();

    if (!shouldBlink) {
        m_blinkTimer->stop();

        // 停止闪烁时，恢复常亮
        m_blinkPhaseOn = true;
        m_opacity->setOpacity(1.0);
        return;
    }

    if (!m_blinkTimer->isActive()) {
        m_blinkPhaseOn = true;
        m_opacity->setOpacity(1.0);
        m_blinkTimer->start();
    }
}

void LightItemWidget::onBlinkTimeout()
{
    // 闪烁：
    m_blinkPhaseOn = !m_blinkPhaseOn;
    m_opacity->setOpacity(m_blinkPhaseOn ? 1.0 : 0.0);
}
