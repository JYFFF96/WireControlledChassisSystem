#pragma once
#include <QWidget>

class GaugeWidget;
class QSlider;
class QLabel;

class GaugeWithSlider : public QWidget
{
    Q_OBJECT
public:
    explicit GaugeWithSlider(QWidget *parent = nullptr);

    GaugeWidget* gauge() const { return m_gauge; }
    QSlider* slider() const { return m_slider; }
    void setSliderInteractive(bool interactive);
    bool sliderInteractive() const;

public slots:
    void setRange(double minV, double maxV);                 // 同时设置 gauge + slider
    void setScale(double minV, double maxV, double step, int minorTicks = 4);
    void setSliderMaximum(double maxV);                      // 动态改 slider 最大值
    void setUnit(const QString& u) { setUnitText(u); }       // 兼容你原来的接口（可选）

    void setValue(double v);                                  // 设置 gauge，slider 自动跟随
    void setValueAnimated(double v, int durationMs = 200);

    // ✅ 新增：label 文本与单位
    void setTitleText(const QString& title);                  // 默认：制动压力
    void setUnitText(const QString& unit);                    // 默认：Mpa
    void setValueDecimals(int decimals);                      // 默认 1 位小数（0/1/2 可选）

signals:
    void valueChanged(double v);                              // 转发 gauge 的 valueChanged

private:
    int valueToSlider(double v) const;
    double sliderToValue(int sv) const;
    double clamp(double v) const;

    void updateLabel(double v);

private:
    GaugeWidget* m_gauge = nullptr;
    QLabel*      m_label = nullptr;   // ✅ 新增
    QSlider*     m_slider = nullptr;

    double m_min = 0.0;
    double m_max = 100.0;

    int m_scale = 10;                 // slider 整数缩放：10=>0.1 步进；100=>0.01

    QString m_title = QStringLiteral("制动压力");
    QString m_unitText = QStringLiteral("bar");
    int m_decimals = 0;               // 显示小数位
};
