#ifndef ASURA_COMMANDCONSOLE_VARREPOSITORY_H
#define ASURA_COMMANDCONSOLE_VARREPOSITORY_H

// Console variables by name, each with its type, limits and removal policy.
#include "Asura_CommandConsole.h"

template <class T> class Asura_TemplateHashTree;

// Static store of console variables in a list and a hash tree. Looked up by name or name hash, read / set by type.
class Asura_CommandConsole_VarRepository {
public:
    // One console variable.
    class Var {
    public:
        enum TYPE {
            TYPE_INVALID = -1,
            TYPE_BOOL = 0,
            TYPE_INT = 1,
            TYPE_FLOAT = 2,
            TYPE_STRING = 3
        };
        // Value location, lower / upper limits (buffer size for a string) and restrictions.
        class Data {
        public:
            union {
                unsigned int uPtrVal;
                bool *pbData;
                int *piData;
                float *pfData;
                wchar_t *wszData;
            };
            union {
                int iLowerLimit;
                float fLowerLimit;
            };
            union {
                int iUpperLimit;
                float fUpperLimit;
                unsigned int uBfrSize;
            };
            unsigned int uRestrictions;
        };

        Var(wchar_t *wszName, const char *szDesc, bool bReadOnly, bool *pbModified, TYPE eType, Asura_CommandConsole::REMOVE eRemove, Data xData);
        // Frees name and description, removes the variable from the list.
        inline ~Var();

        wchar_t *m_wszName;                         // 0x00
        char *m_szDesc;                             // 0x04
        bool m_bReadOnly;                           // 0x08
        bool *m_pbModified;                         // 0x0C
        TYPE m_eType;                               // 0x10
        Asura_CommandConsole::REMOVE m_eRemove;     // 0x14
        Data m_xData;                               // 0x18
        Var *m_pxNext;                              // 0x28
    };

    static inline void Initialise();
    static inline void Reset();
    static inline void Shutdown();
    static inline bool Remove(const wchar_t *wszVarName, const bool bRemoveChildren);
    static inline bool MakeVarReadOnly(const wchar_t *wszVarName);
    static inline bool IsVarReadOnly(const wchar_t *wszVarName);
    static const Var *GetRootNode() { return s_pxRoot; }
    static Var *Find(const unsigned int uHash);
    static Var *Find(const char *szName);
    static inline Var *Find(const wchar_t *wszName);
    static bool ReportValue(const wchar_t *wszVarName);
    static bool ReportRange(const wchar_t *wszVarName);
    static bool Add(const wchar_t *wszVarName, Var::TYPE eType, const Var::Data &xData, Asura_CommandConsole::REMOVE eRemove,
                    bool bConsoleVarEntity);
    static bool GetBoolValue(const unsigned int uHash);
    static int GetIntValue(const unsigned int uHash);
    static float GetFloatValue(const unsigned int uHash);
    static const wchar_t *GetUnicodeStringValue(const unsigned int uHash);
    static bool SetBoolValue(const char *szVarName, bool bValue);
    static bool SetIntValue(const char *szVarName, int iValue);
    static bool SetFloatValue(const char *szVarName, float fValue);
    static bool SetUnicodeStringValue(const char *szVarName, const wchar_t *wszValue);
    static bool SetValue(const wchar_t *wszVarName, const wchar_t *wszValue, bool *pbSetOK);

private:
    static inline void UnlinkVar(Var &xVar);
    static Var *s_pxRoot;
    static Asura_TemplateHashTree<Var *> s_xVarTree;
};
typedef char AsuraCommandConsoleVarSize[sizeof(Asura_CommandConsole_VarRepository::Var) == 44 ? 1 : -1];

#endif
