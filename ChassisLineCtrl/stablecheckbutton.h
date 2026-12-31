#ifndef STABLECHECKBUTTON_H
#define STABLECHECKBUTTON_H
#include <QPushButton>

class StableCheckButton : public QPushButton
{
public:
    explicit StableCheckButton(QWidget *parent = nullptr);

protected:
    void nextCheckState() override;
};

#endif // STABLECHECKBUTTON_H
