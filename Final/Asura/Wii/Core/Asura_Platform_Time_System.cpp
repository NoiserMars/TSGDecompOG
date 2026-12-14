// The Wii platform time hook.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Time_System.h"

#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// DOES_NOTHING: the release build fills in no date and time.
void Asura_Time_System::Platform_GetCurrentDateAndTime()
{
}
