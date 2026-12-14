#ifndef ASURA_COMMANDCONSOLE_CMDLIST_H
#define ASURA_COMMANDCONSOLE_CMDLIST_H

// Console commands by name, each with its parameter type, function and removal policy.
#include "Asura_CommandConsole.h"

template <class T> class Asura_TemplateHashTree;

// Static store of console commands, in a name-sorted list and a hash tree. Executed by name with parameter text,
// which is converted to the command's parameter type.
class Asura_CommandConsole_CmdList {
public:
    enum CMDTYPE {
        CMDTYPE_VOID,
        CMDTYPE_BOOL,
        CMDTYPE_INT,
        CMDTYPE_UINT,
        CMDTYPE_FLOAT,
        CMDTYPE_STRING,
        CMDTYPE_WSTRING
    };
    // Command function; the member used depends on the parameter type.
    struct CmdFn {
        union {
            bool (*pfnVoid)(bool);
            bool (*pfnBool)(bool, bool, bool);
            bool (*pfnInt)(int, bool, bool);
            bool (*pfnUint)(unsigned int, bool, bool);
            bool (*pfnFloat)(float, bool, bool);
            bool (*pfnString)(const char *, bool, bool);
            bool (*pfnWString)(const wchar_t *, bool, bool);
        };
    };
    // One command.
    struct Node {
        wchar_t *wszName;                           // 0x00
        CMDTYPE eType;                              // 0x04
        CmdFn xCmdFn;                               // 0x08
        Asura_CommandConsole::REMOVE eRemove;       // 0x0C
        unsigned int uRestrictions;                 // 0x10
        Node *pxNext;                               // 0x14
    };

    static inline void Initialise();
    static void Reset();
    static inline void Shutdown();
    static bool Add(const wchar_t *wszCmdName, CMDTYPE eType, const CmdFn &xCmdFn, Asura_CommandConsole::REMOVE eRemove,
                    unsigned int uRestrictions);
    static bool Remove(const wchar_t *wszName);
    static bool Exec(const wchar_t *wszCmdName, const wchar_t *wszParameter, bool bHelpReq, bool *pbReturnValue);
    static const Node *Find(const wchar_t *wszCmdName, bool bAcceptPrefixMatches);
    static const Node *GetRootNode() { return s_pxRoot; }

private:
    static Node *s_pxRoot;
    static Asura_TemplateHashTree<Node *> s_xNodeTree;
};
typedef char AsuraCommandConsoleCmdListNodeSize[sizeof(Asura_CommandConsole_CmdList::Node) == 24 ? 1 : -1];

#endif
