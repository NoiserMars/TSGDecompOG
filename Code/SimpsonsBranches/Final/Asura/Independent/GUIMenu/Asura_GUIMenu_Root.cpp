// GUI menu root, base of every menu page, element and widget. Holds position, colour, translucency, flags, name, hash
// ID, child objects, display conditions, modifiers and animators; reads itself and its children from the menu chunk.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_Allocators.h"
#include "Asura_GUIMenu_Widget_ListBox.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Hash.h"
#include "Asura_Maths.h"
#include "Asura_Mem.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Flag bits used here.
enum {
    ASURA_GUIMENU_ROOT_FLAG_HIDDEN = 0x100,
    ASURA_GUIMENU_ROOT_FLAG_HIDDEN_BY_CONDITION_VAR = 0x200,
    ASURA_GUIMENU_ROOT_FLAG_OLD_STYLE = 0x20,
    ASURA_GUIMENU_ROOT_FLAG_OLD_STYLE_CONVERTED = 0x400
};

inline void Asura_GUIMenu_Root::AllocateContainerArraySpace(unsigned int uMaxContainerCount)
{
    if (uMaxContainerCount && !m_ppxContainerParts) {
        m_uMaxContainerPartsCount = uMaxContainerCount;
        m_ppxContainerParts = new Asura_GUIMenu_Root *[uMaxContainerCount];
        m_uContainerPartsCount = 0;
        for (unsigned int u = 0; u < m_uMaxContainerPartsCount; ++u) {
            m_ppxContainerParts[u] = 0;
        }
    }
}

inline void Asura_GUIMenu_Root::ExpandContainerArraySpace()
{
    if (m_uContainerPartsCount == m_uMaxContainerPartsCount) {
        unsigned int uNewMax = m_uMaxContainerPartsCount + 5;
        Asura_GUIMenu_Root **ppxNewParts = new Asura_GUIMenu_Root *[uNewMax];
        if (ppxNewParts) {
            for (unsigned int u = 0; u < uNewMax; ++u) {
                ppxNewParts[u] = 0;
            }
            if (m_ppxContainerParts) {
                Asura_Mem::Platform_Copy(ppxNewParts, m_ppxContainerParts, m_uMaxContainerPartsCount * sizeof(Asura_GUIMenu_Root *));
                delete[] m_ppxContainerParts;
            }
            m_uMaxContainerPartsCount = uNewMax;
            m_ppxContainerParts = ppxNewParts;
        }
    }
}

inline void Asura_GUIMenu_Root::AllocateModifierArraySpace(unsigned int uMaxModifierCount)
{
    if (uMaxModifierCount && !m_ppxModifiers) {
        m_uMaxModifierCount = uMaxModifierCount;
        m_ppxModifiers = new Asura_GUIMenu_Modifier *[uMaxModifierCount];
        m_uModifierCount = 0;
        for (unsigned int u = 0; u < m_uMaxModifierCount; ++u) {
            m_ppxModifiers[u] = 0;
        }
    }
}

inline void Asura_GUIMenu_Root::AllocateAnimatorArraySpace(unsigned int uMaxAnimatorCount)
{
    if (uMaxAnimatorCount && !m_ppxAnimators) {
        m_uMaxAnimatorCount = uMaxAnimatorCount;
        m_ppxAnimators = new Asura_GUIMenu_Animator *[uMaxAnimatorCount];
        m_uAnimatorCount = 0;
        for (unsigned int u = 0; u < m_uMaxAnimatorCount; ++u) {
            m_ppxAnimators[u] = 0;
        }
    }
}

Asura_GUIMenu_Root::Asura_GUIMenu_Root()
    : m_uType(ASURA_GUIMENU_TYPEID_NONE), m_ppxContainerParts(0), m_uContainerPartsCount(0), m_uMaxContainerPartsCount(0),
      m_uDisplayConditionCount(0), m_uHashName(0), m_eTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL), m_uFlags(0),
      m_ppxModifiers(0), m_uModifierCount(0), m_uMaxModifierCount(0), m_ppxAnimators(0), m_uAnimatorCount(0),
      m_uMaxAnimatorCount(0), m_uHashID(0), m_pxParent(0)
{
    m_xLocalPos.x = m_xLocalPos.y = m_xLocalPos.z = 0.0f;
    m_xWorldPos.x = m_xWorldPos.y = m_xWorldPos.z = 0.0f;
    unsigned int uColour = 0xFFFFFFFF;
    SetColour(uColour);
    for (int i = 0; i < 2; i++) {
        m_axDisplayConditions[i].m_eConditionCompare = ASURA_GUIMENU_CONDITION_NONE;
        m_axDisplayConditions[i].m_iDisplayConditionThreshold = 0;
    }
}

