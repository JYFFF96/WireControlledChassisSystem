#pragma once
#include <QWidget>
#include <QTimer>
#include <QPixmap>

class SteeringWheelWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(double angle READ angle WRITE setAngle NOTIFY angleChanged)

public:
    explicit SteeringWheelWidget(QWidget *parent = nullptr);

    double angle() const { return m_angle; }
    void setWheelImage(const QString& imagePath);

public slots:
    void setAngle(double a);          // 直接设置
    void setAngleAnimated(double a);  // 高频输入时：更新目标角度
    void setMaxAngle(double maxAngle) { m_maxAngle = qMax(1.0, maxAngle); }

signals:
    void angleChanged(double);

protected:
    void paintEvent(QPaintEvent *) override;

private slots:
    void onAnimTick();

private:
    double clamp(double a) const;
    void drawWheel(QPainter& p);

private:
    QPixmap m_wheelPixmap;
    double m_angle = 0.0;         // 当前显示角度
    double m_targetAngle = 0.0;   // 目标角度
    double m_maxAngle = 540.0;

    QTimer m_animTimer;
};
