// Wii save layer. One NAND file per profile slot ("<profile name>.<slot>", 0x40000 bytes; empty slots are
// "empty<slot>"), save banner alongside. Driven by the menu pages via console commands: new game, overwrite,
// load, file creation, success/failure reports, existing-save scan, NAND space check, return to Wii menu,
// delete all saves.
#include "Asura_MemoryManagement_System.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: it's defined before Asura_Wii_NAND.h is included, so it comes before that header's banner file name.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Wii_LoadAndSave.h"
#include "Asura_ProtoSaveBlock.h"
#include "Asura_Wii_NAND.h"
#include "Simp_PlayerProfileLoadAndSave.h"
#include "Simp_LoadAndSave.h"
#include "Simp_Menus.h"
#include "Simp_Settings.h"
#include "Asura_Input.h"
#include "Asura_GX.h"
#include "Asura_CommandConsole.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_String.h"
#include "MSL_string.h"

// MSL C.
extern "C" int strncmp(const char *, const char *, unsigned long);
extern "C" int atoi(const char *);

// Empty-slot file prefix and the slot buttons' name prefix.
const char *szEMPTY_SLOT_PREFIX = "empty";
static const char szSIMP_WII_SLOT_TEXT[] = "slot_text_";

// Save layer state.
unsigned int Simp_Wii_LoadAndSave::s_uProfileIndex;
bool Simp_Wii_LoadAndSave::s_bFinished = true;
bool Simp_Wii_LoadAndSave::s_bCreatedBanner;
bool Simp_Wii_LoadAndSave::s_bNANDBusy;
bool Simp_Wii_LoadAndSave::s_bNANDError;
Asura_StaticSaveBlock *Simp_Wii_LoadAndSave::s_pxSaveBlock;
Asura_StaticSaveBlock *Simp_Wii_LoadAndSave::s_pxLoadBlock;
unsigned int Simp_Wii_LoadAndSave::s_uCallingMenu;
bool Simp_Wii_LoadAndSave::s_abSaveExists[3];
char *Simp_Wii_LoadAndSave::s_aszSaveFilenames[3];
bool Simp_Wii_LoadAndSave::s_bNANDCheckFinished;
unsigned int Simp_Wii_LoadAndSave::s_uNANDCheckResult;

