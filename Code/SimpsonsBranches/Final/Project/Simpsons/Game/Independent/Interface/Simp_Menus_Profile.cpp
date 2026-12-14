// Profile menus: choose/create/load/delete save profiles, slot text on the profile page, on-screen keyboard for a
// new profile name, which level to load once a profile is chosen.
#include "Asura_MemoryManagement_System.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Menus.h"
#include "Asura_CommandConsole.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_Hash.h"
#include "Simp_Settings.h"
#include "Simp_PlayerProfileLoadAndSave.h"
#include "Simp_LoadAndSave.h"
#include "MSL_string.h"

extern "C" int atoi(const char *);
extern "C" wchar_t *wcscpy(wchar_t *, const wchar_t *);

// The "proceed without saving" query, shown on the quit box if the start-up profile save was cancelled.
class ProceedWithoutSaving {
public:
    static void Update();
    static bool s_bActive;
    static bool s_bStarting;
    static unsigned int s_uResult;
    static unsigned int s_uLastFocusedMenu;
};

void Simp_Menus::Profile_RegisterConsoleVars()
{
    Asura_CommandConsole::AddVar(L"Menu.HasActiveProfile", &s_bHasActiveProfile, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.SetNameTextData", ConsoleCmd_SetProfileNameText, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.CreateOrLoadProfile", ConsoleCmd_CreateOrLoadProfile, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.DeleteProfile", ConsoleCmd_DeleteProfile, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.CancelCreation", ConsoleCmd_CancelCreateProfile, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.DeInitOSK", ConsoleCmd_DeInitSimpOSK, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.RestartOSK", ConsoleCmd_RestartOSK, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.ChangeProfile", ConsoleCmd_LoadProfile, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.SetupProfileSelection", ConsoleCmd_SetupProfileSelectionData, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.ShutdownProfileSelection", ConsoleCmd_ShutdownProfileSelectionData, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Profile.HilightedProfileEmpty", &s_bHilightedProfileEmpty, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Profile.HilightedProfileInUse", &s_bHilightedProfileInUse, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Profile.MenuType", (unsigned int *)&s_eProfileMenuType, 0, 2, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.MemCardBootCheck", Platform_ConsoleCmd_ProfileStartupCheck_Early, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.GameStartupCheck", Platform_ConsoleCmd_ProfileStartupCheck_Late, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Profile.OpenPSPQuery", ConsoleCmd_OpenPSPQueryMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

const char *Simp_Menus::GetHubToReturnTo(const char *pszLevelName)
{
    char *szSlash = strrchr(pszLevelName, '\\');
    if (szSlash) pszLevelName = szSlash + 1;

    char szNumber[4];
    szNumber[0] = pszLevelName[0];
    szNumber[1] = pszLevelName[1];
    szNumber[2] = 0;

    int iLevelIndex = atoi(szNumber) - 1;
    Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);

    if (iLevelIndex == SIMP_MENU_EPISODE_LOC && !pxProfile->IsLevelComplete(SIMP_MENU_EPISODE_LOC))
        return "envs\\01_LOC";
    if (iLevelIndex == SIMP_MENU_EPISODE_MOB)
        return pxProfile->IsLevelComplete(iLevelIndex) ? "envs\\garden" : "envs\\01_House";
    if (iLevelIndex == SIMP_MENU_EPISODE_BBIN)
        return pxProfile->IsLevelComplete(iLevelIndex) ? "envs\\gameHub" : "envs\\garden";
    if (iLevelIndex <= SIMP_MENU_EPISODE_TREE || iLevelIndex == SIMP_MENU_EPISODE_MEETPLAYER)
        return "envs\\01_House";
    if (iLevelIndex <= SIMP_MENU_EPISODE_DSSS)
        return "envs\\garden";
    return iLevelIndex <= SIMP_MENU_EPISODE_RHYMES ? "envs\\gameHub" : "envs\\01_House";
}

// Level to load after the named one: the front end after an episode replay, otherwise the episode's hub.
const char *Simp_Menus::GetLevelToGotoNext(const char *pszLevelName)
{
    if (s_bReplayingEpisode) {
        Simp_LoadAndSave::InvalidateCheckpointSave();
        s_bReplayingEpisode = false;
        return "envs\\Frontend";
    }

    char *szSlash = strrchr(pszLevelName, '\\');
    if (szSlash) pszLevelName = szSlash + 1;

    char szNumber[4];
    szNumber[0] = pszLevelName[0];
    szNumber[1] = pszLevelName[1];
    szNumber[2] = 0;

    int iLevelIndex = atoi(szNumber) - 1;
    switch ((Simp_Menu_Episode)iLevelIndex) {
    case SIMP_MENU_EPISODE_RHYMES:
        return "envs\\16_MTPa";
    case SIMP_MENU_EPISODE_LOC:
    case SIMP_MENU_EPISODE_BMB:
    case SIMP_MENU_EPISODE_80B:
    case SIMP_MENU_EPISODE_TREE:
        return "envs\\01_House";
    case SIMP_MENU_EPISODE_MOB:
    case SIMP_MENU_EPISODE_CHEATER:
    case SIMP_MENU_EPISODE_DOD:
    case SIMP_MENU_EPISODE_SHADOW:
    case SIMP_MENU_EPISODE_DSSS:
        return "envs\\garden";
    case SIMP_MENU_EPISODE_BBIN:
        return "envs\\gameHub";
    case SIMP_MENU_EPISODE_NQUEST:
    case SIMP_MENU_EPISODE_GTS:
    case SIMP_MENU_EPISODE_MOH:
    case SIMP_MENU_EPISODE_BSHFF: {
        Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
        if (pxProfile->IsLevelComplete(SIMP_MENU_EPISODE_NQUEST) && pxProfile->IsLevelComplete(SIMP_MENU_EPISODE_GTS) &&
            pxProfile->IsLevelComplete(SIMP_MENU_EPISODE_MOH) && pxProfile->IsLevelComplete(SIMP_MENU_EPISODE_BSHFF))
            return "envs\\15_RWCa";
        return "envs\\gameHub";
    }
    case SIMP_MENU_EPISODE_MEETPLAYER:
        return "envs\\Frontend";
    default:
        return "envs\\01_House";
    }
}

void Simp_Menus::Profile_UpdateMemCardOps()
{
    unsigned int u;
    char acBuffer[128];

    SIMP_LOADSAVE_RESULT eResult = Simp_PlayerProfileLoadAndSave::s_eResult;

    if (eResult == SIMP_LOADSAVE_IN_PROGRESS) s_uLastKnownProfileHash = 0;

    bool bIsBusy = Simp_LoadAndSave::IsBusy();
    if (bIsBusy != s_bLastLoadSaveBusyFlag && !bIsBusy) {
        if (s_bLoadSaveProcessing) {
            s_bLoadSaveProcessing = false;

            bool bSuccess = false;
            switch (Simp_LoadAndSave::GetLoadSaveOperationState()) {
            case (LOAD_SAVE_OPERATION_STATE)8:
                strcpy(acBuffer, Simp_LoadAndSave::s_szLevelFileName);
                if (!Simp_LoadAndSave::s_bSaveReturnsToCheckpoint) {
                    Asura_PrintfToBfr(acBuffer, "%s.%s", 128, true, GetHubToReturnTo(acBuffer), Platform_GetLevelExtension());
                }
                SetStartLevelName(acBuffer);
                bSuccess = true;
                break;
            case (LOAD_SAVE_OPERATION_STATE)9:
                bSuccess = true;
                break;
            case (LOAD_SAVE_OPERATION_STATE)10:
                bSuccess = true;
                break;
            case (LOAD_SAVE_OPERATION_STATE)11:
                bSuccess = true;
                s_iActiveProfileIndex = s_iActiveProfileIndexBackup;
                s_bHilightedProfileInUse = s_bHilightedProfileInUseBackup;
                Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = s_iProfileSlotIndexToUseBackup;
                break;
            }

            if (bSuccess) {
                Asura_GUIMenu_System::CloseMenuPage(0x48efe635u);   // "Profile_Menu"
                Asura_GUIMenu_System::OpenMenuPage(0xdc705e00u, true, true);   // "WII_MainMenu"
            }
        }
    }

    if (eResult == SIMP_LOADSAVE_IN_PROGRESS) {
        unsigned int uHashID;
        for (u = 0; u < 5; u++) {
            uHashID = 0;
            switch (u) {
            case 0:
                uHashID = 0x5f933e4bu;
                break;
            case 1:
                uHashID = 0x4e1644ccu;
                break;
            case 2:
                uHashID = 0x3c994b4du;
                break;
            case 3:
                uHashID = 0x2b1c51ceu;
                break;
            case 4:
                uHashID = 0x199f584fu;
                break;
            }

            wchar_t *pwszName = Simp_LoadAndSave::GetProfileName(u);
            if (!pwszName)
                pwszName = Asura_HashedLocalisedText::GetString(0x33155fu, Asura_GetHashID("MENU_PROFILE_LABEL_EMPTY"));

            Asura_GUIMenu_Menu_Page *pxPage = Asura_GUIMenu_System::FindMenuPageByID(0x48efe635u);   // "Profile_Menu"
            if (pxPage) {
                Asura_GUIMenu_Root *pxRootItem = pxPage->FindContainerItemByID(uHashID);
                if (pxRootItem && pxRootItem->GetType() == Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_ELEMENT_TEXT) {
                    static_cast<Asura_GUIMenu_Element_Text *>(pxRootItem)->SetText(pwszName);
                }
            }
        }
    }

    s_bLastLoadSaveBusyFlag = bIsBusy;
}

void Simp_Menus::Profile_UpdateInfo()
{
    if (s_bProfileMenuActive) {
        Asura_GUIMenu_Menu_Page *pxPage = Asura_GUIMenu_System::FindMenuPageByID(0x48efe635u);   // "Profile_Menu"
        if (pxPage) {
            unsigned int uWidgetHash = pxPage->GetActiveWidgetHash();
            if (uWidgetHash != s_uLastKnownProfileHash) {
                int iProfile = (uWidgetHash == 0x13affbc0u) ? 0 : -1;
                iProfile = (uWidgetHash == 0x13affbc1u) ? 1 : iProfile;
                iProfile = (uWidgetHash == 0x13affbc2u) ? 2 : iProfile;
                iProfile = (uWidgetHash == 0x13affbc3u) ? 3 : iProfile;
                iProfile = (uWidgetHash == 0x13affbc4u) ? 4 : iProfile;

                if (iProfile != -1) {
                    s_bHilightedProfileInUse = iProfile == s_iActiveProfileIndex;
                    s_bHilightedProfileEmpty = true;

                    Asura_GUIMenu_Root *pxRootItem = pxPage->FindContainerItemByID(0xbbc432c6u);
                    if (pxRootItem && pxRootItem->GetType() == Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_ELEMENT_TEXT) {
                        wchar_t *pwszName = Simp_LoadAndSave::GetProfileName(iProfile);
                        Asura_GUIMenu_Element_Text *pxText = static_cast<Asura_GUIMenu_Element_Text *>(pxRootItem);
                        if (pwszName) {
                            pxText->SetText(pwszName);
                        } else {
                            pxText->ClearText();
                        }
                    }

                    pxRootItem = pxPage->FindContainerItemByID(0x60f84285u);
                    if (pxRootItem && pxRootItem->GetType() == Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_ELEMENT_TEXT) {
                        wchar_t *pwszTime = Simp_LoadAndSave::GetProfileDateTimeText(iProfile);
                        Asura_GUIMenu_Element_Text *pxText = static_cast<Asura_GUIMenu_Element_Text *>(pxRootItem);
                        if (pwszTime) {
                            pxText->SetText(pwszTime);
                        } else {
                            pxText->ClearText();
                        }
                        if (pwszTime) s_bHilightedProfileEmpty = false;
                    }

                    pxRootItem = pxPage->FindContainerItemByID(0xbbbfb6ccu);
                    if (pxRootItem && pxRootItem->GetType() == Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_ELEMENT_TEXT) {
                        wchar_t *pwszDesc = Simp_LoadAndSave::GetProfileDescription(iProfile);
                        Asura_GUIMenu_Element_Text *pxText = static_cast<Asura_GUIMenu_Element_Text *>(pxRootItem);
                        if (pwszDesc) {
                            pxText->SetText(pwszDesc);
                        } else {
                            pxText->ClearText();
                        }
                    }
                }

                s_uLastKnownProfileHash = uWidgetHash;
            }
        }
    }
}

void Simp_Menus::Profile_UpdateEditing()
{
    switch (s_eEditProfileState) {
    case SIMP_PROFILE_EDIT_START:
        if (s_bSaveAllowed) {
            s_eProfTitleBackup = s_eTitleType;
            ConsoleCmd_SetMenuTitle(SIMP_MENU_TITLE_NONE, false, false);
            const wchar_t *pwszPrompt = Asura_HashedLocalisedText::GetString(0x33155fu, Asura_GetHashID("PROFILE_ENTER_NAME"));
            s_wszProfileEditName[0] = 0;
            Asura_GUIMenu_System::StartTextInput(0, s_wszProfileEditName, 8, pwszPrompt);
            s_eEditProfileState = SIMP_PROFILE_EDIT_UPDATE;
        } else {
            wcscpy(s_wszProfileEditName, L"NoSave");
            s_eEditProfileState = (Simp_Menu_Profile_Edit_State)4;
        }
        break;
    case SIMP_PROFILE_EDIT_UPDATE:
        Asura_GUIMenu_System::Platform_UpdateTextInput();
        if (Asura_GUIMenu_System::Platform_IsTextInputFinished()) {
            Asura_GUIMenu_System::Platform_EndTextInput();
            if (Asura_GUIMenu_System::Platform_IsTextInputCancelled()) {
                s_wszProfileEditName[0] = 0;
                s_eEditProfileState = (Simp_Menu_Profile_Edit_State)4;
            } else if (Simp_PlayerProfileLoadAndSave::Platform_IsProfileNameDuplicate(s_wszProfileEditName)) {
                Asura_GUIMenu_System::OpenMenuPage(0x6d2b60ceu, true, true);   // "save_name_exists"
                s_eEditProfileState = SIMP_PROFILE_EDIT_FINISH;
                s_eCalloutDisplay = 8;
            } else {
                s_eEditProfileState = (Simp_Menu_Profile_Edit_State)4;
            }
        }
        break;
    case (Simp_Menu_Profile_Edit_State)4:
        s_eEditProfileState = SIMP_PROFILE_EDIT_NONE;
        if (Asura_GUIMenu_System::Platform_IsTextInputCancelled()) {
            Asura_GUIMenu_System::OpenMenuPage(0xde1052e6u, true, true);   // "WII_StartScreen"
        } else {
            s_eTitleType = s_eProfTitleBackup;
            ClearPlayerPreferences();
            Simp_Settings::Initialise();

            Simp_PlayerProfile &xProfile = *Simp_Settings::GetPlayerProfile(0);
            xProfile.SetProfileName(s_wszProfileEditName);

            s_bCheatProfileNameEntered = false;
            s_bLoadSaveProcessing = true;

            char acBuffer[128];
            Asura_PrintfToBfr(acBuffer, "envs\\01_LOC.%s", 128, true, Platform_GetLevelExtension());
            SetStartLevelName(acBuffer);
            Simp_Settings::SetLevelName(acBuffer);

            s_iProfileSlotIndexToUseBackup = Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex;
            Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = s_iActiveProfileIndex;
            Simp_LoadAndSave::SetLevelFileName(acBuffer);
            Simp_LoadAndSave::s_bIsLoadingSavedCheckpoint = false;
            Simp_LoadAndSave::s_bGameInProgress = true;
            Simp_LoadAndSave::DoSave(false, false, false);
            Simp_LoadAndSave::DoMemCardSave();
            s_bStartupProfileFinishSave = true;
        }
        break;
    }
}

static const unsigned int uMENU_PROCEED_NO_SAVE = Asura_GetHashID("MENU_PROCEED_NO_SAVE");

bool ProceedWithoutSaving::s_bActive;
bool ProceedWithoutSaving::s_bStarting;
unsigned int ProceedWithoutSaving::s_uResult;
unsigned int ProceedWithoutSaving::s_uLastFocusedMenu;

void ProceedWithoutSaving::Update()
{
    if (s_bActive) {
        if (s_bStarting) {
            Simp_Menus::s_uQuitBoxVal = 0;
            if (!Asura_GUIMenu_System::IsMenuPageHashActive(0x69ecc54fu)) {   // "Quit_Menu"
                Asura_GUIMenu_Menu_Page *pxPage = Asura_GUIMenu_System::FindMenuPageByID(0x69ecc54fu);   // "Quit_Menu"
                if (pxPage) {
                    Asura_GUIMenu_Element_Text *pxText =
                        static_cast<Asura_GUIMenu_Element_Text *>(pxPage->FindContainerItemByID(0x8adaf89au));
                    if (pxText) {
                        pxPage->SetStartupOverrideWidgetID(0xe19e0b38u);
                        pxText->SetTextID(uMENU_PROCEED_NO_SAVE);
                        pxText->m_uTextPageHash = 0x33155fu;
                        s_uLastFocusedMenu = Asura_GUIMenu_System::GetFocusedMenuByID();
                        Asura_GUIMenu_System::OpenMenuPage(0x69ecc54fu, true, false);   // "Quit_Menu"
                        if (Asura_GUIMenu_System::IsMenuPageHashActive(0x69ecc54fu)) s_bStarting = false;   // "Quit_Menu"
                    }
                }
            }
            if (s_bStarting) return;
        }

        if (Simp_Menus::s_uQuitBoxVal) {
            if (Asura_GUIMenu_System::IsMenuPageHashActive(0x69ecc54fu)) {   // "Quit_Menu"
                Asura_GUIMenu_System::CloseMenuPage(0x69ecc54fu);   // "Quit_Menu"
                if (Asura_GUIMenu_System::IsMenuPageHashActive(s_uLastFocusedMenu))
                    Asura_GUIMenu_System::SetFocusedMenuByID(s_uLastFocusedMenu);
            }
            s_bActive = false;
            s_uResult = Simp_Menus::s_uQuitBoxVal;
            s_uLastFocusedMenu = 0;
        }
    }
}

void Simp_Menus::Profile_WaitForStartupProfileFinishSave()
{
    if (s_bStartupProfileFinishSave) {
        if (ProceedWithoutSaving::s_bActive) {
            ProceedWithoutSaving::Update();
            if (!ProceedWithoutSaving::s_bActive) {
                if (ProceedWithoutSaving::s_uResult != 2) {
                    LoadLevel();
                } else {
                    if (s_bProfileOSKOnStartup) {
                        Asura_GUIMenu_System::OpenMenuPage(0xde1052e6u, true, true);   // "WII_StartScreen"
                    } else {
                        Asura_GUIMenu_System::OpenMenuPage(0xdc705e00u, true, true);   // "WII_MainMenu"
                    }
                    s_iActiveProfileIndex = s_iActiveProfileIndexBackup;
                    s_bHilightedProfileInUse = s_bHilightedProfileInUseBackup;
                    Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = s_iProfileSlotIndexToUseBackup;
                }
                s_bStartupProfileFinishSave = false;
            }
        } else if (!Simp_LoadAndSave::IsBusy()) {
            if (Simp_PlayerProfileLoadAndSave::s_eResult == SIMP_LOADSAVE_CANCELLED) {
                if (!ProceedWithoutSaving::s_bActive) {
                    ProceedWithoutSaving::s_bActive = true;
                    ProceedWithoutSaving::s_bStarting = true;
                    ProceedWithoutSaving::s_uResult = 0;
                }
            } else {
                LoadLevel();
                s_bStartupProfileFinishSave = false;
            }
        }
    }
}

bool Simp_Menus::ConsoleCmd_SetupProfileSelectionData(bool help)
{
    if (help) {
        Asura_CommandConsole::Printf("Used to setup the dynamic data in the profile selection screen.");
    } else {
        s_eTitleType = SIMP_MENU_TITLE_NONE;
        s_eCalloutDisplay = 0;
        Simp_LoadAndSave::DoMemCardGetDirectory();
        s_bProfileMenuActive = true;
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_ShutdownProfileSelectionData(bool)
{
    s_bProfileMenuActive = false;
    s_uLastKnownProfileHash = 0;
    return true;
}

bool Simp_Menus::ConsoleCmd_SetProfileNameText(bool help)
{
    if (help) Asura_CommandConsole::Printf("sets the text element that needs the current profile name.");
    return true;
}

bool Simp_Menus::ConsoleCmd_CreateOrLoadProfile(unsigned int uProfileIndex, bool, bool)
{
    switch (s_eProfileMenuType) {
    case SIMP_PROFILE_GUI_TYPE_SAVE:
        if (s_bHilightedProfileEmpty) {
            Asura_GUIMenu_System::CloseMenuPage(0x48efe635u);   // "Profile_Menu"
            s_iActiveProfileIndexBackup = s_iActiveProfileIndex;
            s_bHilightedProfileInUseBackup = s_bHilightedProfileInUse;
            s_iActiveProfileIndex = uProfileIndex;
            StartProfileEditing(false);
        } else {
            s_bLoadSaveProcessing = true;
            s_iActiveProfileIndex = uProfileIndex;
            Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = uProfileIndex;
            Simp_LoadAndSave::DoMemCardSave();
        }
        break;
    case SIMP_PROFILE_GUI_TYPE_DELETE:
        break;
    default:
        if (s_bHilightedProfileEmpty) {
            Asura_GUIMenu_System::CloseMenuPage(0x48efe635u);   // "Profile_Menu"
            s_iActiveProfileIndexBackup = s_iActiveProfileIndex;
            s_bHilightedProfileInUseBackup = s_bHilightedProfileInUse;
            s_iActiveProfileIndex = uProfileIndex;
            StartProfileEditing(false);
        } else {
            s_bLoadSaveProcessing = true;
            s_iActiveProfileIndex = uProfileIndex;
            Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = uProfileIndex;
            Simp_LoadAndSave::DoMemCardLoad();
        }
        break;
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_CancelCreateProfile(bool)
{
    Asura_GUIMenu_System::Platform_EndTextInput();
    s_eEditProfileState = SIMP_PROFILE_EDIT_NONE;
    Asura_GUIMenu_System::CloseMenuPage(0x419dd6b2u);
    if (s_bProfileOSKOnStartup) {
        Asura_GUIMenu_System::OpenMenuPage(0xde1052e6u, true, false);   // "WII_StartScreen"
    } else {
        Asura_GUIMenu_System::OpenMenuPage(0x48efe635u, true, false);   // "Profile_Menu"
    }
    s_iActiveProfileIndex = s_iActiveProfileIndexBackup;
    s_bHilightedProfileInUse = s_bHilightedProfileInUseBackup;
    return true;
}

bool Simp_Menus::ConsoleCmd_DeInitSimpOSK(bool)
{
    Asura_GUIMenu_System::Platform_EndTextInput();
    s_eEditProfileState = SIMP_PROFILE_EDIT_NONE;
    return true;
}

bool Simp_Menus::ConsoleCmd_RestartOSK(bool)
{
    s_eEditProfileState = SIMP_PROFILE_EDIT_START;
    s_eCalloutDisplay = 0;
    return true;
}

bool Simp_Menus::ConsoleCmd_LoadProfile(unsigned int uProfileIndex, bool, bool)
{
    s_bLoadSaveProcessing = true;
    s_iActiveProfileIndex = uProfileIndex;
    Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = uProfileIndex;
    Simp_LoadAndSave::DoMemCardLoad();
    return true;
}

bool Simp_Menus::ConsoleCmd_DeleteProfile(unsigned int uProfileIndex, bool, bool)
{
    if (!s_bHilightedProfileEmpty && !s_bHilightedProfileInUse) {
        s_iActiveProfileIndexBackup = s_iActiveProfileIndex;
        s_bHilightedProfileInUseBackup = s_bHilightedProfileInUse;
        s_iProfileSlotIndexToUseBackup = Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex;
        s_bLoadSaveProcessing = true;
        s_iActiveProfileIndex = uProfileIndex;
        Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = uProfileIndex;
        Simp_LoadAndSave::DoMemCardDelete();
    }
    return true;
}

bool Simp_Menus::ConsoleCmd_OpenPSPQueryMenu(bool)
{
    Asura_GUIMenu_System::OpenMenuPage(0x8a71c328u, true, true);
    return true;
}

void Simp_Menus::StartProfileEditing(bool bOSKOnStartup)
{
    s_eEditProfileState = SIMP_PROFILE_EDIT_START;
    s_bProfileOSKOnStartup = bOSKOnStartup;
}
