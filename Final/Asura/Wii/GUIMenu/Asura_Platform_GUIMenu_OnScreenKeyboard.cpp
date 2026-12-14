// Wii half of the menu on-screen keyboard.
#include "Asura_MemoryManagement_System.h"

#if defined(__MWERKS__)
#endif
// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Only the Wii update is declared here.
class Asura_GUIMenu_OnScreenKeyboard {
public:
    void Platform_Update();
};
// DOES_NOTHING: the Wii build has no on-screen keyboard update.
void Asura_GUIMenu_OnScreenKeyboard::Platform_Update()
{
}
