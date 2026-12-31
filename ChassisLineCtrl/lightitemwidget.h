#pragma once
#include <QWidget>
#include "switchbutton.h"
#include <QGraphicsOpacityEffect>

class QLabel;
class QTimer;

class LightItemWidget : public QWidget
{
    Q_OBJECT
public:
    explicit LightItemWidget(QWidget *parent = nullptr);

    void initLighting(const QString& text,
                      const QString& grayImgPath,
                      const QString& colorImgPath);

    bool isOn() const;
    void setOn(bool on);

    // ✅ 是否闪烁（默认 false）
    void setBlinkEnabled(bool en);
    bool blinkEnabled() const { return m_blinkEnabled; }

    // 可选：设置闪烁周期（ms），默认 500
    void setBlinkInterval(int ms);

signals:
    void toggled(bool on);
    void stateChanged(bool on);

private slots:
    void onSwitchChanged(bool on);
    void onBlinkTimeout();

private:
    void applyIcon();       // 根据开关状态显示灰/彩
    void updateBlinkState();

private:
    QLabel* m_iconLabel = nullptr;
    QLabel* m_textLabel = nullptr;
    SwitchButton* m_switch = nullptr;
    QGraphicsOpacityEffect* m_opacity = nullptr;

    QPixmap m_pixGray;
    QPixmap m_pixColor;

    bool m_blinkEnabled = false;
    bool m_blinkPhaseOn = true;
    int  m_blinkIntervalMs = 500;
    QTimer* m_blinkTimer = nullptr;
};
