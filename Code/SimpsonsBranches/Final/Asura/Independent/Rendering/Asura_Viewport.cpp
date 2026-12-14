// The viewport's statics.
#include "Asura_MemoryManagement_System.h"

#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

#include "Asura_Viewport.h"
int Asura_Viewport::Height;
int Asura_Viewport::Width;
float Asura_Viewport::CentreX;
float Asura_Viewport::CentreY;
