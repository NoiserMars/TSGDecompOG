// GUI list box widget. Each entry is a copy of the entry template; its child elements (text, images, animations) are
// filled per entry by population console commands keyed by element ID. Up / down (auto-repeat) move the selection,
// scroll the display smoothly and broadcast the index (widget type 2010). The carousel is a list box that draws its
// entries around the selected one, wrapping when it loops.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_ListBox.h"
#include "Asura_GUIMenu_Widget_Carousel.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_GUIMenu_Element_Animation.h"
#include "Asura_GUIMenu_ConsoleCmd.h"
#include "Asura_GUIMenu_Input.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_StringUtil.h"
#include "Asura_String.h"
#include "Asura_Maths.h"
#include "Asura_Vector_3.h"
#include "Asura_RoundToInt.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Widget_ListBoxEntry *Asura_GUIMenu_Widget_ListBoxEntry::s_pxPopulationEntry;
const Asura_GUIMenu_Widget_ListBoxEntry *Asura_GUIMenu_Widget_ListBoxEntry::s_pxPopulationTemplate;
unsigned int Asura_GUIMenu_Widget_ListBoxEntry::s_uPopulationItem;

// Skips one space-separated token and the spaces after it.
static inline void SkipToken(const wchar_t *&pwszString)
{
    while (*pwszString && *pwszString != L' ')
        pwszString++;
    while (*pwszString && *pwszString == L' ')
        pwszString++;
}

// Reads an int token, moving past it when it was read.
static inline bool ReadIntToken(const wchar_t *&pwszString, int *piValue)
{
    if (pwszString && *pwszString && Asura_StringUtil::GetIntValue(pwszString, piValue, false)) {
        SkipToken(pwszString);
        return true;
    }
    return false;
}

// Reads a float token, moving past it when it was read.
static inline int ReadFloatToken(const wchar_t *&pwszString, float *pfValue)
{
    if (!pwszString || !*pwszString)
        return false;
    if (Asura_StringUtil::GetFloatValue(pwszString, pfValue)) {
        SkipToken(pwszString);
        return true;
    }
    return false;
}

inline Asura_GUIMenu_ConsoleCmd *Asura_GUIMenu_Widget_ListBox::AddPopulationFunction(unsigned int uHashID)
{
    return m_xPopulationFunctionTree.AddNode(uHashID);
}

Asura_GUIMenu_Widget_ListBoxEntry::Asura_GUIMenu_Widget_ListBoxEntry() : m_pxParentListBox(0)
{
    m_uType = 2011;
}

void Asura_GUIMenu_Widget_ListBoxEntry::CalculateWorldPos()
{
    Asura_Vector_3 xWorldPos = GetLocalPos();
    if (m_pxParentListBox)
        xWorldPos += m_pxParentListBox->GetWorldPos();
    SetWorldPos(xWorldPos);
}

inline bool Asura_GUIMenu_Widget_ListBoxEntry::IsEntryTemplate() const
{
    return m_pxParentListBox && &m_pxParentListBox->m_xEntryTemplate == this;
}

#pragma auto_inline off
Asura_GUIMenu_Element_Base *Asura_GUIMenu_Widget_ListBoxEntry::GetElementToPopulate(
    Asura_GUIMenu_Element_Base *pxTemplateElement)
{
    Asura_GUIMenu_Element_Base *pxCurrentElement = (Asura_GUIMenu_Element_Base *)GetContainerItem(s_uPopulationItem);
    if (!pxCurrentElement || pxCurrentElement->GetType() != pxTemplateElement->GetType()) {
        if (pxCurrentElement) {
            RemoveFromThisContainer(pxCurrentElement);
            delete pxCurrentElement;
        }
        Asura_Bounding_Rectangle xDummy;
        xDummy.MinX = 0.0f;
        xDummy.MaxX = 0.0f;
        xDummy.MinY = 0.0f;
        xDummy.MaxY = 0.0f;
        pxCurrentElement = (Asura_GUIMenu_Element_Base *)Asura_GUIMenu_System::Create(pxTemplateElement->GetType(), xDummy);
        pxCurrentElement->Copy(pxTemplateElement);
        pxCurrentElement->CopyModifiers(*pxTemplateElement);
        pxCurrentElement->CopyAnimators(*pxTemplateElement);
        AddToThisContainer(pxCurrentElement);
    }
    Asura_Vector_3 xLocalPos = pxTemplateElement->GetLocalPos();
    pxCurrentElement->SetLocalPos(xLocalPos);
    return pxCurrentElement;
}

