#pragma once
#include <QWidget>
#include <QString>

class GaugeWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(double value READ value WRITE setValue NOTIFY valueChanged)

public:
    explicit GaugeWidget(QWidget *parent = nullptr);

    double value() const { return m_value; }

    void setRange(double minV, double maxV);
    void setScale(double minV, double maxV, double majorStep, int minorTicks = 4);

    void setMajorStep(double step);
    void setMinorTicks(int n);

    void setUnit(const QString& u);
    void setLabel(const QString& t);

public slots:
    void setValue(double v);
    void setValueAnimated(double v, int durationMs = 200);

signals:
    void valueChanged(double);

protected:
    void paintEvent(QPaintEvent*) override;
    QSize sizeHint() const override { return {300, 240}; }

private:
    double clamp(double v) const;
    double valueToAngle(double v) const;

    void drawDial(QPainter& p);
    void drawNeedle(QPainter& p);
    void drawTexts(QPainter& p);

private:
    double m_value = 0.0;
    double m_min = 0.0;
    double m_max = 9.0;

    double m_majorStep = 1.0;
    int m_minorTicks = 4;

    QString m_unit = "rpm";
    QString m_label;

    double m_startAngleDeg = 220.0;
    double m_endAngleDeg   = -40.0;
};
