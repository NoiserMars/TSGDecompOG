// HUD system: up to four player HUDs (one per family member on screen), global HUD page, cliche / collectible /
// powerup interrupt pages. Initialise loads the HUD of every family member with a start point in the level.
// Render: player HUDs (skipped while paused, on the Moh map, or under a cutscene/chat camera), destructible health
// bars, split-screen fade, global HUD page, first pending interrupt page.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it gets constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_HUD_System.h"
#include "Simp_Player_HUD.h"
#include "Simp_Bart_HUD.h"
#include "Simp_Homer_HUD.h"
#include "Simp_Lisa_HUD.h"
#include "Simp_Marge_HUD.h"
#include "Simp_ServerEntity_StartPoint.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_DestructibleObject.h"
#include "Simp_Game_Core.h"
#include "Simp_Menus.h"
#include "Asura_Input.h"
#include "Asura_Render.h"
#include "Asura_Camera.h"
#include "Asura_CommandConsole.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Simp_Entity_Classification.h"

// Player HUDs, one per slot.
Simp_Player_HUD *Simp_HUD_System::s_apxPlayerSlots[4];
// Number of active players, exposed as the HUD.Global.NumActivePlayers console variable.
unsigned int Simp_HUD_System::s_uNumActivePlayers;

// Slot searches: a free slot, or the slot holding a HUD. Both fall back to slot 0.
static inline unsigned int GetFreePlayerSlot()
{
    for (unsigned int i = 0; i < 4; ++i)
        if (!Simp_HUD_System::s_apxPlayerSlots[i])
            return i;
    return 0;
}

static inline unsigned int GetPlayerSlot(const Simp_Generic_HUD *pxHUD)
{
    for (unsigned int i = 0; i < 4; ++i)
        if (Simp_HUD_System::s_apxPlayerSlots[i] == pxHUD)
            return i;
    return 0;
}

// Switches the widescreen offset, flushing the display first if it changes.
static inline void SetHUDOffsetForWidescreen(bool bOffset)
{
    if (Asura_Render::s_bOffsetForWidescreen != (unsigned int)bOffset)
        Asura_Render::Platform_FlushDisplay();
    Asura_Render::s_bOffsetForWidescreen = bOffset;
}

// Clears the slots, registers the console variable and initialises each character HUD, loading the HUD file for each
// family member that has a start point.
void Simp_HUD_System::Initialise()
{
    for (unsigned int i = 0; i < 4; ++i)
        s_apxPlayerSlots[i] = 0;

    Asura_CommandConsole::AddVar(L"HUD.Global.NumActivePlayers", &s_uNumActivePlayers, 0, 2,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);

    // Which family members start the level.
    bool bBart = false;
    bool bHomer = false;
    bool bLisa = false;
    bool bMarge = false;
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_StartPoint> xIt(&Simp_ServerEntity_StartPoint::s_xList); !xIt.Done();
         xIt.Next())
    {
        const Simp_ServerEntity_StartPoint *pxStartPoint = xIt.GetCurrent();
        if (pxStartPoint)
        {
            switch (pxStartPoint->m_usCharacterClassification)
            {
            case SIMP_ENTITYCLASS_BART:
                bBart = true;
                break;
            case SIMP_ENTITYCLASS_HOMER:
                bHomer = true;
                break;
            case SIMP_ENTITYCLASS_LISA:
                bLisa = true;
                break;
            case SIMP_ENTITYCLASS_MARGE:
                bMarge = true;
                break;
            }
        }
    }

    Simp_Player_HUD::Initialise();
    Simp_Bart_HUD::Initialise(bBart);
    Simp_Homer_HUD::Initialise(bHomer);
    Simp_Lisa_HUD::Initialise(bLisa);
    Simp_Marge_HUD::Initialise(bMarge);
}

// Shuts every HUD down.
void Simp_HUD_System::Shutdown()
{
    Simp_Player_HUD::Shutdown();
    Simp_Bart_HUD::Shutdown();
    Simp_Homer_HUD::Shutdown();
    Simp_Lisa_HUD::Shutdown();
    Simp_Marge_HUD::Shutdown();
}

// Resets the player HUD for a new level.
void Simp_HUD_System::BeginLevel()
{
    Simp_Player_HUD::ResetForNewLevel();
}

// Drop-in prompt shows while a second controller is connected and the game lets player 2 drop in.
void Simp_HUD_System::Update()
{
    unsigned int uNumControllers = Asura_Input::GetNumConnectedControllers();
    Simp_Player_HUD::SetCanDropin(uNumControllers > 1 && Simp_Game_Core::CanPlayer2DropIn());
}