Asura_GUIMenu_Root::~Asura_GUIMenu_Root()
{
    unsigned int i;
    m_xName.Clear();
    if (m_ppxContainerParts) {
        for (i = 0; i < m_uContainerPartsCount; i++) {
            delete m_ppxContainerParts[i];
        }
        delete[] m_ppxContainerParts;
        m_ppxContainerParts = 0;
        m_uContainerPartsCount = 0;
        m_uMaxContainerPartsCount = 0;
    }
    if (m_ppxModifiers) {
        for (i = 0; i < m_uModifierCount; i++) {
            delete m_ppxModifiers[i];
            m_ppxModifiers[i] = 0;
        }
        delete[] m_ppxModifiers;
        m_ppxModifiers = 0;
        m_uMaxModifierCount = 0;
        m_uModifierCount = 0;
    }
    if (m_ppxAnimators) {
        for (i = 0; i < m_uAnimatorCount; i++) {
            delete m_ppxAnimators[i];
            m_ppxAnimators[i] = 0;
        }
        delete[] m_ppxAnimators;
        m_ppxAnimators = 0;
        m_uMaxAnimatorCount = 0;
        m_uAnimatorCount = 0;
    }
}

void Asura_GUIMenu_Root::Update(float fElapsedTime)
{
    unsigned int i;
    bool bShouldBeHiddenByConditionVar = !m_xDisplayConditions.IsConditionMet();
    if (bShouldBeHiddenByConditionVar != ((m_uFlags & ASURA_GUIMENU_ROOT_FLAG_HIDDEN_BY_CONDITION_VAR) != 0)) {
        SetHiddenByConditionVar(bShouldBeHiddenByConditionVar);
        ChangeFlag(ASURA_GUIMENU_ROOT_FLAG_HIDDEN, bShouldBeHiddenByConditionVar);
    }
    if (!bShouldBeHiddenByConditionVar && m_ppxContainerParts) {
        for (i = 0; i < m_uContainerPartsCount; i++) {
            m_ppxContainerParts[i]->Update(fElapsedTime);
        }
    }
}

inline void Asura_GUIMenu_Root::RemoveAllInternalDisplayConditions()
{
    m_axDisplayConditions[0].m_iDisplayConditionThreshold = 0;
    m_axDisplayConditions[0].m_eConditionCompare = 0;
    m_axDisplayConditions[1].m_iDisplayConditionThreshold = 0;
    m_axDisplayConditions[1].m_eConditionCompare = 0;
    m_uDisplayConditionCount = 0;
}

inline bool Asura_GUIMenu_Root::AddInternalDisplayCondition(const int iThreshold, const Asura_GUIMenu_Display_Condition eCompare)
{
    if (m_uDisplayConditionCount < 2) {
        m_axDisplayConditions[m_uDisplayConditionCount].m_iDisplayConditionThreshold = iThreshold;
        m_axDisplayConditions[m_uDisplayConditionCount].m_eConditionCompare = eCompare;
        m_uDisplayConditionCount++;
        return true;
    }
    return false;
}

void Asura_GUIMenu_Root::Copy(const Asura_GUIMenu_Root *pxSource)
{
    m_uFlags = pxSource->m_uFlags;
    SetColour(pxSource->GetColour());
    SetTranslucencyMode(pxSource->GetTranslucencyMode());
    m_xDisplayConditions.Copy(&pxSource->m_xDisplayConditions);
    RemoveAllInternalDisplayConditions();
    for (unsigned int i = 0; i < pxSource->m_uDisplayConditionCount; i++) {
        AddInternalDisplayCondition(pxSource->m_axDisplayConditions[i].m_iDisplayConditionThreshold,
                                    (Asura_GUIMenu_Display_Condition)pxSource->m_axDisplayConditions[i].m_eConditionCompare);
    }
}

Asura_Vector_3 Asura_GUIMenu_Root::GetLocalPos() const
{
    return m_xLocalPos;
}

void Asura_GUIMenu_Root::SetLocalPos(float fX, float fY, float fZ)
{
    Asura_Vector_3 xOldPos = m_xLocalPos;
    m_xLocalPos.x = fX;
    m_xLocalPos.y = fY;
    m_xLocalPos.z = fZ;
    CalculateWorldPos();
    RecurseCalcWorldPosOnChildren();
}

