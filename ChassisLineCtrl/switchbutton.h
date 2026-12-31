#pragma once
#include <QAbstractButton>
#include <QColor>

class QPropertyAnimation;

class SwitchButton : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal offset READ offset WRITE setOffset) // 0~1，滑块位置

public:
    explicit SwitchButton(QWidget* parent = nullptr);

    QSize sizeHint() const override;

    void setChecked(bool checked); // 覆盖：带动画/刷新

    // 外观可调
    void setTrackColorOn(const QColor& c)  { m_trackOn = c; update(); }
    void setTrackColorOff(const QColor& c) { m_trackOff = c; update(); }
    void setThumbColor(const QColor& c)    { m_thumb = c; update(); }
    void setShadowColor(const QColor& c)   { m_shadow = c; update(); }

    void setAnimationDuration(int ms)      { m_animMs = ms; }

    qreal offset() const { return m_offset; }
    void setOffset(qreal v);

protected:
    void paintEvent(QPaintEvent*) override;
    void nextCheckState() override;

private:
    void startAnim(bool checked);

private:
    qreal m_offset = 0.0; // 0(off)~1(on)
    int   m_animMs = 140;

    QColor m_trackOn  = QColor(85, 255, 0); // 绿
    QColor m_trackOff = QColor(200, 200, 200); // 灰
    QColor m_thumb    = QColor(255, 255, 255); // 白圆
    QColor m_shadow   = QColor(0, 0, 0, 60);

    QPropertyAnimation* m_anim = nullptr;
};