// Draws the player HUDs, health bars and fade, the global HUD page (repositioned for split screen, widescreen offset
// on) and the first pending interrupt page.
void Simp_HUD_System::Render()
{
    Asura_GUIMenu_Menu_Page *pxHUD;
    unsigned int uNumActivePlayers = 0;
    bool bCutsceneCamera = Asura_Render::GetCutsceneHasCameraControl();
    bool bChatCamera = Simp_ClientEntity_Player::GetChatCamHasCameraControl();

    if (!Simp_Game_Core::IsPaused() && !Simp_Menus::s_bMohMapActive && !bCutsceneCamera && !bChatCamera)
    {
        for (unsigned int i = 0; i < 4; ++i)
        {
            if (s_apxPlayerSlots[i])
            {
                if (((Simp_ClientEntity_Player *)s_apxPlayerSlots[i]->m_pxActor)->IsActive())
                    ++uNumActivePlayers;
                s_apxPlayerSlots[i]->Render();
            }
        }
    }
    s_uNumActivePlayers = uNumActivePlayers;

    Simp_ClientEntity_DestructibleObject::RenderHealthBars();
    if (s_uNumActivePlayers > 1)
        Simp_Game_Core::RenderFade();

    Asura_Camera::SetToDefaults();
    Asura_Render::Platform_AllowFullScreenRendering();

    if (!Simp_Game_Core::IsPaused() && !Simp_Menus::s_bMohMapActive)
    {
        Asura_GUIMenu_Menu_Page *pxGlobalHUD = Asura_GUIMenu_System::GetMenuPageByID(0x8816a3bd);    // "Camera_Wii"
        if (uNumActivePlayers >= 2)
            Simp_Player_HUD::RepositionGlobalHUDForSplitscreen();
        else
            Simp_Player_HUD::UnrepositionGlobalHUDForSplitscreen();
        SetHUDOffsetForWidescreen(true);
        if (pxGlobalHUD)
        {
            pxGlobalHUD->Update(1.0f);
            pxGlobalHUD->Render(0);
        }
        SetHUDOffsetForWidescreen(false);
    }

    if (Simp_Player_HUD::s_uNumActiveClicheInterrupts && !bCutsceneCamera)
    {
        pxHUD = Asura_GUIMenu_System::GetMenuPageByID(0x9b7c047b);    // "ClicheInterrupt_Wii"
        if (pxHUD)
        {
            pxHUD->Update(1.0f);
            pxHUD->Render(0);
        }
    }
    else if (Simp_Player_HUD::s_uNumActiveCollectibleInterrupts && !bCutsceneCamera)
    {
        pxHUD = Asura_GUIMenu_System::GetMenuPageByID(0x59ce74ff);    // "CollectibleInterrupt_Wii"
        if (pxHUD)
        {
            pxHUD->Update(1.0f);
            pxHUD->Render(0);
        }
    }
    else if (Simp_Player_HUD::s_uNumActivePowerupInterrupts && !bCutsceneCamera)
    {
        pxHUD = Asura_GUIMenu_System::GetMenuPageByID(0x421bb19b);    // "PowerupInterrupt_Wii"
        if (pxHUD)
        {
            pxHUD->Update(1.0f);
            pxHUD->Render(0);
        }
    }

    Asura_Render::Platform_FlushDisplay();
    Simp_Player_HUD::s_bSubtitleVisible = false;
    if (s_uNumActivePlayers <= 1)
        Simp_Game_Core::RenderFade();
}

// Creates the HUD for a family member in a free slot. Other actors don't get one.
Simp_Generic_HUD *Simp_HUD_System::RegisterHUD(Simp_ClientEntity_PhysicalObject *pxActor)
{
    unsigned int uClassification = pxActor->GetClassification();
    switch (uClassification)
    {
    case SIMP_ENTITYCLASS_BART:
    {
        unsigned int uSlot = GetFreePlayerSlot();
        return s_apxPlayerSlots[uSlot] = new Simp_Bart_HUD(pxActor);
    }
    case SIMP_ENTITYCLASS_HOMER:
    {
        unsigned int uSlot = GetFreePlayerSlot();
        return s_apxPlayerSlots[uSlot] = new Simp_Homer_HUD(pxActor);
    }
    case SIMP_ENTITYCLASS_LISA:
    {
        unsigned int uSlot = GetFreePlayerSlot();
        return s_apxPlayerSlots[uSlot] = new Simp_Lisa_HUD(pxActor);
    }
    case SIMP_ENTITYCLASS_MARGE:
    {
        unsigned int uSlot = GetFreePlayerSlot();
        return s_apxPlayerSlots[uSlot] = new Simp_Marge_HUD(pxActor);
    }
    }
    return 0;
}

// Deletes a family member's HUD and frees its slot.
void Simp_HUD_System::UnregisterHUD(Simp_Generic_HUD *pxHUD)
{
    if (pxHUD)
    {
        switch (pxHUD->GetActor()->GetClassification())
        {
        case SIMP_ENTITYCLASS_BART:
        case SIMP_ENTITYCLASS_HOMER:
        case SIMP_ENTITYCLASS_LISA:
        case SIMP_ENTITYCLASS_MARGE:
        {
            unsigned int uSlot = GetPlayerSlot(pxHUD);
            delete pxHUD;
            s_apxPlayerSlots[uSlot] = 0;
            break;
        }
        }
    }
}

// Returns the HUD of the actor with this classification, if any.
Simp_Player_HUD *Simp_HUD_System::GetCharacterHUD(unsigned short uClassification)
{
    for (unsigned int i = 0; i < 4; ++i)
    {
        if (s_apxPlayerSlots[i] && uClassification == s_apxPlayerSlots[i]->GetActor()->GetClassification())
        {
            return s_apxPlayerSlots[i];
        }
    }
    return 0;
}

// Returns the HUD in a slot (0..3), if any.
Simp_Player_HUD *Simp_HUD_System::GetHUDByIndex(unsigned int uIndex)
{
    if (uIndex >= 4)
        return 0;
    return s_apxPlayerSlots[uIndex];
}

// Each player HUD draws its locked-on display for a destructible object, unless the game is paused, on the Moh map,
// or under a cutscene or chat camera.
void Simp_HUD_System::RenderHUDForDestructible(Simp_ClientEntity_PhysicalObject *pxObject, bool bFlag)
{
    bool bCutsceneCamera = Asura_Render::GetCutsceneHasCameraControl();
    bool bChatCamera = Simp_ClientEntity_Player::GetChatCamHasCameraControl();

    if (Simp_Game_Core::IsPaused() || Simp_Menus::s_bMohMapActive || bCutsceneCamera || bChatCamera)
        return;

    for (unsigned int i = 0; i < 4; ++i)
    {
        if (s_apxPlayerSlots[i])
            s_apxPlayerSlots[i]->RenderLockedHUD(pxObject, false, false, true, bFlag, true);
    }
}
