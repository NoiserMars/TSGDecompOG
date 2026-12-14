// Wii depth-of-field layer. No depth of field on Wii; every hook is empty.
#include "Asura_MemoryManagement_System.h"
#include "Asura_DepthOfField_System.h"

#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// DOES_NOTHING: the Wii build has no platform depth-of-field pass.
void Asura_DepthOfField_System::Platform_Initialise()
{
}
void Asura_DepthOfField_System::Platform_Shutdown()
{
}
void Asura_DepthOfField_System::Platform_Render()
{
}
