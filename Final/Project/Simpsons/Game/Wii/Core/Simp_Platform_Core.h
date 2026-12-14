#ifndef SIMP_PLATFORM_CORE_H
#define SIMP_PLATFORM_CORE_H

// Declarations the Wii half of the game core needs.
#include "Asura_Wii_Input.h"     // Asura_Wii_Input::s_uMaxAllowedControllers
#include "Asura_LocalisedText.h"
#include "Asura_FileAccess.h"
#include "Asura_CommandConsole.h"
#include "Asura_Texture_Management.h"
#include "Simp_Core.h"

extern "C" unsigned char SCGetLanguage(void);


#include "Asura_String.h"   // Asura_PrintfToBfr

// NOTE: the seeded random generator is reset with both its stores written out, like the original.
#include "Asura_Random.h"

#endif
