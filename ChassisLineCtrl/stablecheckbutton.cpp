#include "stablecheckbutton.h"


StableCheckButton::StableCheckButton(QWidget *parent)
    : QPushButton(parent)
{
    setCheckable(true);
}

void StableCheckButton::nextCheckState()
{
    if (isChecked()) {
        return;
    }

    QPushButton::nextCheckState();
}
