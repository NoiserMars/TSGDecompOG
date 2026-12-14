#ifndef ASURA_GUIMENU_CONSOLECMD_H
#define ASURA_GUIMENU_CONSOLECMD_H

// Menu console command.
#include "Asura_StringView.h"

class Asura_Chunk_Stream;

// Console command run by a menu item: name and arguments (overridable at run time).
class Asura_GUIMenu_ConsoleCmd {
public:
    bool Execute(const char *szArgumentOverride, void (*pfnOutputCallback)(const wchar_t *)) const;
    bool ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    void Copy(const Asura_GUIMenu_ConsoleCmd *pxCmd);

    Asura_String m_xConsoleCmdName; // 0x00
    Asura_String m_xConsoleCmdArgs; // 0x0C
};
typedef char GUIMenuConsoleCmdSize[sizeof(Asura_GUIMenu_ConsoleCmd) == 0x18 ? 1 : -1];

#endif
