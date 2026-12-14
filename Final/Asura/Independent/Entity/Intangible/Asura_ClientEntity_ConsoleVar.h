#ifndef ASURA_CLIENTENTITY_CONSOLEVAR_H
#define ASURA_CLIENTENTITY_CONSOLEVAR_H

// Client console-variable entity. Level entity that creates or changes a console variable (bool, int or float) on a
// change message.
#include "Asura_Entity_Renderable.h"
#include "Asura_HashedList.h"
#include "Asura_CommandConsole_VarRepository.h"
#include "Asura_Guid.h"

class Asura_Message;
class Asura_Chunk_Stream;

// Change message: operation (set, add, multiply or toggle) + value.
class Asura_Message_Change_ConsoleVar {
public:
    enum FLAGS {
        FLAG_OPERATION_SET = 0,
        FLAG_OPERATION_ADD = 1,
        FLAG_OPERATION_MULTIPLY = 2,
        FLAG_OPERATION_TOGGLE_BOOLEAN = 3,
        FLAG_OPERATION_MASK = 255
    };
    int m_iFlags;                                           // 0x00
    float m_fData;                                          // 0x04
};

//-----------------------------------------------------------------------------
// Purpose: Client entity bound to a named console variable.
//-----------------------------------------------------------------------------
// Can own the variable (adds / removes it from the repository), copy its value, and apply set / add / multiply /
// toggle operations from messages.
class Asura_ClientEntity_ConsoleVar : public Asura_Entity_Client {
public:
    enum TYPE {
        TYPE_INVALID = -1,
        TYPE_BOOL = 0,
        TYPE_INT = 1,
        TYPE_FLOAT = 2
    };

    Asura_ClientEntity_ConsoleVar(unsigned int uGuid);
    virtual ~Asura_ClientEntity_ConsoleVar();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    void HandleMessage_Change(const Asura_Message_Change_ConsoleVar *pxData);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);

    TYPE GetType() const { return m_eType; }
    unsigned int GetVarNameHash() const { return m_uVarNameHash; }
    Asura_CommandConsole_VarRepository::Var *GetVar() { return Asura_CommandConsole_VarRepository::Find(m_uVarNameHash); }
    static Asura_CommandConsole_VarRepository::Var::TYPE ConvertType(TYPE eType);
    static TYPE ConvertType(Asura_CommandConsole_VarRepository::Var::TYPE eType);

    static bool TransferConsoleVarToCode(const wchar_t *wszVarName, Asura_CommandConsole_VarRepository::Var::TYPE eType,
                                         const Asura_CommandConsole_VarRepository::Var::Data &xData,
                                         Asura_CommandConsole::REMOVE eRemove);

protected:
    void RemoveConsoleVar();
    void AddConsoleVar();
    void CopyValueToThis();
    static bool TransferConsoleVar(unsigned int uHash, int iData);
    Asura_CommandConsole_VarRepository::Var::Data GetDefaultData(TYPE eType);
    static void DoSetOperation(Asura_CommandConsole_VarRepository::Var *pxVar, float fData);
    static void DoAddOperation(Asura_CommandConsole_VarRepository::Var *pxVar, float fData);
    static void DoMultiplyOperation(Asura_CommandConsole_VarRepository::Var *pxVar, float fData);
    static void DoToggleBoolean(Asura_CommandConsole_VarRepository::Var *pxVar);
    static void SetBoolean(Asura_CommandConsole_VarRepository::Var *pxVar, bool bData);
    static void SetInteger(Asura_CommandConsole_VarRepository::Var *pxVar, int iNewValue);
    static void SetFloat(Asura_CommandConsole_VarRepository::Var *pxVar, float fNewValue);

private:
    static Asura_Hashed_List<Asura_ClientEntity_ConsoleVar> s_xList;
public:
    static Asura_ClientEntity_ConsoleVar *FindEntity(unsigned int guid);
    static void Create(unsigned int uGuid, Asura_Chunk_Stream &xStream);

    char *m_szVarName;                                      // 0x08
    unsigned int m_uVarNameHash;                            // 0x0C
protected:
    bool m_bOwnsConsoleVar;                                 // 0x10
    TYPE m_eType;                                           // 0x14
    union {                                                 // 0x18
        bool m_bData;
        int m_iData;
        float m_fData;
    };
    unsigned int m_uFlags;                                  // 0x1C
};
typedef char AsuraClientEntityConsoleVarSize[sizeof(Asura_ClientEntity_ConsoleVar) == 48 ? 1 : -1];

// Finds a live console-variable entity by GUID (999 is no entity).
inline Asura_ClientEntity_ConsoleVar *Asura_ClientEntity_ConsoleVar::FindEntity(unsigned int uGuid)
{
    Asura_ClientEntity_ConsoleVar *entity;
    Asura_Hashed_Node<Asura_ClientEntity_ConsoleVar> *node;
    if (uGuid == ASURA_GUID_UNREGISTERED) return 0;
    for (node = s_xList.m_ppxHeadOfList[uGuid & (s_xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
        entity = node->m_pxObject;
        if (uGuid == entity->GetGuid() && !entity->IsDestroyed() && !node->m_bDeleted)
            return entity;
    }
    return 0;
}

#endif
