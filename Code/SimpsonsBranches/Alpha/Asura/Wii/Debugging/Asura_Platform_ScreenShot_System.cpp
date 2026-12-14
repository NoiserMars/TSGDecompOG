// Wii screenshot system's screen-size query (reports nothing).
#include "Asura_MemoryManagement_System.h"
#include "Asura_IntVector_2.h"

// Only the screenshot-system method this file defines.
class Asura_ScreenShot_System {
public:
    static void Platform_GetScreenDimensions(Asura_IntVector_2 *pxScreenSize, Asura_IntVector_2 *pxBufferSize,
                                             unsigned int *puBytesPerPixel);
};

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// DOES_NOTHING: the Wii reports no screen dimensions.
void Asura_ScreenShot_System::Platform_GetScreenDimensions(Asura_IntVector_2 *, Asura_IntVector_2 *, unsigned int *)
{
}
