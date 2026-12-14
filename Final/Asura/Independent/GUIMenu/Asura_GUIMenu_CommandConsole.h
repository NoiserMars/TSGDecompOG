#ifndef ASURA_GUIMENU_COMMANDCONSOLE_H
#define ASURA_GUIMENU_COMMANDCONSOLE_H

// Menu console conditions. A menu item is shown or hidden by comparing console variables with values, combined with
// AND, OR or XOR.
#include "Asura_GUIMenu_ConsoleCmd.h"
#include "Asura_GUIMenu_ConsoleVar.h"

class Asura_Chunk_Stream;

// Comparison between the console variable and the value.
enum Asura_GUIMenu_Display_Condition {
    ASURA_GUIMENU_CONDITION_NONE = 0,
    ASURA_GUIMENU_CONDITION_EQUAL = 1,
    ASURA_GUIMENU_CONDITION_GREATER = 2,
    ASURA_GUIMENU_CONDITION_GREATER_EQUAL = 3,
    ASURA_GUIMENU_CONDITION_LESS = 4,
    ASURA_GUIMENU_CONDITION_LESS_EQUAL = 5,
    NUM_ASURA_GUIMENU_CONDITIONS = 6
};

// How a manager combines its conditions.
enum Asura_GUIMenu_LogicalOperator {
    ASURA_GUIMENU_LOGIC_AND = 0,
    ASURA_GUIMENU_LOGIC_OR = 1,
    ASURA_GUIMENU_LOGIC_XOR = 2,
    ASURA_GUIMENU_LOGIC_NUMTYPES = 3
};

// Condition: console variable, value to compare against, comparison.
class Asura_GUIMenu_ConditionVar {
public:
    Asura_GUIMenu_ConditionVar();
    bool IsConditionMet() const;
    bool ReadFromChunkStream(Asura_Chunk_Stream &xStream);

    void Copy(const Asura_GUIMenu_ConditionVar *pxVar)
    {
        m_xVar.Copy(&pxVar->m_xVar);
        m_xValue = pxVar->m_xValue.Buffer;
        m_eCondition = pxVar->m_eCondition;
    }

    // Compares the variable's value with the condition's. No condition = always met.
    template <class T> bool IsConditionMet(T tVarVal, T tCompVal) const
    {
        switch (m_eCondition) {
        default:
            return true;
        case ASURA_GUIMENU_CONDITION_EQUAL:
            return tVarVal == tCompVal;
        case ASURA_GUIMENU_CONDITION_GREATER:
            return tVarVal > tCompVal;
        case ASURA_GUIMENU_CONDITION_GREATER_EQUAL:
            return tVarVal >= tCompVal;
        case ASURA_GUIMENU_CONDITION_LESS:
            return tVarVal < tCompVal;
        case ASURA_GUIMENU_CONDITION_LESS_EQUAL:
            return tVarVal <= tCompVal;
        }
    }

    Asura_GUIMenu_ConsoleVar m_xVar;                    // 0x00
private:
    Asura_String m_xValue;                              // 0x10
    Asura_GUIMenu_Display_Condition m_eCondition;       // 0x1C
};
typedef char AsuraGUIMenuConditionVarSize[sizeof(Asura_GUIMenu_ConditionVar) == 32 ? 1 : -1];

// Conditions list + combining operator. Can also force the item hidden.
class Asura_GUIMenu_ConditionVarManager {
public:
    Asura_GUIMenu_ConditionVarManager();
    ~Asura_GUIMenu_ConditionVarManager();
    bool IsConditionMet() const;
    void Copy(const Asura_GUIMenu_ConditionVarManager *pxManager);
    bool ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    void SetForceHidden(bool bForceHidden) { m_bForcedHidden = bForceHidden; }

    unsigned int m_uNumConditionVars;                   // 0x00
    Asura_GUIMenu_ConditionVar *m_pxConditionVars;      // 0x04
    Asura_GUIMenu_LogicalOperator m_eOperator;          // 0x08
    bool m_bForcedHidden;                               // 0x0C
};
typedef char AsuraGUIMenuConditionVarManagerSize[sizeof(Asura_GUIMenu_ConditionVarManager) == 16 ? 1 : -1];

#endif