void Asura_GUIMenu_Root::SetLocalPos(Asura_Vector_3 &xPos)
{
    SetLocalPos(xPos.x, xPos.y, xPos.z);
}

void Asura_GUIMenu_Root::SetLocalPos(Asura_Vector_3 *pxPos)
{
    SetLocalPos(pxPos->x, pxPos->y, pxPos->z);
}

Asura_Vector_3 Asura_GUIMenu_Root::GetWorldPos() const
{
    return m_xWorldPos;
}

void Asura_GUIMenu_Root::GetWorldPos(float *pfX, float *pfY, float *pfZ) const
{
    if (pfX && pfY) {
        Asura_Vector_3 xPos = GetWorldPos();
        *pfX = xPos.x;
        *pfY = xPos.y;
        if (pfZ) {
            *pfZ = xPos.z;
        }
    }
}

void Asura_GUIMenu_Root::GetWorldPos(float &fX, float &fY, float &fZ) const
{
    Asura_Vector_3 xPos = GetWorldPos();
    fX = xPos.x;
    fY = xPos.y;
    fZ = xPos.z;
}

void Asura_GUIMenu_Root::SetWorldPos(float fX, float fY, float fZ)
{
    m_xWorldPos.x = fX;
    m_xWorldPos.y = fY;
    m_xWorldPos.z = fZ;
}

void Asura_GUIMenu_Root::SetWorldPos(Asura_Vector_3 &xPos)
{
    SetWorldPos(xPos.x, xPos.y, xPos.z);
}

void Asura_GUIMenu_Root::SetWorldPos(Asura_Vector_3 *pxPos)
{
    SetWorldPos(pxPos->x, pxPos->y, pxPos->z);
}

// World position w/o the animators' offsets: sum of the object's and its parents' local positions.
Asura_Vector_3 Asura_GUIMenu_Root::GetNonAnimatedWorldPos() const
{
    Asura_Vector_3 xPos(0.0f, 0.0f, 0.0f);
    const Asura_GUIMenu_Root *pxObject = this;
    while (pxObject) {
        xPos += pxObject->GetNonAnimatedLocalPos();
        pxObject = pxObject->m_pxParent;
    }
    return xPos;
}

void Asura_GUIMenu_Root::CalculateWorldPos()
{
    Asura_Vector_3 xWorldPos = GetLocalPos();
    if (m_pxParent) {
        m_pxParent->CalculateWorldPos();
        xWorldPos += m_pxParent->GetWorldPos();
    }
    SetWorldPos(xWorldPos);
}

void Asura_GUIMenu_Root::RecurseCalcWorldPosOnChildren()
{
    for (unsigned int i = 0; i < m_uContainerPartsCount; i++) {
        m_ppxContainerParts[i]->CalculateWorldPos();
        m_ppxContainerParts[i]->RecurseCalcWorldPosOnChildren();
    }
}

Asura_GUIMenu_Root *Asura_GUIMenu_Root::FindSelectableWidgetAtPos(const Asura_Vector_2 &xPos)
{
    for (unsigned int i = 0; i < m_uContainerPartsCount; i++) {
        Asura_GUIMenu_Root *pxWidget = m_ppxContainerParts[i]->FindSelectableWidgetAtPos(xPos);
        if (pxWidget) {
            return pxWidget;
        }
    }
    return 0;
}

bool Asura_GUIMenu_Root::ContainsPos(const Asura_Vector_2 &xPos) const
{
    for (unsigned int i = 0; i < m_uContainerPartsCount; i++) {
        if (m_ppxContainerParts[i]->ContainsPos(xPos)) {
            return true;
        }
    }
    return false;
}

const Asura_RGBA &Asura_GUIMenu_Root::GetColour() const
{
    return m_xColour;
}

void Asura_GUIMenu_Root::SetColour(const Asura_RGBA &xColour)
{
    m_xColour.Set(xColour.m_fR, xColour.m_fG, xColour.m_fB, xColour.m_fA);
}

void Asura_GUIMenu_Root::SetColour(const Asura_RGBA *pxColour)
{
    m_xColour.Set(pxColour->m_fR, pxColour->m_fG, pxColour->m_fB, pxColour->m_fA);
}

