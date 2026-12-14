// Time system: current date and time, filled into a static by the platform layer.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Time_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Time Asura_Time_System::s_xTime;

Asura_Time *Asura_Time_System::GetCurrentDateAndTime()
{
    Platform_GetCurrentDateAndTime();
    return &s_xTime;
}