void Asura_GUIMenu_Widget_ListBoxEntry::AddAnimElement(const wchar_t *pwszAnimString)
{
    Asura_GUIMenu_Element_Base *pxTemplateElement =
        (Asura_GUIMenu_Element_Base *)s_pxPopulationTemplate->GetContainerItem(s_uPopulationItem);
    if (pxTemplateElement) {
        Asura_GUIMenu_Element_Animation *pxAnimElement = (Asura_GUIMenu_Element_Animation *)GetElementToPopulate(pxTemplateElement);
        if (pxAnimElement) {
            unsigned int uSkinID = 0;
            int iAnimID = 0;
            int iAnimFlags = 0;
            ReadIntToken(pwszAnimString, (int *)&uSkinID);
            ReadIntToken(pwszAnimString, &iAnimID);
            ReadIntToken(pwszAnimString, &iAnimFlags);
            pxAnimElement->SetSkin(uSkinID);
            pxAnimElement->SetAnim(iAnimID, iAnimFlags);
        }
    }
}

void Asura_GUIMenu_Widget_ListBoxEntry::AddImageElement(const wchar_t *pwszImageString)
{
    Asura_GUIMenu_Element_Base *pxTemplateElement =
        (Asura_GUIMenu_Element_Base *)s_pxPopulationTemplate->GetContainerItem(s_uPopulationItem);
    if (pxTemplateElement) {
        Asura_GUIMenu_Element_Image *pxImageElement = (Asura_GUIMenu_Element_Image *)GetElementToPopulate(pxTemplateElement);
        if (pxImageElement) {
            unsigned int uTexture = 0xffffffff;
            Asura_GUIMenu_UV xUV0;
            Asura_GUIMenu_UV xUV1;
            ReadIntToken(pwszImageString, (int *)&uTexture);
            ReadFloatToken(pwszImageString, &xUV0.u);
            ReadFloatToken(pwszImageString, &xUV0.v);
            ReadFloatToken(pwszImageString, &xUV1.u);
            ReadFloatToken(pwszImageString, &xUV1.v);
            pxImageElement->SetTexture((int)uTexture);
            pxImageElement->SetUV(0, xUV0);
            pxImageElement->SetUV(1, xUV1);

            Asura_Vector_3 xPos = GetLocalPos();
            Asura_GUIMenu_Dims xRenderDims;
            bool bHasRenderCoords = ReadFloatToken(pwszImageString, &xPos.x);
            bHasRenderCoords |= ReadFloatToken(pwszImageString, &xPos.y);
            bHasRenderCoords |= ReadFloatToken(pwszImageString, &xRenderDims.width);
            bHasRenderCoords |= ReadFloatToken(pwszImageString, &xRenderDims.height);
            if (bHasRenderCoords) {
                Asura_Vector_3 xOldPos = pxImageElement->GetLocalPos();
                pxImageElement->SetLocalPos(xPos);
                pxImageElement->SetDims(xRenderDims);
            }
        }
    }
}

#pragma auto_inline reset

inline Asura_GUIMenu_ConsoleCmd *Asura_GUIMenu_Widget_ListBoxEntry::GetPopulationFunctionForItem(
    unsigned int uHashID) const
{
    if (!m_pxParentListBox)
        return 0;
    return m_pxParentListBox->GetPopulationFunctionForItem(uHashID);
}

inline bool Asura_GUIMenu_Widget_ListBoxEntry::ShouldUsePopulationFunction(
    const Asura_GUIMenu_ConsoleCmd *pxPopulationFunction) const
{
    if (pxPopulationFunction == 0)
        return false;
    else
        return pxPopulationFunction->m_xConsoleCmdName.LengthInCharacters != 0;
}