// A colour packed as 0xRRGGBBAA.
void Asura_GUIMenu_Root::SetColour(unsigned int uColour)
{
    m_xColour.m_fA = (int)(uColour & 0xFF) / 255.0f;
    m_xColour.m_fB = (int)((uColour >> 8) & 0xFF) / 255.0f;
    m_xColour.m_fG = (int)((uColour >> 16) & 0xFF) / 255.0f;
    m_xColour.m_fR = (int)((uColour >> 24) & 0xFF) / 255.0f;
}

void Asura_GUIMenu_Root::ChangeFlag(unsigned int uFlag, bool bSet)
{
    if (bSet) {
        m_uFlags |= uFlag;
    } else {
        m_uFlags &= 0xFFFFFFFF - uFlag;
    }
}

bool Asura_GUIMenu_Root::GetFlag(unsigned int uFlag) const
{
    return (m_uFlags & uFlag) != 0;
}

unsigned int Asura_GUIMenu_Root::GetFlags() const
{
    return m_uFlags;
}

// The object's menu page = its topmost parent.
Asura_GUIMenu_Menu_Page *Asura_GUIMenu_Root::FindOwnerMenu() const
{
    Asura_GUIMenu_Root *pxOwnerMenu = m_pxParent;
    if (pxOwnerMenu) {
        while (pxOwnerMenu->m_pxParent) {
            pxOwnerMenu = pxOwnerMenu->m_pxParent;
        }
    }
    if (pxOwnerMenu) {
        return static_cast<Asura_GUIMenu_Menu_Page *>(pxOwnerMenu);
    }
    return 0;
}

void Asura_GUIMenu_Root::SetName(const Asura_String &xName)
{
    m_xName = xName;
    m_uHashName = Asura_GetHashID(xName.Buffer);
}

void Asura_GUIMenu_Root::SetName(const char *szName)
{
    m_xName = szName;
    m_uHashName = Asura_GetHashID(szName);
}

// Hash ID = hash of the object's full path (parents' names and its own, separated by "/").
void Asura_GUIMenu_Root::GenerateHashID()
{
    Asura_GUIMenu_Root *pxParent = m_pxParent;
    Asura_String xActual("");
    Asura_String xTemp;
    while (pxParent) {
        xTemp = xActual;
        xActual = pxParent->m_xName;
        xActual += "/";
        xActual += xTemp;
        pxParent = pxParent->m_pxParent;
    }
    xActual += m_xName;
    unsigned int uHashID = Asura_GetHashID(xActual.GetString());
    if (m_pxParent && uHashID != m_uHashID) {
        m_pxParent->ChildIDChanged(m_uHashID, uHashID);
    }
    m_uHashID = uHashID;
}

void Asura_GUIMenu_Root::ForceGenerateAllSubIDs()
{
    unsigned int i;
    GenerateHashID();
    for (i = 0; i < m_uContainerPartsCount; i++) {
        m_ppxContainerParts[i]->ForceGenerateAllSubIDs();
    }
}

void Asura_GUIMenu_Root::OutputGUIMenuIDInfo(const Asura_String &xOutputFileName)
{
    unsigned int i;
    Asura_GUIMenu_Root *pxParent = m_pxParent;
    Asura_String xActual("");
    Asura_String xTemp;
    while (pxParent) {
        xTemp = xActual;
        xActual = pxParent->m_xName;
        xActual += "/";
        xActual += xTemp;
        pxParent = pxParent->m_pxParent;
    }
    xActual += m_xName;
    for (i = 0; i < m_uContainerPartsCount; i++) {
        m_ppxContainerParts[i]->OutputGUIMenuIDInfo(xOutputFileName);
    }
}

void Asura_GUIMenu_Root::TextInputEnded()
{
}

Asura_GUIMenu_Root *Asura_GUIMenu_Root::FindContainerObject(unsigned int uHashID)
{
    unsigned int i;
    Asura_GUIMenu_Root *pxObject = 0;
    for (i = 0; i < m_uContainerPartsCount; i++) {
        if (m_ppxContainerParts[i]->m_uHashID == uHashID) {
            pxObject = m_ppxContainerParts[i];
            break;
        }
        Asura_GUIMenu_Root *pxChildObject = m_ppxContainerParts[i]->FindContainerObject(uHashID);
        if (pxChildObject) {
            pxObject = pxChildObject;
            break;
        }
    }
    return pxObject;
}

bool Asura_GUIMenu_Root::AddToThisContainer(Asura_GUIMenu_Root *pxObject)
{
    bool bRet = false;
    CheckAndExpandContainerIfNecessary();
    if (m_uContainerPartsCount < m_uMaxContainerPartsCount) {
        m_ppxContainerParts[m_uContainerPartsCount++] = pxObject;
        pxObject->m_pxParent = this;
        CalculateWorldPos();
        RecurseCalcWorldPosOnChildren();
        bRet = true;
    }
    return bRet;
}

