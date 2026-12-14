#ifndef ASURA_GUIMENU_CONSOLEVAR_H
#define ASURA_GUIMENU_CONSOLEVAR_H

// Menu console variable.
#include "Asura_StringView.h"

class Asura_Chunk_Stream;

// Console variable a menu item reads and writes by name. Name hash (0 for a blank name) is worked out when read from
// the chunk.
class Asura_GUIMenu_ConsoleVar {
public:
    void GetBoolValue(bool &bValue) const;
    void GetFloatValue(float &fValue) const;
    void GetIntValue(int &iValue) const;
    void GetStringValue(wchar_t *wszValue, unsigned int uMaxLength) const;
    void SetBoolValue(bool bValue) const;
    void SetFloatValue(float fValue) const;
    void SetIntValue(int iValue) const;
    void SetStringValue(const wchar_t *wszValue) const;
    unsigned int GetStringBufferSize() const;
    bool ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    bool IsBlank() const;
    void Copy(const Asura_GUIMenu_ConsoleVar *pxVar);

    Asura_String m_xConsoleVarName;             // 0x00
    unsigned int m_uConsoleVarNameHash;         // 0x0C
};
typedef char AsuraGUIMenuConsoleVarSize[sizeof(Asura_GUIMenu_ConsoleVar) == 16 ? 1 : -1];

#endif