inline void Asura_GUIMenu_Widget_ListBoxEntry::AddTextElement(const wchar_t *pwszTextString)
{
    Asura_GUIMenu_Element_Base *pxTemplateElement =
        (Asura_GUIMenu_Element_Base *)s_pxPopulationTemplate->GetContainerItem(s_uPopulationItem);
    if (pxTemplateElement) {
        Asura_GUIMenu_Element_Text *pxText = (Asura_GUIMenu_Element_Text *)GetElementToPopulate(pxTemplateElement);
        if (pxText)
            pxText->SetText(pwszTextString);
    }
}

// Read one texture coordinate of an image element.
static inline float GetImageU(const Asura_GUIMenu_Element_Image *pxImage, unsigned int uIndex)
{
    return pxImage->GetUV(uIndex).u;
}

static inline float GetImageV(const Asura_GUIMenu_Element_Image *pxImage, unsigned int uIndex)
{
    return pxImage->GetUV(uIndex).v;
}

// Writes an image element's texture and UVs as a population string.
static inline void FormatImageElement(wchar_t *pwszBuffer, const Asura_GUIMenu_Element_Image *pxImage)
{
    float fU0;
    float fV0;
    float fU1;
    float fV1;
    fV1 = GetImageV(pxImage, 1);
    fU1 = GetImageU(pxImage, 1);
    fV0 = GetImageV(pxImage, 0);
    fU0 = GetImageU(pxImage, 0);
    Asura_PrintfToBfr(pwszBuffer, L"%d %f %f %f %f", 128, true, pxImage->GetTexture(), fU0, fV0, fU1, fV1);
}

inline void Asura_GUIMenu_Widget_ListBoxEntry::AddTextElementCallback(const wchar_t *pwszPopulationData)
{
    s_pxPopulationEntry->AddTextElement(pwszPopulationData);
}

inline void Asura_GUIMenu_Widget_ListBoxEntry::AddAnimElementCallback(const wchar_t *pwszPopulationData)
{
    s_pxPopulationEntry->AddAnimElement(pwszPopulationData);
}

inline void Asura_GUIMenu_Widget_ListBoxEntry::AddImageElementCallback(const wchar_t *pwszPopulationData)
{
    s_pxPopulationEntry->AddImageElement(pwszPopulationData);
}

bool Asura_GUIMenu_Widget_ListBoxEntry::PopulateElements(unsigned int uEntry,
                                                         const Asura_GUIMenu_Widget_ListBoxEntry &xTemplate)
{
    char acEntry[12];
    Asura_PrintfToBfr(acEntry, "%u", 12, true, uEntry);
    s_pxPopulationEntry = this;
    bool bValidEntry = true;
    s_pxPopulationTemplate = &xTemplate;
    unsigned int uNumItems = xTemplate.GetContainerCount();
    s_uPopulationItem = 0;
    while (s_uPopulationItem < uNumItems) {
        Asura_GUIMenu_Element_Base *pxTemplateElement = (Asura_GUIMenu_Element_Base *)xTemplate.GetContainerItem(s_uPopulationItem);
        const Asura_GUIMenu_ConsoleCmd *pxPopulationFunction = xTemplate.GetPopulationFunctionForItem(pxTemplateElement->m_uHashID);
        switch (pxTemplateElement->GetType()) {
        case 1002:
            if (ShouldUsePopulationFunction(pxPopulationFunction)) {
                bValidEntry &= pxPopulationFunction->Execute(acEntry, AddTextElementCallback);
            } else {
                Asura_GUIMenu_Element_Text *pxTextTemplate = (Asura_GUIMenu_Element_Text *)pxTemplateElement;
                if (pxTextTemplate->GetText())
                    AddTextElement(pxTextTemplate->GetText());
                else
                    AddTextElement(pxTextTemplate->GetTextUsingTextID());
            }
            break;
        case 1004:
            if (ShouldUsePopulationFunction(pxPopulationFunction)) {
                bValidEntry &= pxPopulationFunction->Execute(acEntry, AddAnimElementCallback);
            } else {
                Asura_GUIMenu_Element_Animation *pxAnimTemplate = (Asura_GUIMenu_Element_Animation *)pxTemplateElement;
                wchar_t awcAnim[64];
                Asura_PrintfToBfr(awcAnim, L"%d %d %d", 64, true, pxAnimTemplate->GetSkinID(), pxAnimTemplate->GetAnimID(),
                                  pxAnimTemplate->GetAnimFlags());
                AddAnimElement(awcAnim);
            }
            break;
        case 1001:
            if (ShouldUsePopulationFunction(pxPopulationFunction)) {
                bValidEntry &= pxPopulationFunction->Execute(acEntry, AddImageElementCallback);
            } else {
                Asura_GUIMenu_Element_Image *pxImageTemplate = (Asura_GUIMenu_Element_Image *)pxTemplateElement;
                wchar_t awcImage[128];
                FormatImageElement(awcImage, pxImageTemplate);
                AddImageElement(awcImage);
            }
            break;
        }
        if (!bValidEntry)
            break;
        s_uPopulationItem++;
    }
    s_pxPopulationEntry = 0;
    s_pxPopulationTemplate = 0;
    s_uPopulationItem = 0;
    return bValidEntry;
}