Asura_GUIMenu_Root *Asura_GUIMenu_Root::GetContainerItem(unsigned int uIndex) const
{
    Asura_GUIMenu_Root *pxItem = 0;
    if (uIndex < m_uContainerPartsCount) {
        pxItem = m_ppxContainerParts[uIndex];
    }
    return pxItem;
}

// Removes a child and closes the gap behind it.
bool Asura_GUIMenu_Root::RemoveFromThisContainer(Asura_GUIMenu_Root *pxChild)
{
    unsigned int i;
    bool bCopy = false;
    for (i = 0; i < m_uContainerPartsCount; i++) {
        if (m_ppxContainerParts[i] == pxChild) {
            m_ppxContainerParts[i] = 0;
            bCopy = true;
        } else if (bCopy == true) {
            m_ppxContainerParts[i - 1] = m_ppxContainerParts[i];
        }
    }
    if (bCopy == true) {
        m_uContainerPartsCount--;
    }
    return bCopy;
}

// Grown when full, so never reported full.
bool Asura_GUIMenu_Root::IsContainerFull()
{
    CheckAndExpandContainerIfNecessary();
    return false;
}

void Asura_GUIMenu_Root::CheckAndExpandContainerIfNecessary()
{
    if (m_uContainerPartsCount >= m_uMaxContainerPartsCount) {
        ExpandContainerArraySpace();
    }
}

bool Asura_GUIMenu_Root::IsContainerEmpty()
{
    return m_uContainerPartsCount == 0;
}

Asura_GUIMenu_Root *Asura_GUIMenu_Root::FindContainerItemByID(unsigned int uHashID)
{
    unsigned int i;
    Asura_GUIMenu_Root *pxItem;
    Asura_GUIMenu_Root *pxFoundItem = 0;
    for (i = 0; i < GetContainerCount(); i++) {
        pxItem = GetContainerItem(i);
        if (uHashID == pxItem->m_uHashID) {
            pxFoundItem = pxItem;
            break;
        }
        pxFoundItem = pxItem->FindContainerItemByID(uHashID);
        if (pxFoundItem) {
            break;
        }
    }
    return pxFoundItem;
}

Asura_GUIMenu_Root *Asura_GUIMenu_Root::FindContainerItemByLocalName(Asura_String &xItemName)
{
    unsigned int i;
    Asura_GUIMenu_Root *pxItem;
    Asura_GUIMenu_Root *pxFoundItem = 0;
    for (i = 0; i < GetContainerCount(); i++) {
        pxItem = GetContainerItem(i);
        if (!pxItem->m_xName.Compare(xItemName, true)) {
            pxFoundItem = pxItem;
            break;
        }
        pxFoundItem = pxItem->FindContainerItemByLocalName(xItemName);
        if (pxFoundItem) {
            break;
        }
    }
    return pxFoundItem;
}

// True if every display condition holds for the value.
bool Asura_GUIMenu_Root::IsDisplayConditionMet(int iValidate)
{
    unsigned int i;
    const Asura_GUIMenu_Display_Condition_Params *pxConditions = m_axDisplayConditions;
    bool bCondition = true;
    for (i = 0; i < m_uDisplayConditionCount; i++) {
        switch (pxConditions[i].m_eConditionCompare) {
        case ASURA_GUIMENU_CONDITION_EQUAL:
            bCondition = iValidate == pxConditions[i].m_iDisplayConditionThreshold;
            break;
        case ASURA_GUIMENU_CONDITION_GREATER:
            bCondition = iValidate > pxConditions[i].m_iDisplayConditionThreshold;
            break;
        case ASURA_GUIMENU_CONDITION_GREATER_EQUAL:
            bCondition = iValidate >= pxConditions[i].m_iDisplayConditionThreshold;
            break;
        case ASURA_GUIMENU_CONDITION_LESS:
            bCondition = iValidate < pxConditions[i].m_iDisplayConditionThreshold;
            break;
        case ASURA_GUIMENU_CONDITION_LESS_EQUAL:
            bCondition = iValidate <= pxConditions[i].m_iDisplayConditionThreshold;
            break;
        default:
            bCondition = true;
            break;
        }
        if (!bCondition) {
            return bCondition;
        }
    }
    return bCondition;
}

