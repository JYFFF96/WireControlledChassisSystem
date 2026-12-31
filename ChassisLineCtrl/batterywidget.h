#ifndef BATTERYWIDGET_H
#define BATTERYWIDGET_H

#include <QWidget>

class BatteryWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int value READ value WRITE setValue)
    Q_PROPERTY(bool showTextInside READ showTextInside WRITE setShowTextInside)

public:
    explicit BatteryWidget(QWidget *parent = nullptr);

    int value() const;
    void setValue(int value);

    bool showTextInside() const;
    void setShowTextInside(bool show);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QColor batteryColor() const;

private:
    int  m_value;             // 0~100
    bool m_showTextInside;    // 百分比文字是否显示在电池内部
};

#endif // BATTERYWIDGET_H
