// Wii menu input. Four menu control maps (one per controller) built by WII_SetupMenuControlMap; back-button test;
// text input through the on-screen keyboard.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_OnScreenKeyboard.h"
#include "Asura_ControlMap.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static void WII_SetupMenuControlMap(Asura_ControlMap *pxControlMap, unsigned int uController);

void Asura_GUIMenu_System::Platform_InitInputMappings()
{
    if (!s_pxMenuControlMaps) {
        s_pxMenuControlMaps = new Asura_ControlMap[4];
        for (unsigned int u = 0; u < 4; u++)
            WII_SetupMenuControlMap(&s_pxMenuControlMaps[u], u);
    }
}

void Asura_GUIMenu_System::Platform_ShutdownInputMappings()
{
    if (s_pxMenuControlMaps) {
        for (unsigned int u = 0; u < 4; u++)
            s_pxMenuControlMaps[u].DeleteMappings();
        delete[] s_pxMenuControlMaps;
        s_pxMenuControlMaps = 0;
    }
}

int Asura_GUIMenu_System::Platform_GetNumControlMaps()
{
    return 4;
}

bool Asura_GUIMenu_System::Platform_ShouldUpdateControls()
{
    return true;
}

bool Asura_GUIMenu_System::Platform_ShouldRenderMenuPages()
{
    return true;
}

// Back = both buttons of the back combination held, and 0x4000 not held on the previous frame.
bool Asura_GUIMenu_System::Platform_ProcessMenuBackControls(unsigned int uButtons, unsigned int uPreviousButtons)
{
    bool bBack = false;
    if ((uButtons & 0x20004000) == 0x20004000 && !(uPreviousButtons & 0x4000))
        bBack = true;
    return bBack;
}

// Text input via the on-screen keyboard; the title isn't shown.
void Asura_GUIMenu_System::Platform_BeginTextInput(const wchar_t *pwszTitle, wchar_t *pwszBuffer, unsigned int uMaxChars)
{
    Asura_GUIMenu_OnScreenKeyboard::Initialise(pwszBuffer, uMaxChars);
}

void Asura_GUIMenu_System::Platform_UpdateTextInput()
{
    Asura_GUIMenu_OnScreenKeyboard::Update();
}

// DOES_NOTHING: the Wii draws nothing extra for text input.
void Asura_GUIMenu_System::Platform_RenderTextInput()
{
}

// Keyboard exit type 1 is a cancel; exit type 1 or 2 ends the input.
bool Asura_GUIMenu_System::Platform_IsTextInputFinished()
{
    bool bFinished = false;
    int iExitType = Asura_GUIMenu_OnScreenKeyboard::GetExitType();
    if (iExitType == 1 || iExitType == 2)
        bFinished = true;
    return bFinished;
}

bool Asura_GUIMenu_System::Platform_IsTextInputCancelled()
{
    return Asura_GUIMenu_OnScreenKeyboard::GetExitType() == 1;
}

void Asura_GUIMenu_System::Platform_EndTextInput()
{
    Asura_GUIMenu_OnScreenKeyboard::Shutdown();
}

// Fills one controller's menu map with its 33 key mappings, the last one a held key.
static void WII_SetupMenuControlMap(Asura_ControlMap *pxControlMap, unsigned int uController)
{
    if (pxControlMap) {
        pxControlMap->CreateMappings(33);
        pxControlMap->m_uControllerIndex = uController;
        pxControlMap->AddKeyMapping(0, 4, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(1, 5, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(2, 6, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(3, 7, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(0, 40, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(1, 41, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(2, 42, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(3, 43, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(4, 0, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(5, 11, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(6, 10, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 0, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 1, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 2, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 3, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 4, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 5, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 6, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 7, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 8, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 9, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 10, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(13, 11, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(14, 1, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(15, 4, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(16, 5, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(17, 6, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(18, 7, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(15, 40, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(16, 41, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(17, 42, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(18, 43, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(19, 0, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(20, 11, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(21, 10, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        pxControlMap->AddKeyMapping(29, 1, Asura_ControlMapping::ON_PRESS, 1.0f);
        pxControlMap->AddHoldKeyMapping(30, 10, 1.0f, 1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING,
                                        Asura_ControlMapping::ON_PRESS);
    }
}