// Registers the save layer's console commands and variables.
void Simp_Wii_LoadAndSave::Initialise()
{
    Asura_CommandConsole::AddCmd(L"Menu.Wii.ChooseNewGame", ConsoleCmd_ChooseNewGame, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.NewGame", ConsoleCmd_NewGame, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.OverwriteGame", ConsoleCmd_OverwriteGame, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.CancelOverwrite", ConsoleCmd_CancelOverwrite, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.LoadGame", ConsoleCmd_LoadGame, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.CreateNextFile", ConsoleCmd_CreateNextFile, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.SaveSuccess", ConsoleCmd_SaveSuccess, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.LoadSuccess", ConsoleCmd_LoadSuccess, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.LoadFailure", ConsoleCmd_LoadFailure, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.Finish", ConsoleCmd_Finish, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.CheckExisting", ConsoleCmd_CheckExisting, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.CheckNAND", ConsoleCmd_CheckNAND, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.ReturnToWiiMenu", ConsoleCmd_ReturnToWiiMenu, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.Wii.DeleteFiles", ConsoleCmd_DeleteFiles, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);

    Asura_CommandConsole::AddVar(L"Menu.Wii.NANDBusy", &s_bNANDBusy, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Wii.NANDError", &s_bNANDError, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Wii.CreatedBanner", &s_bCreatedBanner, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Wii.NANDCheckFinished", &s_bNANDCheckFinished, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Wii.NANDCheckResult", &s_uNANDCheckResult, 0, 2, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Wii.SaveExists.0", &s_abSaveExists[0], Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Wii.SaveExists.1", &s_abSaveExists[1], Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.Wii.SaveExists.2", &s_abSaveExists[2], Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

void Simp_Wii_LoadAndSave::Shutdown()
{
}

// Publishes the NAND busy and error state. Returns true once the current operation has finished.
bool Simp_Wii_LoadAndSave::Update()
{
    s_bNANDBusy = Asura_Wii_NAND::IsBusy();
    s_bNANDError = Asura_Wii_NAND::HasError();
    return s_bFinished;
}

// A manual save is an autosave.
void Simp_Wii_LoadAndSave::BeginManualSave(const Asura_StaticSaveBlock &xSaveBlock)
{
    BeginAutoSave(xSaveBlock);
}

// Saves the block to the profile's slot as "<profile name>.<slot>", replacing the slot's previous file, and
// writes the block's used and free bytes.
void Simp_Wii_LoadAndSave::BeginAutoSave(const Asura_StaticSaveBlock &xSaveBlock)
{
    if (!Asura_Wii_NAND::IsBusy()) {
        if (!Simp_Menus::s_bSaveAllowed) {
            s_bFinished = true;
            Simp_PlayerProfileLoadAndSave::s_bLoadSaveOperationState = (LOAD_SAVE_OPERATION_STATE)9;
        } else {
            s_uCallingMenu = Asura_GUIMenu_System::GetFocusedMenuByID();
            if (s_aszSaveFilenames[s_uProfileIndex])
                Asura_Wii_NAND::DeleteFile(s_aszSaveFilenames[s_uProfileIndex]);
            Asura_GUIMenu_System::OpenMenuPage(0x64cbf462, true, true);    // "wii_saving"

            char szFilename[13];
            unsigned int uProfileIndex = s_uProfileIndex;
            Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
            char szProfileName[11];
            Asura_PrintfToBfr(szProfileName, "%S", 11, true, pxProfile->m_wszProfileName);
            Asura_PrintfToBfr(szFilename, "%s.%u", 13, true, szProfileName, uProfileIndex);
            Asura_Wii_NAND::WriteFile(szFilename, xSaveBlock.m_pcStart, xSaveBlock.m_uSpaceUsed + xSaveBlock.m_uSpaceLeft,
                                      true, true);
            s_bNANDBusy = true;
            s_pxSaveBlock = (Asura_StaticSaveBlock *)&xSaveBlock;
            s_bFinished = false;
            s_bCreatedBanner = false;
        }
    }
}

// Starts the startup check. Opens its pages and resets the menu title.
void Simp_Wii_LoadAndSave::BeginStartup(Asura_StaticSaveBlock &xSaveBlock)
{
    s_pxLoadBlock = &xSaveBlock;
    Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = -1;
    Asura_GUIMenu_System::OpenMenuPage(0xa30775bb, true, true);    // "wii_new_or_load"
    Asura_GUIMenu_System::OpenMenuPage(0xa3501935, false, false);    // "Wii_MenuBackground"
    Simp_Menus::ConsoleCmd_SetMenuTitle(0, false, false);
    s_bFinished = false;
}

// Starts a load from the load page.
void Simp_Wii_LoadAndSave::BeginLoad(Asura_StaticSaveBlock &xSaveBlock)
{
    s_pxLoadBlock = &xSaveBlock;
    Asura_GUIMenu_System::OpenMenuPage(0xd99ddcf7, true, true);    // "wii_choose_load_slot"
    s_bFinished = false;
}

// Opens the new-game page.
bool Simp_Wii_LoadAndSave::ConsoleCmd_ChooseNewGame(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Opens the choose new game menu if saving is allowed");
    } else {
        Asura_GUIMenu_System::OpenMenuPage(0xea18ae9e, true, true);    // "wii_checking_memory"
    }
    return true;
}

// Starts a new game in a slot, asking first if the slot already holds a save. Key 10 on controller 0 unlocks
// everything.
bool Simp_Wii_LoadAndSave::ConsoleCmd_NewGame(unsigned int uSlot, bool bQuery, bool bHelp)
{
    if (bQuery || bHelp) {
        Asura_CommandConsole::Printf("Creates a new game at this profile slot");
    } else {
        if (Asura_Input::IsKeyPressed(0, 10))
            Simp_Settings::GetPlayerProfile(0)->UnlockAll();
        Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = -1;
        s_uProfileIndex = uSlot;
        if (s_abSaveExists[uSlot]) {
            Asura_GUIMenu_System::OpenMenuPage(0xc7a4b400, true, true);    // "wii_overwrite_prompt"
        } else {
            s_bFinished = true;
        }
    }
    return true;
}

// Player chose to overwrite, so the operation is finished.
bool Simp_Wii_LoadAndSave::ConsoleCmd_OverwriteGame(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Overwrites a game at this profile slot");
    } else {
        s_bFinished = true;
    }
    return true;
}

// Player didn't overwrite: opens page 0xe2d435fd.
bool Simp_Wii_LoadAndSave::ConsoleCmd_CancelOverwrite(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Cancels the overwrite and returns to the previous menu");
    } else {
        Asura_GUIMenu_System::OpenMenuPage(0xe2d435fd, true, true);    // "wii_choose_new_slot"
    }
    return true;
}

