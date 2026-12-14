#ifndef ASURA_GUIMENU_INPUT_H
#define ASURA_GUIMENU_INPUT_H

// What a menu object's ProcessInputActivity gets each frame.
#include "Asura_Vector_2.h"

// Menu buttons pressed this frame (see Asura_GUIMenu_Action_BitShift), cursor pos, cursor-in-use flag.
class Asura_GUIMenu_Input {
public:
    unsigned int m_uButtonPresses;              // 0x00
    Asura_Vector_2 m_xCursorPos;                // 0x04
    bool m_bUseCursor;                          // 0x0C
};
typedef char AsuraGUIMenuInputSize[sizeof(Asura_GUIMenu_Input) == 16 ? 1 : -1];

#endif