void Asura_GUIMenu_Root::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject, unsigned int)
{
    char acName[256];
    int iDisplayConditionThreshold;
    unsigned int uDisplayCondition;
    unsigned int uTransMode;
    unsigned int u;
    unsigned int uVersion = ReadVersionNumber(xStream);
    if (CheckVersionNumber(uVersion, ASURA_GUIMENU_CHUNK_TYPE_ROOT) == true) {
        xStream.ReadString(acName, 256);
        SetName(acName);
        xStream >> m_xColour.m_fR;
        xStream >> m_xColour.m_fG;
        xStream >> m_xColour.m_fB;
        xStream >> m_xColour.m_fA;
        xStream >> m_xLocalPos.x;
        xStream >> m_xLocalPos.y;
        xStream >> m_xLocalPos.z;
        xStream >> m_uHashID;
        xStream >> m_uFlags;
        if (uVersion <= 6 && (m_uFlags & ASURA_GUIMENU_ROOT_FLAG_OLD_STYLE)) {
            m_uFlags |= ASURA_GUIMENU_ROOT_FLAG_OLD_STYLE_CONVERTED;
        }
        if (uVersion == 0) {
            m_uDisplayConditionCount = 1;
            xStream >> m_axDisplayConditions[0].m_iDisplayConditionThreshold;
            xStream >> uDisplayCondition;
            m_axDisplayConditions[0].m_eConditionCompare = uDisplayCondition;
        } else {
            xStream >> m_uDisplayConditionCount;
            m_axDisplayConditions[0].m_iDisplayConditionThreshold = 0;
            m_axDisplayConditions[0].m_eConditionCompare = 0;
            m_axDisplayConditions[1].m_iDisplayConditionThreshold = 0;
            m_axDisplayConditions[1].m_eConditionCompare = 0;
            for (u = 0; u < m_uDisplayConditionCount; u++) {
                xStream >> iDisplayConditionThreshold;
                xStream >> uDisplayCondition;
                if (u < 2) {
                    m_axDisplayConditions[u].m_iDisplayConditionThreshold = iDisplayConditionThreshold;
                    m_axDisplayConditions[u].m_eConditionCompare = uDisplayCondition;
                }
            }
        }
        xStream >> uTransMode;
        m_eTranslucencyMode = (ASURA_TRANSLUCENCY_MODE)uTransMode;
        if (uVersion >= 2 && uVersion <= 8) {
            unsigned int uInheritanceFlags, uHashInheritanceID;
            xStream >> uInheritanceFlags;
            xStream >> uHashInheritanceID;
        }
        if (uVersion >= 3) {
            unsigned int uToolsFlags, uStyleChildEditableDataFlags;
            xStream >> uToolsFlags;
            xStream >> uStyleChildEditableDataFlags;
        }
        if (uVersion >= 4) {
            unsigned int uStyleUseLocalFlags, uStyleHashID;
            xStream >> uStyleUseLocalFlags;
            xStream >> uStyleHashID;
        }
        if (uVersion >= 5) {
            if (uVersion >= 10) {
                m_xDisplayConditions.ReadFromChunkStream(xStream);
            } else {
                m_xDisplayConditions.m_uNumConditionVars = 1;
                m_xDisplayConditions.m_pxConditionVars = new Asura_GUIMenu_ConditionVar[1];
                m_xDisplayConditions.m_pxConditionVars->ReadFromChunkStream(xStream);
                if (m_xDisplayConditions.m_pxConditionVars->m_xVar.IsBlank()) {
                    delete[] m_xDisplayConditions.m_pxConditionVars;
                    m_xDisplayConditions.m_pxConditionVars = 0;
                    m_xDisplayConditions.m_uNumConditionVars = 0;
                }
            }
        }
        if (uVersion >= 6) {
            unsigned int uModifierCount;
            xStream >> uModifierCount;
            if (uModifierCount) {
                AllocateModifierArraySpace(uModifierCount);
                for (u = 0; u < uModifierCount; u++) {
                    m_ppxModifiers[u] = new Asura_GUIMenu_Modifier;
                    m_ppxModifiers[u]->ReadFromChunkStream(xStream);
                }
                m_uModifierCount = uModifierCount;
            }
        }
        if (uVersion >= 8) {
            unsigned int uAnimatorCount;
            xStream >> uAnimatorCount;
            if (uAnimatorCount) {
                AllocateAnimatorArraySpace(uAnimatorCount);
                for (u = 0; u < uAnimatorCount; u++) {
                    m_ppxAnimators[u] = new Asura_GUIMenu_Animator;
                    m_ppxAnimators[u]->ReadFromChunkStream(xStream);
                }
                m_uAnimatorCount = uAnimatorCount;
            }
        }
    }
    if (pxParentObject) {
        pxParentObject->AddToThisContainer(this);
    }
}

