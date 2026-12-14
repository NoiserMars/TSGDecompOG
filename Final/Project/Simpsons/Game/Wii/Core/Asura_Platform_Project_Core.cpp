// Wii half of the game core: home button around loading, the Wii menu file, the Nintendo load screen, aspect
// ratio, and the fonts/system text loaded at start-up.
#include "Simp_Game_Core.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_StreamValueViews.h"
#include "Simp_HUD_HashPair.h"

typedef char PlatformStartupVectorSize[sizeof(Asura_Vector_2) == 8 ? 1 : -1];

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
// Module phase step 5: original header Simp_Platform_HUD_IDs.h (prototype decl lines 103-109) replaces this
// file's copy of its file statics. HashPair is from Simp_HUD_HashPair.h, included above.
#include "Simp_Platform_HUD_IDs.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_Texture_Management.h"
#include "Asura_GUIMenu_System.h"

#include "Asura_Wii_HomeButtonMenu.h"
#include "Asura_PlatformFileAccessUtils.h"

// The home button is disabled while the level loads.
void Simp_Game_Core::Platform_InitialiseBeforeLoad()
{
    Asura_Wii_HomeButtonMenu::Allow(false);
    Asura_PlatformFileAccessUtils::s_bAllowHomeButton = false;
}

// The Wii does no load of its own here.
bool Simp_Game_Core::Platform_DoLoad(void (*)(const void *), const void *) { return false; }

// Loads the Wii menus and allows the home button again.
void Simp_Game_Core::Platform_InitialiseAfterLoad()
{
    Asura_ChunkLoading_System::LoadAsuraFile("GUIMenu\\wii.guiBE");
    Asura_Wii_HomeButtonMenu::Allow(true);
    Asura_PlatformFileAccessUtils::s_bAllowHomeButton = true;
}

void Simp_Game_Core::Platform_Shutdown() {}

// The Nintendo load page replaces the first load screen.
unsigned int Simp_Game_Core::Platform_GetLoadScreenOverrideHash(bool firstLoad)
{
    return firstLoad ? 0x3e97279aU : 0;
}

const char *Simp_Game_Core::Platform_GetLoadScreenOverrideFile(bool firstLoad)
{
    // NOTE: the file name's address gets selected as an integer before it's returned as a pointer.
    return reinterpret_cast<const char *>(firstLoad ?
        reinterpret_cast<unsigned int>("GUIMenu\\LoadPage_Nintendo.guiBE") : 0U);
}
typedef char PlatformPointerWidth[sizeof(void *) == sizeof(unsigned int) ? 1 : -1];

#include "Asura_Camera.h"
#include "Asura_Core.h"
extern "C" unsigned char SCGetAspectRatio();

// Sets the screen's aspect ratio from the console setting (16:9 or 4:3) and a full-screen view.
void Asura_Core::PlatformProject_EarlyInitialise()
{
    Asura_ViewingArea xViewingArea(1.0f, 1.0f, 0.0f, 0.0f);
    Asura_Camera::SetPhysicalScreenAspectRatio(SCGetAspectRatio() == 1 ? 16.0f / 9.0f : 4.0f / 3.0f);
    Asura_Camera::SetViewingArea(xViewingArea);
}

#include "Asura_GX.h"

// Loads the white texture, the tool and digit fonts and the system menu text.
void Asura_Core::PlatformProject_LateInitialise()
{
    Asura_GX::LoadWhiteTexture();
    Asura_Texture_Management::LoadAsuraFileUsingResetGroup("graphics/tools_fonts.asrBE", 1);
    Asura_Texture_Management::LoadAsuraFileUsingResetGroup("graphics/DigiFont.asrBE", 1);
    Asura_GUIMenu_System::LoadMenuText("system/sys", 117719, -1, false);
}