bool Asura_GUIMenu_Widget_ListBoxEntry::AddToThisContainer(Asura_GUIMenu_Root *pxObject)
{
    if (!Asura_GUIMenu_Root::AddToThisContainer(pxObject))
        return false;
    if (IsEntryTemplate()) {
        pxObject->GenerateHashID();
        m_pxParentListBox->AddPopulationFunction(pxObject->GetID());
    }
    return true;
}

bool Asura_GUIMenu_Widget_ListBoxEntry::RemoveFromThisContainer(Asura_GUIMenu_Root *pxObject)
{
    if (!Asura_GUIMenu_Root::RemoveFromThisContainer(pxObject))
        return false;
    if (IsEntryTemplate())
        m_pxParentListBox->RemovePopulationFunction(pxObject->GetID());
    return true;
}

void Asura_GUIMenu_Widget_ListBoxEntry::ChildIDChanged(unsigned int uOldID, unsigned int uNewID)
{
    if (IsEntryTemplate())
        m_pxParentListBox->RemapPopulationFunction(uOldID, uNewID);
}

void Asura_GUIMenu_Widget_ListBoxEntry::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                            unsigned int uVersion)
{
    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParent, 0xffffffff);
    ReadAllChildObjects(xStream, this);
}

Asura_GUIMenu_Widget_ListBox::Asura_GUIMenu_Widget_ListBox()
    : m_fElapsedTime(0.0f), m_uButtonRepeatPhase(0), m_fCurrentRepeatDelay(0.0f), m_fInitialRepeatDelay(0.5f),
      m_fSecondaryRepeatDelay(0.2f), m_pxEntries(0), m_uEntryCount(0), m_uSelectedIndex(0),
      m_fDisplayListOffsetY(0.0f), m_fDisplayTargetOffsetY(0.0f), m_fMoveDir(0.0f), m_uMaxAllowedEntries(0),
      m_uMaxDisplayedEntries(1), m_fEntryGapY(0.0f), m_bDirtyRect(false), m_bLoopSelection(false)
{
    m_uType = 2010;
    m_xEntryTemplate.SetParentListBox(this);
    m_xDims.height = 0.0f;
    m_xDims.width = 0.0f;
}

inline void Asura_GUIMenu_Widget_ListBox::DeallocateEntryList()
{
    if (m_pxEntries) {
        m_uEntryCount = 0;
        delete[] m_pxEntries;
        m_pxEntries = 0;
    }
}

Asura_GUIMenu_Widget_ListBox::~Asura_GUIMenu_Widget_ListBox()
{
    DeallocateEntryList();
}

inline void Asura_GUIMenu_Widget_ListBox::RemovePopulationFunction(unsigned int uHashID)
{
    m_xPopulationFunctionTree.DeleteNodeByHash(uHashID);
}

void Asura_GUIMenu_Widget_ListBox::Render(unsigned int uState)
{
    if (!(m_uFlags & 0x100)) {
        Asura_GUIMenu_Widget_Base::Render(uState);
        unsigned int uFirst = (int)m_fDisplayTargetOffsetY;
        unsigned int uLast = m_uEntryCount;
        if (uFirst + m_uMaxDisplayedEntries < uLast)
            uLast = uFirst + m_uMaxDisplayedEntries;
        Asura_Vector_3 xRenderPos = Asura_Maths::ZeroVector3;
        for (unsigned int u = uFirst; u < uLast; u++) {
            m_pxEntries[u].m_uCurrentState = u == m_uSelectedIndex ? ASURA_GUIMENU_WIDGET_STATE_HILIGHTED
                                                                    : ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
            m_pxEntries[u].SetLocalPos(xRenderPos);
            m_pxEntries[u].Render(uState);
            xRenderPos.y += GetEntryOffset();
        }
    }
}