unsigned int Asura_GUIMenu_Root::ReadVersionNumber(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    return uVersion;
}

unsigned int Asura_GUIMenu_Root::ReadLocalChunkHeader(Asura_Chunk_Stream &xStream, unsigned int &uType)
{
    unsigned int uChunkVersion;
    xStream >> uChunkVersion;
    xStream >> uType;
    if (!CheckVersionNumber(uChunkVersion, (Asura_GUIMenu_Object_Type)uType)) {
        uChunkVersion = 0xFFFFFFFF;
        uType = ASURA_GUIMENU_TYPEID_NONE;
    }
    return uChunkVersion;
}

// Newest chunk version this build reads, per object type.
bool Asura_GUIMenu_Root::CheckVersionNumber(unsigned int uVersion, Asura_GUIMenu_Object_Type eType)
{
    bool bRet = true;
    unsigned int uCurrentVersion = 0xFFFFFFFF;
    switch (eType) {
    case ASURA_GUIMENU_TYPEID_MENUPAGE:
        uCurrentVersion = 5;
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_IMAGE:
        uCurrentVersion = 0;
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_TEXT:
        uCurrentVersion = 7;
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_PATH:
        uCurrentVersion = 0;
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_ANIMATION:
        uCurrentVersion = 3;
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_STATUSTEXT:
        uCurrentVersion = 1;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_BUTTON:
        uCurrentVersion = 3;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX:
        uCurrentVersion = 2;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_SLIDER:
        uCurrentVersion = 2;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_TEXTBOX:
        uCurrentVersion = 4;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX:
        uCurrentVersion = 6;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_GROUP:
        uCurrentVersion = 0;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_ANIMATINGIMAGE:
        uCurrentVersion = 0;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR:
        uCurrentVersion = 0;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC:
        uCurrentVersion = 4;
        break;
    case ASURA_GUIMENU_CHUNK_TYPE_ROOT:
        uCurrentVersion = 11;
        break;
    case ASURA_GUIMENU_CHUNK_TYPE_ELEMENT_BASE:
        uCurrentVersion = 0;
        break;
    case ASURA_GUIMENU_CHUNK_TYPE_WIDGET_BASE:
        uCurrentVersion = 1;
        break;
    }
    if (uVersion > uCurrentVersion) {
        bRet = false;
    }
    return bRet;
}

bool Asura_GUIMenu_Root::ReadAllChildObjects(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent)
{
    unsigned int uContainerCount, u;
    xStream >> uContainerCount;
    AllocateContainerArraySpace(uContainerCount);
    for (u = 0; u < uContainerCount; u++) {
        ReadChildObject(xStream, pxParent);
    }
    return true;
}

bool Asura_GUIMenu_Root::ReadChildObject(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent)
{
    unsigned int uType = ASURA_GUIMENU_TYPEID_NONE;
    Asura_String xMenuName;
    Asura_GUIMenu_Root *pxObject = 0;
    unsigned int uVersion = ReadLocalChunkHeader(xStream, uType);
    switch (uType) {
    case ASURA_GUIMENU_TYPEID_MENUPAGE:
        pxObject = Asura_GUIMenu_CreateMenuPage();
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_IMAGE:
        pxObject = Asura_GUIMenu_CreateImageElement();
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_TEXT:
        pxObject = Asura_GUIMenu_CreateTextElement();
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_PATH:
        pxObject = Asura_GUIMenu_CreatePathElement();
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_ANIMATION:
        pxObject = Asura_GUIMenu_CreateAnimationElement();
        break;
    case ASURA_GUIMENU_TYPEID_ELEMENT_STATUSTEXT:
        pxObject = Asura_GUIMenu_CreateStatusTextElement();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_BUTTON:
        pxObject = Asura_GUIMenu_CreateButtonWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX:
        pxObject = Asura_GUIMenu_CreateCheckBoxWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_SLIDER:
        pxObject = Asura_GUIMenu_CreateSliderWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_TEXTBOX:
        pxObject = Asura_GUIMenu_CreateTextBoxWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX:
        pxObject = Asura_GUIMenu_CreateTextListBoxWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_GROUP:
        pxObject = Asura_GUIMenu_CreateGroupWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_ANIMATINGIMAGE:
        pxObject = Asura_GUIMenu_CreateAnimImageWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR:
        pxObject = Asura_GUIMenu_CreateProgressBarWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC:
        pxObject = Asura_GUIMenu_CreateNumericWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_LISTBOX:
        pxObject = Asura_GUIMenu_CreateListBoxWidget();
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_LISTBOXENTRY:
        pxObject = new Asura_GUIMenu_Widget_ListBoxEntry;
        break;
    case ASURA_GUIMENU_TYPEID_WIDGET_CAROUSEL:
        pxObject = Asura_GUIMenu_CreateCarouselWidget();
        break;
    }
    if (pxObject) {
        pxObject->ReadFromChunkStream(xStream, pxParent, uVersion);
    }
    return true;
}