// Loads a slot's file if it's the full save size, and reports a busy read.
bool Simp_Wii_LoadAndSave::ConsoleCmd_LoadGame(unsigned int uSlot, bool bQuery, bool bHelp)
{
    if (bQuery || bHelp) {
        Asura_CommandConsole::Printf("Loads a game at this profile slot");
    } else {
        s_uProfileIndex = uSlot;
        if (s_abSaveExists[uSlot]) {
            Asura_GUIMenu_System::CloseMenuPage(0xd99ddcf7);    // "wii_choose_load_slot"
            s_pxLoadBlock->Clear(false);
            void *pvBuffer = s_pxLoadBlock->GetAccessPointer(0x40000);
            const char *szFilename = s_aszSaveFilenames[s_uProfileIndex];
            if (Asura_Wii_NAND::GetFileSize(szFilename) != 0x40000) {
                Asura_GUIMenu_System::OpenMenuPage(0x527319b2, true, true);    // "wii_file_corrupt"
                Simp_Menus::s_bSaveAllowed = false;
            } else if (Asura_Wii_NAND::ReadFile(szFilename, pvBuffer, 0x40000, true)) {
                Asura_GUIMenu_System::OpenMenuPage(0xd9208cd4, true, true);    // "wii_loading"
                s_bNANDBusy = true;
            }
        }
    }
    return true;
}

// Writes the save block to the first free slot as "empty<slot>". If every slot is taken, drops the block and
// writes the banner if it's missing.
bool Simp_Wii_LoadAndSave::ConsoleCmd_CreateNextFile(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Starts the creation of the next file");
    } else {
        ConsoleCmd_CheckExisting(false);
        for (unsigned int u = 0; u < 3; ++u) {
            if (!s_aszSaveFilenames[u]) {
                char szFilename[13];
                Asura_PrintfToBfr(szFilename, "%s%u", 13, true, szEMPTY_SLOT_PREFIX, u);
                Asura_Wii_NAND::WriteFile(szFilename, s_pxSaveBlock->m_pcStart,
                                          s_pxSaveBlock->m_uSpaceUsed + s_pxSaveBlock->m_uSpaceLeft, true, true);
                s_bNANDBusy = true;
                return true;
            }
        }
        s_pxSaveBlock = 0;
        if (!Asura_Wii_NAND::DoesBannerExist()) {
            // NOTE: the title is fetched into a local before the description, as the build needs.
            const wchar_t *wszTitle = Asura_HashedLocalisedText::GetString(0x1cbd7, 0xe0f94af3);    // "wii_nand_banner_title"
            const wchar_t *wszDesc = Asura_HashedLocalisedText::GetString(0x1cbd7, 0x3084d696);    // "wii_nand_banner_desc"
            Asura_Wii_NAND::WriteBanner(wszTitle, wszDesc, "/graphics/nand_banner.tpl", "/graphics/nand_icon.tpl", true);
            s_bNANDBusy = true;
        }
        s_bCreatedBanner = true;
    }
    return true;
}

// Reports a finished save.
bool Simp_Wii_LoadAndSave::ConsoleCmd_SaveSuccess(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Signals that the save has been successful");
    } else {
        Simp_PlayerProfileLoadAndSave::s_bLoadSaveOperationState = (LOAD_SAVE_OPERATION_STATE)9;
    }
    return true;
}