inline void Asura_GUIMenu_Widget_ListBox::AllocateEntryList(unsigned int uNewListSize)
{
    Asura_GUIMenu_Widget_ListBoxEntry *pxEntries = new Asura_GUIMenu_Widget_ListBoxEntry[uNewListSize];
    Asura_Bounding_Rectangle xRect(0.0f, 0.0f, 0.0f, 0.0f);
    for (unsigned int u = 0; u < uNewListSize; u++) {
        Asura_GUIMenu_System::InitTypeInstance(2011, &pxEntries[u], xRect);
        pxEntries[u].SetParentListBox(this);
        pxEntries[u].CopyModifiers(m_xEntryTemplate);
        pxEntries[u].CopyAnimators(m_xEntryTemplate);
    }
    DeallocateEntryList();
    m_pxEntries = pxEntries;
}

inline void Asura_GUIMenu_Widget_ListBox::FocusOnSelected()
{
    unsigned int uMaxDisplayedEntries = m_uMaxDisplayedEntries;
    if (m_uEntryCount) {
        m_bDirtyRect = true;
        m_fDisplayListOffsetY = (float)m_uSelectedIndex;
        if (m_uSelectedIndex > m_uEntryCount - uMaxDisplayedEntries)
            m_fDisplayListOffsetY = (float)(m_uEntryCount - uMaxDisplayedEntries);
        if (m_uSelectedIndex < uMaxDisplayedEntries)
            m_fDisplayListOffsetY = 0.0f;
        m_fDisplayTargetOffsetY = m_fDisplayListOffsetY;
    }
}

void Asura_GUIMenu_Widget_ListBox::Update(float fElapsedTime)
{
    m_fElapsedTime = fElapsedTime;
    Asura_GUIMenu_Widget_Base::Update(fElapsedTime);

    if (!m_pxEntries)
        AllocateEntryList(m_uMaxAllowedEntries);

    m_uEntryCount = 0;
    for (unsigned int u = 0; u < m_uMaxAllowedEntries; u++) {
        if (!m_pxEntries[u].PopulateElements(u, m_xEntryTemplate))
            break;
        m_pxEntries[u].Update(fElapsedTime);
        m_uEntryCount++;
    }

    if (m_uSelectedIndex >= m_uEntryCount)
        m_uSelectedIndex = m_uEntryCount - 1;
    FocusOnSelected();

    if (m_uCurrentState != ASURA_GUIMENU_WIDGET_STATE_DISABLED) {
        if (m_fMoveDir > 0.0f) {
            m_bDirtyRect = true;
            m_fDisplayTargetOffsetY += 7.0f * fElapsedTime;
            if (m_fDisplayTargetOffsetY > m_fDisplayListOffsetY) {
                m_fDisplayTargetOffsetY = m_fDisplayListOffsetY;
                m_fMoveDir = 0.0f;
            }
        } else if (m_fMoveDir < 0.0f) {
            m_bDirtyRect = true;
            m_fDisplayTargetOffsetY -= 7.0f * fElapsedTime;
            if (m_fDisplayTargetOffsetY < m_fDisplayListOffsetY) {
                m_fDisplayTargetOffsetY = m_fDisplayListOffsetY;
                m_fMoveDir = 0.0f;
            }
        }
    }
}

inline void Asura_GUIMenu_Widget_ListBox::SetMaxAllowedEntries(unsigned int uMaxAllowedEntries)
{
    if (m_pxEntries && uMaxAllowedEntries != m_uMaxAllowedEntries)
        AllocateEntryList(uMaxAllowedEntries);
    m_uMaxAllowedEntries = uMaxAllowedEntries;
    m_bDirtyRect = true;
}

inline void Asura_GUIMenu_Widget_ListBox::SetMaxDisplayedEntries(unsigned int uMaxDisplayedEntries)
{
    Asura_GUIMenu_Dims xDims = GetDims();
    m_uMaxDisplayedEntries = uMaxDisplayedEntries;
    m_fEntryGapY = xDims.height / (float)m_uMaxDisplayedEntries;
}