bool Asura_GUIMenu_Root::IsActionEnabled(unsigned int uAction)
{
    return (m_uFlags & uAction) != 0;
}

unsigned int Asura_GUIMenu_Root::GetType() const
{
    return m_uType;
}

bool Asura_GUIMenu_Root::IsWidget() const
{
    bool bWidget = false;
    if (m_uType >= ASURA_GUIMENU_TYPEID_WIDGET_BEGIN && m_uType < ASURA_GUIMENU_TYPEID_WIDGET_BEGIN + 2000) {
        bWidget = true;
    }
    return bWidget;
}

ASURA_TRANSLUCENCY_MODE Asura_GUIMenu_Root::GetTranslucencyMode() const
{
    return m_eTranslucencyMode;
}

void Asura_GUIMenu_Root::SetTranslucencyMode(ASURA_TRANSLUCENCY_MODE eMode)
{
    m_eTranslucencyMode = eMode;
}

unsigned int Asura_GUIMenu_Root::GetModifierCount() const
{
    return m_uModifierCount;
}

Asura_GUIMenu_Modifier *Asura_GUIMenu_Root::GetModifier(unsigned int uIndex) const
{
    Asura_GUIMenu_Modifier *pxMod = 0;
    if (uIndex < m_uMaxModifierCount) {
        pxMod = m_ppxModifiers[uIndex];
    }
    return pxMod;
}

void Asura_GUIMenu_Root::CopyModifiers(const Asura_GUIMenu_Root &xSource)
{
    const unsigned int uModifierCount = xSource.GetModifierCount();
    AllocateModifierArraySpace(uModifierCount);
    for (unsigned int u = 0; u < uModifierCount; u++) {
        m_ppxModifiers[u] = new Asura_GUIMenu_Modifier;
        *m_ppxModifiers[u] = *xSource.GetModifier(u);
    }
    m_uModifierCount = uModifierCount;
}

Asura_GUIMenu_Animator *Asura_GUIMenu_Root::GetAnimator(unsigned int uIndex) const
{
    return m_ppxAnimators[uIndex];
}

float Asura_GUIMenu_Root::GetLongestAnimatorDuration(unsigned int uStateFlags) const
{
    float fLongestDuration = 0.0f;
    for (unsigned int u = 0; u < m_uAnimatorCount; u++) {
        if (!m_ppxAnimators[u]->IsLooping() && (uStateFlags & m_ppxAnimators[u]->GetStateFlags())) {
            fLongestDuration = Asura_Maths::Max(fLongestDuration, m_ppxAnimators[u]->GetDuration());
        }
    }
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        fLongestDuration = Asura_Maths::Max(fLongestDuration, m_ppxContainerParts[u]->GetLongestAnimatorDuration(uStateFlags));
    }
    return fLongestDuration;
}

void Asura_GUIMenu_Root::RecurseRestartAnimators()
{
    for (unsigned int u = 0; u < m_uAnimatorCount; u++) {
        m_ppxAnimators[u]->Reset();
    }
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        m_ppxContainerParts[u]->RecurseRestartAnimators();
    }
}

void Asura_GUIMenu_Root::CopyAnimators(const Asura_GUIMenu_Root &xSource)
{
    const unsigned int uAnimatorCount = xSource.GetAnimatorCount();
    AllocateAnimatorArraySpace(uAnimatorCount);
    for (unsigned int u = 0; u < uAnimatorCount; u++) {
        m_ppxAnimators[u] = new Asura_GUIMenu_Animator;
        *m_ppxAnimators[u] = *xSource.m_ppxAnimators[u];
    }
    m_uAnimatorCount = uAnimatorCount;
}