// Validates the loaded block (the used size is passed twice, as the game does). Valid data gets loaded into the
// game; otherwise saving isn't allowed.
bool Simp_Wii_LoadAndSave::ConsoleCmd_LoadSuccess(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Signals that the load has been successful");
    } else {
        bool bDataOK = Simp_LoadAndSave::LoadDataValidationFunction(s_pxLoadBlock->m_pcStart, s_pxLoadBlock->m_uSpaceUsed,
                                                                    s_pxLoadBlock->m_uSpaceUsed);
        if (!bDataOK) {
            Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = -1;
            Simp_Menus::s_bSaveAllowed = false;
        } else {
            Simp_Menus::s_bSaveAllowed = true;
            Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = 0;
            Simp_LoadAndSave::GameLoadedCallback(*s_pxLoadBlock);
            Simp_PlayerProfileLoadAndSave::s_bLoadSaveOperationState = (LOAD_SAVE_OPERATION_STATE)8;
        }
    }
    return true;
}

// Failed load: no profile slot, and saving isn't allowed.
bool Simp_Wii_LoadAndSave::ConsoleCmd_LoadFailure(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Signals that the load has failed");
    } else {
        Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = -1;
        Simp_Menus::s_bSaveAllowed = false;
    }
    return true;
}

// Ends the operation and gives focus back to the menu that started it.
bool Simp_Wii_LoadAndSave::ConsoleCmd_Finish(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Sets the focus back to the menu which called the load/save");
    } else {
        if (s_uCallingMenu) {
            Asura_GUIMenu_System::SetFocusedMenuByID(s_uCallingMenu);
            s_uCallingMenu = 0;
        }
        Simp_PlayerProfileLoadAndSave::s_bLoadSaveOperationState = LSOS_NONE;
        s_bFinished = true;
        Simp_Menus::SyncOptionSettings();
    }
    return true;
}

// Lists the home dir. Skips the banner; "empty<slot>" = free slot, "<name>.<slot>" = save. A second file for the
// same slot gets deleted. Then the slot buttons ("slot_text_<n>", n = 1..3) on the overwrite or load page show each
// save's name minus its ".<slot>".
bool Simp_Wii_LoadAndSave::ConsoleCmd_CheckExisting(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Checks for existing savegames");
    } else {
        unsigned int uNumFiles = Asura_Wii_NAND::ReadHomeDir();
        s_aszSaveFilenames[0] = 0;
        s_aszSaveFilenames[1] = 0;
        s_aszSaveFilenames[2] = 0;
        for (unsigned int u = 0; u < uNumFiles; ++u) {
            char *szFilename = Asura_Wii_NAND::GetFilenameInHomeDir(u);
            if (strncmp(szFilename, szBANNER_FILENAME, strlen(szBANNER_FILENAME)) != 0) {
                const char *szPrefix = szEMPTY_SLOT_PREFIX;
                if (strncmp(szFilename, szPrefix, strlen(szPrefix)) == 0) {
                    int iSlot = atoi(szFilename + strlen(szPrefix));
                    if (s_aszSaveFilenames[iSlot]) {
                        Asura_Wii_NAND::DeleteFile(szFilename);
                    } else {
                        s_aszSaveFilenames[iSlot] = szFilename;
                        s_abSaveExists[iSlot] = false;
                    }
                } else {
                    char *pcExtension = strrchr(szFilename, '.');
                    if (pcExtension) {
                        int iSlot = atoi(pcExtension + 1);
                        if (s_aszSaveFilenames[iSlot]) {
                            Asura_Wii_NAND::DeleteFile(szFilename);
                        } else {
                            s_aszSaveFilenames[iSlot] = szFilename;
                            s_abSaveExists[iSlot] = true;
                        }
                    }
                }
            }
        }

        Asura_GUIMenu_Menu_Page *pxPage = 0;
        if (Asura_GUIMenu_System::IsMenuPageHashActive(0xe2d435fd)) {    // "wii_choose_new_slot"
            pxPage = Asura_GUIMenu_System::GetMenuPageByID(0xe2d435fd);    // "wii_choose_new_slot"
        } else if (Asura_GUIMenu_System::IsMenuPageHashActive(0xd99ddcf7)) {    // "wii_choose_load_slot"
            pxPage = Asura_GUIMenu_System::GetMenuPageByID(0xd99ddcf7);    // "wii_choose_load_slot"
        }
        if (pxPage) {
            for (unsigned int u = 0; u < 3; ++u) {
                wchar_t awcName[16];
                char szItemName[12];
                Asura_PrintfToBfr(szItemName, "%s%u", 12, true, szSIMP_WII_SLOT_TEXT, u + 1);
                Asura_String xItemName(szItemName);
                Asura_GUIMenu_Root *pxItem = pxPage->FindContainerItemByLocalName(xItemName);
                if (pxItem && s_aszSaveFilenames[u]) {
                    Asura_PrintfToBfr(awcName, L"%S", 13, true, s_aszSaveFilenames[u]);
                    awcName[strlen(s_aszSaveFilenames[u]) - 2] = 0;
                    ((Asura_GUIMenu_Element_Text *)pxItem)->SetText(awcName);
                }
            }
        }
    }
    return true;
}