void Asura_GUIMenu_Widget_ListBox::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Widget_Base::Copy(pxSource);
    const Asura_GUIMenu_Widget_ListBox *pxSourceListBox = (const Asura_GUIMenu_Widget_ListBox *)pxSource;
    Asura_GUIMenu_Dims xDims = pxSourceListBox->GetDims();
    m_xDims.width = xDims.width;
    m_xDims.height = xDims.height;
    SetMaxDisplayedEntries(pxSourceListBox->m_uMaxDisplayedEntries);
    SetMaxAllowedEntries(pxSourceListBox->m_uMaxAllowedEntries);
    m_xCommandManager.Copy(&pxSourceListBox->m_xCommandManager);
    m_xEntryTemplate.Copy(&pxSourceListBox->m_xEntryTemplate);
}

void Asura_GUIMenu_Widget_ListBox::SetName(const Asura_String &xName)
{
    Asura_GUIMenu_Root::SetName(xName);
    Asura_String xEntryName(xName.Buffer);
    xEntryName += "_Entry";
    m_xEntryTemplate.SetName(xEntryName);
}

void Asura_GUIMenu_Widget_ListBox::SetName(const char *szName)
{
    Asura_GUIMenu_Root::SetName(szName);
    char acTemplateName[128];
    Asura_PrintfToBfr(acTemplateName, "%s_Entry", 128, true, szName);
    m_xEntryTemplate.SetName(acTemplateName);
}

bool Asura_GUIMenu_Widget_ListBox::HandleInputAutoRepeat(bool bButtonDown)
{
    bool bRetVal = bButtonDown;
    if (bButtonDown == true) {
        switch (m_uButtonRepeatPhase) {
        case 1:
            m_fCurrentRepeatDelay -= m_fElapsedTime;
            if (m_fCurrentRepeatDelay < 0.0f) {
                m_uButtonRepeatPhase++;
                m_fCurrentRepeatDelay += m_fSecondaryRepeatDelay;
            } else {
                bRetVal = false;
            }
            break;
        case 2:
            m_fCurrentRepeatDelay -= m_fElapsedTime;
            if (m_fCurrentRepeatDelay < 0.0f)
                m_fCurrentRepeatDelay += m_fSecondaryRepeatDelay;
            else
                bRetVal = false;
            break;
        default:
            m_uButtonRepeatPhase++;
            m_fCurrentRepeatDelay = m_fInitialRepeatDelay;
            break;
        }
    } else {
        m_uButtonRepeatPhase = 0;
        m_fCurrentRepeatDelay = 0.0f;
    }
    return bRetVal;
}

unsigned int Asura_GUIMenu_Widget_ListBox::ProcessInputActivity(const Asura_GUIMenu_Input &xInput)
{
    unsigned int uMaxAllowedEntries = m_uMaxAllowedEntries;
    unsigned int uMaxDisplayedEntries = m_uMaxDisplayedEntries;
    unsigned int uButtonsTrapped = 0;
    unsigned int uButtonPresses = xInput.m_uButtonPresses;
    bool bUpPressed = (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_UP_HELD)) != 0;
    bool bDownPressed = (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_DOWN_HELD)) != 0;

    if (bUpPressed)
        uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_UP_HELD);
    if (bDownPressed)
        uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_DOWN_HELD);

    if (!HandleInputAutoRepeat(bUpPressed | bDownPressed)) {
        bUpPressed = false;
        bDownPressed = false;
    }

    if (bUpPressed) {
        if (m_uSelectedIndex || m_bLoopSelection) {
            if (!m_uSelectedIndex) {
                m_uSelectedIndex = m_uEntryCount - 1;
                FocusOnSelected();
            } else {
                m_uSelectedIndex--;
                if (m_uSelectedIndex < (unsigned int)RoundToInt(m_fDisplayListOffsetY)) {
                    m_bDirtyRect = true;
                    m_fDisplayListOffsetY -= 1.0f;
                    m_fMoveDir = -1.0f;
                    if (m_fDisplayListOffsetY < 0.0f) {
                        m_fDisplayListOffsetY = 0.0f;
                        m_fMoveDir = 0.0f;
                    }
                }
            }
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_NAVIGATE);
            if (GetFlag(0x80) == true)
                Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE, 2010,
                                                       m_uSelectedIndex);
        } else {
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
        }
    } else if (bDownPressed) {
        if (m_uSelectedIndex < m_uEntryCount - 1 || m_bLoopSelection) {
            if (m_uSelectedIndex == m_uEntryCount - 1) {
                m_uSelectedIndex = 0;
                FocusOnSelected();
            } else {
                m_uSelectedIndex++;
                if (m_uSelectedIndex >= m_uMaxDisplayedEntries + RoundToInt(m_fDisplayListOffsetY)) {
                    m_bDirtyRect = true;
                    m_fDisplayListOffsetY += 1.0f;
                    m_fMoveDir = 1.0f;
                    if (m_fDisplayListOffsetY > (float)(uMaxAllowedEntries - uMaxDisplayedEntries)) {
                        m_fDisplayTargetOffsetY = (float)(uMaxAllowedEntries - uMaxDisplayedEntries);
                        m_fMoveDir = 0.0f;
                    }
                }
            }
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_NAVIGATE);
            if (GetFlag(0x80) == true)
                Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE, 2010,
                                                       m_uSelectedIndex);
        } else {
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
        }
    } else {
        uButtonsTrapped |= Asura_GUIMenu_Widget_Base::ProcessInputActivity(xInput);
    }

    return uButtonsTrapped;
}

