#pragma once
#include <QWidget>

class SteeringWheelWidget;
class QSlider;
class QLabel;

class SteeringWheelWithSlider : public QWidget
{
    Q_OBJECT
public:
    explicit SteeringWheelWithSlider(QWidget *parent = nullptr);

    SteeringWheelWidget* wheel() const { return m_wheel; }
    QSlider* slider() const { return m_slider; }
    void setSliderEnabled(bool enabled);
    bool sliderEnabled() const;
public slots:
    void setAngle(double a);
    void setAngleAnimated(double a);
    void setMaxAngle(double maxAngle);

signals:
    void angleChanged(double a);

private:
    int angleToSlider(double a) const;
    double sliderToAngle(int v) const;
    double clamp(double a) const;
    void updateAngleText(double a);

private:
    SteeringWheelWidget *m_wheel = nullptr;
    QLabel *m_label = nullptr;     // ✅ 新增：文字
    QSlider *m_slider = nullptr;

    double m_maxAngle = 540.0;
    int m_scale = 1;               // 1 => 1度步进
};
