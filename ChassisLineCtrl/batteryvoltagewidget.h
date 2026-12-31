#ifndef BATTERYVOLTAGEWIDGET_H
#define BATTERYVOLTAGEWIDGET_H

#include <QWidget>

class BatteryVoltageWidget : public QWidget
{
    Q_OBJECT

public:
    explicit BatteryVoltageWidget(QWidget *parent = nullptr);

    void setVoltage(double voltage);      // 当前电压
    void setMaxVoltage(double maxVoltage);// 最大电压

    double voltage() const;
    double maxVoltage() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QColor voltageColor() const;

private:
    double m_voltage;     // 当前电压
    double m_maxVoltage;  // 最大电压
};

#endif // BATTERYVOLTAGEWIDGET_H