bool Asura_GUIMenu_Widget_ListBox::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_Base::OnInit(pxMessage);
    Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_REQUEST, 2010, 0);
    return true;
}

bool Asura_GUIMenu_Widget_ListBox::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (GetFlag(0x40) == true)
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE, 2010,
                                               m_uSelectedIndex);
    return true;
}

inline void Asura_GUIMenu_Widget_ListBox::ClearAllEntries()
{
    m_uEntryCount = 0;
}

bool Asura_GUIMenu_Widget_ListBox::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (pxMessage->uFromID != m_uHashID && pxMessage->WidgetType == 2010) {
        switch (pxMessage->uActionType >> 16) {
        case 1:
            ClearAllEntries();
            break;
        case 2:
            Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE, 2010,
                                                   m_uSelectedIndex);
            break;
        case 3:
            if (pxMessage->uData < m_uEntryCount) {
                m_uSelectedIndex = pxMessage->uData;
                FocusOnSelected();
            }
            break;
        }
    }
    return true;
}

bool Asura_GUIMenu_Widget_ListBox::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (pxMessage->uFromID != m_uHashID)
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE, 2010,
                                               m_uSelectedIndex);
    return true;
}

bool Asura_GUIMenu_Widget_ListBox::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (GetFlag(0x80) == true && pxMessage->uData == (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)) {
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE, 2010,
                                               m_uSelectedIndex);
        Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_NAVIGATE);
    }
    m_xCommandManager.Execute(pxMessage->uData, m_uSelectedIndex, true);
    return true;
}

bool Asura_GUIMenu_Widget_ListBox::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_ON;
    return true;
}

bool Asura_GUIMenu_Widget_ListBox::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF;
    return true;
}

bool Asura_GUIMenu_Widget_ListBox::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_State eNewState;
    if (pxMessage->uData) {
        if (m_bCursorOver)
            eNewState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        else
            eNewState = ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
    } else {
        eNewState = ASURA_GUIMENU_WIDGET_STATE_DISABLED;
    }
    m_uCurrentState = eNewState;
    return true;
}

void Asura_GUIMenu_Widget_ListBox::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                                       unsigned int uChunkVersion)
{
    float fWidth, fHeight;
    unsigned int uMaxAllowed, uMaxDisplayed;

    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParentObject, 0xffffffff);
    ReadAllChildObjects(xStream, this);

    xStream >> fWidth;
    xStream >> fHeight;
    xStream >> uMaxAllowed;
    xStream >> uMaxDisplayed;
    m_xCommandManager.ReadFromChunkStream(xStream);

    unsigned int uTemplateType = 0;
    unsigned int uTemplateVersion = m_xEntryTemplate.ReadLocalChunkHeader(xStream, uTemplateType);
    m_xEntryTemplate.ReadFromChunkStream(xStream, 0, uTemplateVersion);

    if (uChunkVersion >= 1) {
        for (unsigned int u = 0; u < m_xEntryTemplate.GetContainerCount(); u++) {
            unsigned int uHash = m_xEntryTemplate.GetContainerItem(u)->m_uHashID;
            if (uChunkVersion >= 2)
                xStream >> uHash;
            Asura_GUIMenu_ConsoleCmd *pxPopulationFunction = m_xPopulationFunctionTree.GetDataByHash(uHash, true);
            if (pxPopulationFunction)
                pxPopulationFunction->ReadFromChunkStream(xStream);
        }
    }

    xStream >> m_fInitialRepeatDelay;
    xStream >> m_fSecondaryRepeatDelay;
    if (uChunkVersion >= 3)
        xStream >> m_bLoopSelection;

    SetDims(fWidth, fHeight);
    SetMaxDisplayedEntries(uMaxDisplayed);
    SetMaxAllowedEntries(uMaxAllowed);
}

