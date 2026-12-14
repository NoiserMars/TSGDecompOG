#ifndef ASURA_USERINPUT_H
#define ASURA_USERINPUT_H

// Input state: this frame's and last frame's button bytes (533 inputs), plus the analogue axis values.
class Asura_UserInput {
public:
    static unsigned char PreviousInput[533];
    static unsigned char CurrentInput[533];
    static float GetAxisValue(int iAxis) { return AxisValue[iAxis]; }
private:
    static float AxisValue[39];
};

#endif