// Saving is allowed outright if the banner and all three slot files exist. Otherwise the NAND space check for
// 48 blocks / 3 inodes decides (result 1 = no space, 2 = no inodes, else 0).
bool Simp_Wii_LoadAndSave::ConsoleCmd_CheckNAND(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Checks for available space");
    } else {
        bool bFilesExist = true;
        if (Asura_Wii_NAND::DoesBannerExist()) {
            ConsoleCmd_CheckExisting(false);
            for (int i = 0; i < 3; ++i) {
                if (!s_aszSaveFilenames[i]) bFilesExist = false;
            }
        } else {
            bFilesExist = false;
        }
        if (bFilesExist) {
            s_bNANDCheckFinished = true;
            s_uNANDCheckResult = 0;
            Simp_Menus::s_bSaveAllowed = true;
        } else {
            unsigned int uAnswer = Asura_Wii_NAND::CheckAvailableSpaceBlocks(48, 3);
            if (uAnswer & 5) {
                Simp_Menus::s_bSaveAllowed = false;
                s_uNANDCheckResult = 1;
            } else if (uAnswer & 10) {
                Simp_Menus::s_bSaveAllowed = false;
                s_uNANDCheckResult = 2;
            } else {
                Simp_Menus::s_bSaveAllowed = true;
                s_uNANDCheckResult = 0;
            }
            s_bNANDCheckFinished = true;
        }
    }
    return true;
}

// Returns to the Wii menu.
bool Simp_Wii_LoadAndSave::ConsoleCmd_ReturnToWiiMenu(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Returns to the Wii Menu");
    } else {
        Asura_GX::ReturnToMenu();
    }
    return true;
}

// Deletes every save file and the banner. Saving is allowed again.
bool Simp_Wii_LoadAndSave::ConsoleCmd_DeleteFiles(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf("Deletes all savegame data");
    } else {
        for (unsigned int u = 0; u < 3; ++u) {
            if (s_aszSaveFilenames[u])
                Asura_Wii_NAND::DeleteFile(s_aszSaveFilenames[u]);
            s_aszSaveFilenames[u] = 0;
            s_abSaveExists[u] = false;
        }
        Asura_Wii_NAND::DeleteFile("banner.bin");
        Simp_Menus::s_bSaveAllowed = true;
    }
    return true;
}

// True if another existing slot's file has this profile name (converted the same way BeginAutoSave does).
// NOTE: player 0's profile is fetched and not used, as in the original.
bool Simp_Wii_LoadAndSave::IsProfileNameDuplicate(const wchar_t *pwcName)
{
    Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
    char szProfileName[11];
    Asura_PrintfToBfr(szProfileName, "%S", 11, true, pwcName);
    unsigned int uProfileIndex = s_uProfileIndex;
    const char *szFilename;
    for (unsigned int u = 0; u < 3; ++u) {
        if (u != uProfileIndex && s_abSaveExists[u]) {
            szFilename = s_aszSaveFilenames[u];
            if (szFilename && !strncmp(szProfileName, szFilename, strlen(szProfileName)))
                return true;
        }
    }
    return false;
}