inline Asura_GUIMenu_ConsoleCmd *Asura_GUIMenu_Widget_ListBox::GetPopulationFunctionForItem(unsigned int uHashID)
{
    return m_xPopulationFunctionTree.GetDataByHash(uHashID, true);
}

inline void Asura_GUIMenu_Widget_ListBox::RemapPopulationFunction(unsigned int uOldHashID, unsigned int uNewHashID)
{
    if (m_xPopulationFunctionTree.m_bTraversalInProgress)
        return;
    if (m_xPopulationFunctionTree.GetDataByHash(uNewHashID, true))
        return;
    Asura_TemplateHashTree_Node<Asura_GUIMenu_ConsoleCmd> *pxNode = m_xPopulationFunctionTree.UnlinkNodeByHash(uOldHashID);
    if (!pxNode)
        return;
    pxNode->m_uHash = uNewHashID;
    Asura_TemplateHashTree_Node<Asura_GUIMenu_ConsoleCmd> **ppxNode = &m_xPopulationFunctionTree.m_pxFirstRoot;
    while (*ppxNode)
        ppxNode = uNewHashID > (*ppxNode)->m_uHash ? &(*ppxNode)->m_pxHigher : &(*ppxNode)->m_pxLower;
    *ppxNode = pxNode;
    m_xPopulationFunctionTree.m_iNumberOfNodes++;
}

Asura_GUIMenu_Widget_Carousel::Asura_GUIMenu_Widget_Carousel()
{
    m_uType = 2012;
}

void Asura_GUIMenu_Widget_Carousel::Render(unsigned int uState)
{
    if (!(m_uFlags & 0x100) && m_uEntryCount) {
        Asura_GUIMenu_Widget_Base::Render(uState);
        Asura_Vector_3 xRenderPos = Asura_Maths::ZeroVector3;
        if (!m_bLoopSelection && m_uMaxDisplayedEntries > 1 && m_uMaxAllowedEntries > 1) {
            if (m_uSelectedIndex < 1) {
                m_uSelectedIndex = 1;
            } else {
                unsigned int uLastSelectable = m_uMaxAllowedEntries - (m_uMaxDisplayedEntries - 1);
                if (m_uSelectedIndex > uLastSelectable) {
                    m_uSelectedIndex = uLastSelectable;
                    if (m_uSelectedIndex < 1)
                        m_uSelectedIndex = 1;
                }
            }
        }
        for (unsigned int u = 0; u < m_uMaxDisplayedEntries; u++) {
            int iEntry = m_uSelectedIndex + u - 1;
            if (iEntry < 0) {
                if (m_bLoopSelection) {
                    iEntry += m_uEntryCount;
                } else {
                    xRenderPos.y += GetEntryOffset();
                    continue;
                }
            } else if (iEntry >= (int)m_uEntryCount) {
                if (m_bLoopSelection) {
                    iEntry -= m_uEntryCount;
                } else {
                    xRenderPos.y += GetEntryOffset();
                    continue;
                }
            }
            m_pxEntries[iEntry].m_uCurrentState = iEntry == (int)m_uSelectedIndex ? ASURA_GUIMENU_WIDGET_STATE_HILIGHTED
                                                                                  : ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
            m_pxEntries[iEntry].SetLocalPos(xRenderPos);
            m_pxEntries[iEntry].Render(uState);
            xRenderPos.y += GetEntryOffset();
        }
    }
}
