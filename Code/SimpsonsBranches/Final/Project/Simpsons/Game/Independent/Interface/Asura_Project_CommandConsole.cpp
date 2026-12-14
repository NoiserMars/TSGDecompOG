// Project command-console hooks. The console uses the default IO, can always open and close, and toggles on a fresh
// press of input 96.
#include "Asura_MemoryManagement_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_CommandConsole_IO.h"
#include "Asura_UserInput.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_CommandConsole_IO *Asura_CommandConsole::Project_CreateIO()
{
    return new Asura_CommandConsole_IO_Default;
}

bool Asura_CommandConsole::Project_OnConsoleUp()
{
    return true;
}

bool Asura_CommandConsole::Project_OnConsoleDown()
{
    return true;
}

bool Asura_CommandConsole::Project_IsConsoleToggled()
{
    return Asura_UserInput::CurrentInput[96] && !Asura_UserInput::PreviousInput[96];
}

bool Asura_CommandConsole::Project_CheckRestrictions(unsigned int uFlags, bool bFlag)
{
    return true;
}
