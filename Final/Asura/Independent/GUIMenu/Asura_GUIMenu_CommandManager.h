#ifndef ASURA_GUIMENU_COMMANDMANAGER_H
#define ASURA_GUIMENU_COMMANDMANAGER_H

// Console commands a menu item runs for each button action.
#include "Asura_GUIMenu_ConsoleCmd.h"

// Button action + the console command it runs.
class Asura_GUIMenu_ActionButtonCommand {
public:
    unsigned int m_uButtonAction;                                            // 0x00
    Asura_GUIMenu_ConsoleCmd m_xCommand;                                     // 0x04
};
typedef char AsuraGUIMenuActionButtonCommandSize[sizeof(Asura_GUIMenu_ActionButtonCommand) == 28 ? 1 : -1];

// A menu item's action-button commands. Execute runs the one for an accepted button, optionally playing the menu
// sound.
class Asura_GUIMenu_CommandManager {
public:
    Asura_GUIMenu_CommandManager();
    ~Asura_GUIMenu_CommandManager();
    void Initialise(unsigned int uMaxCommands);
    void Execute(unsigned int uButtonAcceptType, bool bPlaySound) const;
    void Execute(unsigned int uButtonAcceptType, int iArgument, bool bPlaySound) const;
    bool ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    void Copy(const Asura_GUIMenu_CommandManager *pxCmdManager);
    void SetActionButtonCount(unsigned int uCount);
    Asura_GUIMenu_ActionButtonCommand *GetActionButtonCommandData(unsigned int uIndex);

private:
    Asura_GUIMenu_ActionButtonCommand *m_pxActionButtonCommand; // 0x00
    unsigned int m_uNumActionButtonCommands;                    // 0x04
};
typedef char AsuraGUIMenuCommandManagerSize[sizeof(Asura_GUIMenu_CommandManager) == 8 ? 1 : -1];

#endif
