// User-input state: previous and current key states, axis values.
#include "Asura_MemoryManagement_System.h"

#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

#include "Asura_UserInput.h"
unsigned char Asura_UserInput::PreviousInput[533];
unsigned char Asura_UserInput::CurrentInput[533];
float Asura_UserInput::AxisValue[39];
