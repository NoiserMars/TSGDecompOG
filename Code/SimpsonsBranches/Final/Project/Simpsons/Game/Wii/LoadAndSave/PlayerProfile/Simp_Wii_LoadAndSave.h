#ifndef SIMP_WII_LOADANDSAVE_H
#define SIMP_WII_LOADANDSAVE_H

// Wii save/load for the player profiles: NAND save and load, the banner, the save files, and the console commands
// the save menus drive.

class Asura_StaticSaveBlock;

// Runs the save, load and startup checks against NAND for the profile slots. All static.
class Simp_Wii_LoadAndSave {
public:
    static void Initialise();
    static void Shutdown();
    static bool Update();
    static void BeginManualSave(const Asura_StaticSaveBlock &xSaveBlock);
    static void BeginAutoSave(const Asura_StaticSaveBlock &xSaveBlock);
    static void BeginStartup(Asura_StaticSaveBlock &xSaveBlock);
    static void BeginLoad(Asura_StaticSaveBlock &xSaveBlock);

    static bool ConsoleCmd_ChooseNewGame(bool bHelp);
    static bool ConsoleCmd_NewGame(unsigned int uSlot, bool bQuery, bool bHelp);
    static bool ConsoleCmd_OverwriteGame(bool bHelp);
    static bool ConsoleCmd_CancelOverwrite(bool bHelp);
    static bool ConsoleCmd_LoadGame(unsigned int uSlot, bool bQuery, bool bHelp);
    static bool ConsoleCmd_CreateNextFile(bool bHelp);
    static bool ConsoleCmd_SaveSuccess(bool bHelp);
    static bool ConsoleCmd_LoadSuccess(bool bHelp);
    static bool ConsoleCmd_LoadFailure(bool bHelp);
    static bool ConsoleCmd_Finish(bool bHelp);
    static bool ConsoleCmd_CheckExisting(bool bHelp);
    static bool ConsoleCmd_CheckNAND(bool bHelp);
    static bool ConsoleCmd_ReturnToWiiMenu(bool bHelp);
    static bool ConsoleCmd_DeleteFiles(bool bHelp);

    static bool IsProfileNameDuplicate(const wchar_t *pwcName);

    static unsigned int s_uProfileIndex;          // the profile slot being saved or loaded
    static bool s_bFinished;                      // starts true
    static bool s_bCreatedBanner;
    static bool s_bNANDBusy;                      // a NAND operation is in progress
    static bool s_bNANDError;
    static Asura_StaticSaveBlock *s_pxSaveBlock;
    static Asura_StaticSaveBlock *s_pxLoadBlock;
    static unsigned int s_uCallingMenu;           // the menu that started the operation
    static bool s_abSaveExists[3];                // which slots already hold a save
    static char *s_aszSaveFilenames[3];           // the save file names in the game's home directory
    static bool s_bNANDCheckFinished;
    static unsigned int s_uNANDCheckResult;       // the result of the NAND check (0..2)
};

#endif
