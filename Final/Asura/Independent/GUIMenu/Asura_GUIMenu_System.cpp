// Menu system: the menu page list (up to 160) with active / data flags, the focused page, pages fading out, unique
// object names, the widget search cache, controller input, and the console commands that open and change pages.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_StringBuffer.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_String.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Animator.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_GUIMenu_Input.h"
#include "Asura_GUIMenu_Element_Base.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_GUIMenu_Element_Path.h"
#include "Asura_GUIMenu_Element_Animation.h"
#include "Asura_GUIMenu_Element_StatusText.h"
#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_Widget_Button.h"
#include "Asura_GUIMenu_Widget_CheckBox.h"
#include "Asura_GUIMenu_Widget_Slider.h"
#include "Asura_GUIMenu_Widget_TextBox.h"
#include "Asura_GUIMenu_Widget_TextListBox.h"
#include "Asura_GUIMenu_Widget_Group.h"
#include "Asura_GUIMenu_Widget_AnimatingImage.h"
#include "Asura_GUIMenu_Widget_ProgressBar.h"
#include "Asura_GUIMenu_Widget_Numeric.h"
#include "Asura_GUIMenu_Widget_ListBox.h"
#include "Asura_GUIMenu_Widget_Carousel.h"
#include "Asura_ControlManager.h"
#include "Asura_ControlMap.h"
#include "Asura_LocalisedText.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_Render.h"
#include "Asura_Timers.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Hash.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_Guid.h"

extern "C" void *memcpy(void *pvDest, const void *pvSource, unsigned long uSize);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Menu_Page *Asura_GUIMenu_System::s_apxMenuPages[160];
unsigned char Asura_GUIMenu_System::s_aucMenuPageUsageFlags[160];
Asura_GUIMenu_Menu_Page *Asura_GUIMenu_System::s_apxMenuPagesFadingOut[4];
Asura_StringBuffer<64> Asura_GUIMenu_System::s_xUniqueName;
Asura_TemplateHashTree<Asura_GUIMenu_Menu_Widget_Match> Asura_GUIMenu_System::s_xFastWidgetLookUpTree;
bool Asura_GUIMenu_System::s_bShouldUpdateControls = true;
int Asura_GUIMenu_System::s_iSelectedMenuIndex = -1;
Asura_ControlMap *Asura_GUIMenu_System::s_pxMenuControlMaps;
unsigned int Asura_GUIMenu_System::s_uControlMapIndexInUse;
bool Asura_GUIMenu_System::s_bControlMapOnStack;
unsigned int Asura_GUIMenu_System::s_uTextInputID;
unsigned int Asura_GUIMenu_System::s_uButtonInput;
unsigned int Asura_GUIMenu_System::s_uMenuPageCount;
unsigned int Asura_GUIMenu_System::s_uNumMenusFadingOut;
void (*Asura_GUIMenu_System::s_pfMessageCallback)(const Asura_Message_GUIMenu_Notify *);
unsigned int Asura_GUIMenu_System::s_uUniqueMenuNumber;
unsigned int Asura_GUIMenu_System::s_uUniqueWidgetNumber;
unsigned int Asura_GUIMenu_System::s_uUniqueElementNumber;
int Asura_GUIMenu_System::s_iConsoleVar_ActiveWidget;
bool Asura_GUIMenu_System::s_bRenderDebugInfo;
bool Asura_GUIMenu_System::s_bUseCursor;
int Asura_GUIMenu_System::s_iLanguage;

// Whether the page in the slot is active (open).
inline bool Asura_GUIMenu_System::IsMenuPageActive(int iIndex)
{
    bool bActive = false;
    if (iIndex >= 0 && iIndex < (int)s_uMenuPageCount)
        bActive = s_aucMenuPageUsageFlags[iIndex] & 1;
    return bActive;
}

// Marks the page in the slot active or not.
inline void Asura_GUIMenu_System::SetMenuPageActive(int iIndex, bool bActive)
{
    if (iIndex >= 0 || iIndex < (int)s_uMenuPageCount) {
        if (bActive)
            s_aucMenuPageUsageFlags[iIndex] |= 1;
        else
            s_aucMenuPageUsageFlags[iIndex] &= ~1;
    }
}

// Marks the page with this hash active or not.
inline void Asura_GUIMenu_System::SetMenuPageActiveByID(unsigned int uHashID, bool bTF)
{
    for (unsigned int u = 0; u < s_uMenuPageCount; u++) {
        if (s_apxMenuPages[u] && uHashID == s_apxMenuPages[u]->GetID()) {
            SetMenuPageActive(u, bTF);
            break;
        }
    }
}

// Whether the widget is on the page.
inline bool Asura_GUIMenu_System::DoesWidgetExistOnMenuPage(unsigned int uHashMenuPageID, unsigned int uHashWidgetID)
{
    bool bExists = false;
    if (DoesMenuPageExist(uHashMenuPageID)) {
        Asura_GUIMenu_Widget_Base *pxWidget = FindWidgetObjectByID(uHashWidgetID);
        if (pxWidget) {
            Asura_GUIMenu_Root *pxOwner = pxWidget->FindOwnerMenu();
            if (pxOwner && uHashMenuPageID == pxOwner->GetID())
                bExists = true;
        }
    }
    return bExists;
}

// The slot of the page with this hash (-1 when there is none).
inline int Asura_GUIMenu_System::FindExistingMenuPage(const unsigned int uPageHash)
{
    int iIndex = -1;
    for (unsigned int u = 0; u < s_uMenuPageCount; u++) {
        if (s_apxMenuPages[u] && uPageHash == s_apxMenuPages[u]->GetID()) {
            iIndex = u;
            break;
        }
    }
    return iIndex;
}

// Whether the page is fading out.
inline bool Asura_GUIMenu_System::IsSpecificMenuFadingOut(const Asura_GUIMenu_Menu_Page *pxMenuPage)
{
    bool bFadingOut = false;
    for (unsigned int u = 0; u < s_uNumMenusFadingOut; u++) {
        if (s_apxMenuPagesFadingOut[u] == pxMenuPage) {
            bFadingOut = true;
            break;
        }
    }
    return bFadingOut;
}

// Empties the widget search cache.
inline void Asura_GUIMenu_System::ResetFastWidgetLookUpTree()
{
    s_xFastWidgetLookUpTree.Reset();
}

// Whether a menu control is held this frame.
inline bool Asura_GUIMenu_System::IsActionRequested(unsigned int uControl)
{
    if (s_pxMenuControlMaps)
        return s_pxMenuControlMaps[s_uControlMapIndexInUse].GetValue(uControl) != 0.0f;
    return false;
}

void Asura_GUIMenu_System::Initialise()
{
    LoadMenuText("Menu\\Menu", 0, 0, false);
    Asura_GUIMenu_Animator_Storage::Initialise();
    Asura_GUIMenu_Audio::Initialise();
    char szAudioFile[256];
    Asura_PrintfToBfr(szAudioFile, "GUIMenu\\GUIAudio.asrBE", 256, true);
    Asura_ChunkLoading_System::LoadAsuraFile(szAudioFile);
    Reset();
    ClearLocalVariables();
    Asura_GUIMenu_MessagePump::Initialise();
    Platform_InitInputMappings();
    Asura_CommandConsole::AddVar(L"GUIMenu.ActiveWidget", &s_iConsoleVar_ActiveWidget, 0x80000000, 0x7FFFFFFF,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"GUIMenu.RenderDebugInfo", &s_bRenderDebugInfo, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"GUIMenu.OpenPage", ConsoleCmd_OpenMenuPage, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"GUIMenu.ChangePage", ConsoleCmd_ChangeMenuPage, Asura_CommandConsole::REMOVE_AT_SHUTDOWN,
                                 0);
    Asura_CommandConsole::AddVar(L"GUIMenu.Lang", &s_iLanguage, 0, 12, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::MakeVarReadOnly(L"GUIMenu.Lang");
    ResetFastWidgetLookUpTree();
}

void Asura_GUIMenu_System::Reset()
{
    Asura_GUIMenu_MessagePump::Reset();
    ReleaseAllMenuPages();
    Asura_GUIMenu_Animator_Storage::Reset();
    ResetFastWidgetLookUpTree();
}

void Asura_GUIMenu_System::Shutdown()
{
    ResetFastWidgetLookUpTree();
    Platform_ShutdownInputMappings();
    ReleaseAllMenuPages();
    Asura_GUIMenu_Animator_Storage::Shutdown();
    Asura_GUIMenu_Audio::Shutdown();
    Asura_GUIMenu_MessagePump::Shutdown();
}

void Asura_GUIMenu_System::Update()
{
    bool bUpdateControls = false;
    if (Platform_ShouldUpdateControls() && s_bShouldUpdateControls)
        bUpdateControls = true;
    s_uButtonInput = bUpdateControls ? Handle_ControllerInput() : 0;
    Handle_MenuPageUpdate(s_uButtonInput);
    if (!s_bShouldUpdateControls)
        s_bShouldUpdateControls = true;
}

void Asura_GUIMenu_System::Render()
{
    if (Platform_ShouldRenderMenuPages()) {
        for (int i = 0; i < (int)s_uMenuPageCount; i++) {
            if (IsMenuPageActive(i) == 1 && !(s_apxMenuPages[i]->m_uState & 0x1000) && i != s_iSelectedMenuIndex) {
                s_apxMenuPages[i]->Render(0xFFFFFFFF);
                Asura_Render::Platform_FlushDisplay();
            }
        }
        if (s_uNumMenusFadingOut) {
            for (unsigned int u = 0; u < s_uNumMenusFadingOut; u++) {
                s_apxMenuPagesFadingOut[u]->Render(0xFFFFFFFF);
                Asura_Render::Platform_FlushDisplay();
            }
        } else if (s_iSelectedMenuIndex != -1 && s_iSelectedMenuIndex < (int)s_uMenuPageCount &&
                   IsMenuPageActive(s_iSelectedMenuIndex)) {
            s_apxMenuPages[s_iSelectedMenuIndex]->Render(0xFFFFFFFF);
            Asura_Render::Platform_FlushDisplay();
        }
    }
    if (s_uTextInputID)
        Platform_RenderTextInput();
}

void Asura_GUIMenu_System::Handle_MenuPageUpdate(unsigned int uButtons)
{
    int i;
    float fTimeUpdate = Asura_Timers::GetFrameTime();
    const Asura_Message_GUIMenu_Notify *pxMessage;
    while ((pxMessage = Asura_GUIMenu_MessagePump::GetNextMessage()) != 0) {
        if (pxMessage->uToID == 0xFFFFFFFF) {
            if (s_pfMessageCallback) {
                s_pfMessageCallback(pxMessage);
            } else if (Asura_Network::IsNetworkInitialised()) {
                Asura_Message *pxNetMessage = Asura_Network::CreateMessage(0x87, 20, 0, 0);
                memcpy(pxNetMessage->GetData(), pxMessage, 20);
                pxNetMessage->To = ASURA_GUID_PLAYER_ONTHISMACHINE;
                pxNetMessage->From = Asura_Network::GetClientID();
                Asura_Network::Send(pxNetMessage, true, true);
            }
        } else {
            for (i = 0; i < (int)s_uMenuPageCount; i++) {
                if (s_apxMenuPages[i]->Whisper(pxMessage) == 1 && pxMessage->uToID)
                    break;
            }
        }
    }
    int iActiveMenu = s_iSelectedMenuIndex;
    for (i = 0; i < (int)s_uMenuPageCount; i++) {
        if (IsMenuPageActive(i) == 1 || (s_apxMenuPages[i]->m_uState & 0x1000)) {
            if (i == iActiveMenu && !s_uTextInputID) {
                Asura_GUIMenu_Input xInput;
                xInput.m_xCursorPos.x = 0.0f;
                xInput.m_xCursorPos.y = 0.0f;
                xInput.m_bUseCursor = false;
                xInput.m_uButtonPresses = uButtons;
                s_apxMenuPages[i]->ProcessInputActivity(xInput);
            }
            s_apxMenuPages[i]->Update(fTimeUpdate);
        }
    }
    if (s_uTextInputID) {
        Platform_UpdateTextInput();
        if (Platform_IsTextInputFinished()) {
            Platform_EndTextInput();
            Asura_GUIMenu_Root *pxObject = FindRootObjectByID(s_uTextInputID);
            if (pxObject)
                pxObject->TextInputEnded();
            s_uTextInputID = 0;
        }
    }
}

unsigned int Asura_GUIMenu_System::Handle_ControllerInput()
{
    unsigned int uButtonAction = IsActionRequested(0);
    uButtonAction |= IsActionRequested(1) << 1;
    uButtonAction |= IsActionRequested(2) << 2;
    uButtonAction |= IsActionRequested(3) << 3;
    uButtonAction |= IsActionRequested(4) << 4;
    uButtonAction |= IsActionRequested(5) << 5;
    uButtonAction |= IsActionRequested(6) << 6;
    uButtonAction |= IsActionRequested(7) << 7;
    uButtonAction |= IsActionRequested(8) << 8;
    uButtonAction |= IsActionRequested(9) << 9;
    uButtonAction |= IsActionRequested(10) << 10;
    uButtonAction |= IsActionRequested(11) << 11;
    uButtonAction |= IsActionRequested(12) << 12;
    uButtonAction |= IsActionRequested(13) << 13;
    uButtonAction |= IsActionRequested(14) << 14;
    uButtonAction |= IsActionRequested(15) << 15;
    uButtonAction |= IsActionRequested(16) << 16;
    uButtonAction |= IsActionRequested(17) << 17;
    uButtonAction |= IsActionRequested(18) << 18;
    uButtonAction |= IsActionRequested(19) << 19;
    uButtonAction |= IsActionRequested(20) << 20;
    uButtonAction |= IsActionRequested(21) << 21;
    uButtonAction |= IsActionRequested(22) << 22;
    uButtonAction |= IsActionRequested(23) << 23;
    uButtonAction |= IsActionRequested(24) << 24;
    uButtonAction |= IsActionRequested(25) << 25;
    uButtonAction |= IsActionRequested(26) << 26;
    uButtonAction |= IsActionRequested(27) << 27;
    uButtonAction |= IsActionRequested(28) << 28;
    uButtonAction |= IsActionRequested(29) << 29;
    if (s_bUseCursor) {
        uButtonAction |= IsActionRequested(31) << 30;
        uButtonAction |= IsActionRequested(32) << 31;
    }
    IsActionRequested(30);
    return uButtonAction;
}

// Makes the next unique menu page name.
void Asura_GUIMenu_System::GenerateUniqueMenuName()
{
    char szName[256];
    Asura_PrintfToBfr(szName, "MenuPage_%04d", 255, true, s_uUniqueMenuNumber);
    s_xUniqueName = szName;
    s_uUniqueMenuNumber++;
}

void Asura_GUIMenu_System::GenerateUniqueWidgetName(unsigned int uType)
{
    Asura_String xType;
    switch (uType) {
    default:
        xType = "Unknown";
        break;
    case 2001:
        xType = "Button";
        break;
    case 2002:
        xType = "CheckBox";
        break;
    case 2003:
        xType = "Slider";
        break;
    case 2004:
        xType = "TextBox";
        break;
    case 2005:
        xType = "TextListBox";
        break;
    case 2006:
        xType = "Group";
        break;
    case 2007:
        xType = "AnimImage";
        break;
    case 2008:
        xType = "ProgressBar";
        break;
    case 2009:
        xType = "Numeric";
        break;
    case 2010:
        xType = "ListBox";
        break;
    case 2011:
        xType = "ListBoxEntry";
        break;
    case 2012:
        xType = "Carousel";
        break;
    }
    if (uType >= 3000 && uType <= 4000)
        xType = "Project";
    char szName[256];
    Asura_PrintfToBfr(szName, "Widget_%s_%04d", 255, true, xType.GetString(), s_uUniqueWidgetNumber);
    s_xUniqueName = szName;
    s_uUniqueWidgetNumber++;
}

void Asura_GUIMenu_System::GenerateUniqueElementName(unsigned int uType)
{
    Asura_String xType;
    switch (uType) {
    default:
        xType = "Unknown";
        break;
    case 1001:
        xType = "Image";
        break;
    case 1003:
        xType = "Path";
        break;
    case 1002:
        xType = "Text";
        break;
    case 1005:
        xType = "StatusText";
        break;
    }
    char szName[256];
    Asura_PrintfToBfr(szName, "Element_%s_%04d", 255, true, xType.GetString(), s_uUniqueElementNumber);
    s_xUniqueName = szName;
    s_uUniqueElementNumber++;
}

Asura_GUIMenu_Root *Asura_GUIMenu_System::Create(unsigned int uType, const Asura_Bounding_Rectangle &xRect)
{
    Asura_GUIMenu_Root *pxItem = 0;
    switch (uType) {
    case 1:
        pxItem = new Asura_GUIMenu_Menu_Page;
        break;
    case 2001:
        pxItem = new Asura_GUIMenu_Widget_Button;
        break;
    case 2002:
        pxItem = new Asura_GUIMenu_Widget_CheckBox;
        break;
    case 2003:
        pxItem = new Asura_GUIMenu_Widget_Slider;
        break;
    case 2004:
        pxItem = new Asura_GUIMenu_Widget_TextBox;
        break;
    case 2005:
        pxItem = new Asura_GUIMenu_Widget_TextListBox;
        break;
    case 2006:
        pxItem = new Asura_GUIMenu_Widget_Group;
        break;
    case 2007:
        pxItem = new Asura_GUIMenu_Widget_AnimatingImage;
        break;
    case 2008:
        pxItem = new Asura_GUIMenu_Widget_ProgressBar;
        break;
    case 2009:
        pxItem = new Asura_GUIMenu_Widget_Numeric;
        break;
    case 1001:
        pxItem = new Asura_GUIMenu_Element_Image;
        break;
    case 1002:
        pxItem = new Asura_GUIMenu_Element_Text;
        break;
    case 1003:
        pxItem = new Asura_GUIMenu_Element_Path;
        break;
    case 1004:
        pxItem = new Asura_GUIMenu_Element_Animation;
        break;
    case 1005:
        pxItem = new Asura_GUIMenu_Element_StatusText;
        break;
    case 2010:
        pxItem = new Asura_GUIMenu_Widget_ListBox;
        break;
    case 2012:
        pxItem = new Asura_GUIMenu_Widget_Carousel;
        break;
    }
    InitTypeInstance(uType, pxItem, xRect);
    return pxItem;
}

Asura_GUIMenu_Element_Text *Asura_GUIMenu_System::CreateTextElementArray(unsigned int uCount)
{
    Asura_GUIMenu_Element_Text *pxArray = new Asura_GUIMenu_Element_Text[uCount];
    Asura_Bounding_Rectangle xRect(0.0f, 0.0f, 0.0f, 0.0f);
    Asura_GUIMenu_Element_Text *pxText = pxArray;
    for (unsigned int u = 0; u < uCount; u++) {
        InitTypeInstance(1002, pxText, xRect);
        pxText++;
    }
    return pxArray;
}

void Asura_GUIMenu_System::InitTypeInstance(unsigned int uType, Asura_GUIMenu_Root *pxItem,
                                            const Asura_Bounding_Rectangle &xRect)
{
    if (!pxItem)
        return;
    if (uType >= 2001 && uType <= 2998) {
        GenerateUniqueWidgetName(uType);
        pxItem->SetName(s_xUniqueName.GetString());
        pxItem->SetLocalPos(xRect.MinX, xRect.MinY, 0.0f);
    } else if (uType >= 1001 && uType <= 1998) {
        GenerateUniqueElementName(uType);
        pxItem->SetName(s_xUniqueName.GetString());
        Asura_GUIMenu_Dims xDims;
        xDims.width = xRect.MaxX - xRect.MinX;
        xDims.height = xRect.MaxY - xRect.MinY;
        pxItem->SetLocalPos(xRect.MinX, xRect.MinY, 0.0f);
        static_cast<Asura_GUIMenu_Element_Base *>(pxItem)->SetDims(xDims);
    } else if (uType == 1) {
        GenerateUniqueMenuName();
        pxItem->SetName(s_xUniqueName.GetString());
        Asura_GUIMenu_Dims xDims;
        xDims.width = xRect.MaxX - xRect.MinX;
        xDims.height = xRect.MaxY - xRect.MinY;
        pxItem->SetLocalPos(xRect.MinX, xRect.MinY, 0.0f);
        static_cast<Asura_GUIMenu_Menu_Page *>(pxItem)->SetDims(xDims);
        AddToMenuList(static_cast<Asura_GUIMenu_Menu_Page *>(pxItem));
    }
}

void Asura_GUIMenu_System::RegisterExternalMessageCallback(void (*pfnCallback)(const Asura_Message_GUIMenu_Notify *))
{
    s_pfMessageCallback = pfnCallback;
}

bool Asura_GUIMenu_System::DestroyMenuPage(unsigned int uPageHash, bool bImmediate)
{
    bool bDestroyed = false;
    Asura_GUIMenu_Menu_Page *pxMenuPage = GetMenuPageByID(uPageHash);
    if (pxMenuPage)
        bDestroyed = DestroyMenuPage(pxMenuPage, bImmediate);
    return bDestroyed;
}

bool Asura_GUIMenu_System::DestroyMenuPage(Asura_GUIMenu_Menu_Page *pxMenuPage, bool bImmediate)
{
    bool bDestroyed = false;
    ResetFastWidgetLookUpTree();
    unsigned int uFocusedMenu = GetFocusedMenuByID();
    for (unsigned int u = 0; u < s_uMenuPageCount; u++) {
        if (s_apxMenuPages[u] && pxMenuPage == s_apxMenuPages[u]) {
            if (IsSpecificMenuFadingOut(pxMenuPage))
                EndMenuFadingOut(pxMenuPage);
            Asura_GUIMenu_MessagePump::DeleteMessagesForMenu(pxMenuPage->GetID());
            pxMenuPage->DecRefCount();
            if (pxMenuPage->GetRefCount() == 0 || bImmediate == 1) {
                RemoveFromMenuList(pxMenuPage);
                delete pxMenuPage;
                bDestroyed = true;
            }
            break;
        }
    }
    s_iSelectedMenuIndex = -1;
    for (unsigned int u = 0; u < s_uMenuPageCount; u++) {
        if (s_apxMenuPages[u] && uFocusedMenu == s_apxMenuPages[u]->GetID()) {
            s_iSelectedMenuIndex = u;
            break;
        }
    }
    return bDestroyed;
}

void Asura_GUIMenu_System::ReleaseAllMenuPages()
{
    ResetFastWidgetLookUpTree();
    SetFocusedMenuByID(0);
    for (unsigned int u = 0; u < s_uMenuPageCount; u++) {
        if (IsMenuPageActive(u))
            CloseMenuPage(s_apxMenuPages[u]->GetID());
    }
    while (s_uMenuPageCount) {
        unsigned int uIndex = --s_uMenuPageCount;
        if (s_apxMenuPages[uIndex]) {
            delete s_apxMenuPages[uIndex];
            s_apxMenuPages[uIndex] = 0;
        }
        s_aucMenuPageUsageFlags[uIndex] = 0;
    }
}

void Asura_GUIMenu_System::DestroyAllMenuPages()
{
    ResetFastWidgetLookUpTree();
    SetFocusedMenuByID(0);
    ReleaseAllMenuPages();
}

bool Asura_GUIMenu_System::IsMenuPageHashActive(unsigned int uHashMenuPageID)
{
    unsigned int u;
    bool bRet = false;
    for (u = 0; u < s_uMenuPageCount; u++) {
        if (s_apxMenuPages[u] && uHashMenuPageID == s_apxMenuPages[u]->GetID()) {
            bRet = IsMenuPageActive(u);
            break;
        }
    }
    return bRet;
}

bool Asura_GUIMenu_System::DoesMenuPageExist(unsigned int uPageHash)
{
    bool bRet = false;
    for (unsigned int i = 0; i < s_uMenuPageCount; i++) {
        if (s_apxMenuPages[i] && uPageHash == s_apxMenuPages[i]->GetID()) {
            bRet = true;
            break;
        }
    }
    return bRet;
}

Asura_GUIMenu_Menu_Page *Asura_GUIMenu_System::FindMenuPageByID(unsigned int uPageHash)
{
    Asura_GUIMenu_Menu_Page *pxMenuPage = 0;
    for (unsigned int u = 0; u < s_uMenuPageCount; u++) {
        if (uPageHash == s_apxMenuPages[u]->GetID()) {
            pxMenuPage = s_apxMenuPages[u];
            break;
        }
    }
    return pxMenuPage;
}

int Asura_GUIMenu_System::SetFocusedMenuByID(unsigned int uHashID)
{
    unsigned int i;
    bool bFound = false;
    int iOldFocus = s_iSelectedMenuIndex;
    for (i = 0; i < s_uMenuPageCount; i++) {
        if (s_apxMenuPages[i] && uHashID == s_apxMenuPages[i]->GetID()) {
            SetMenuPageActive(i, true);
            s_iSelectedMenuIndex = i;
            bFound = true;
            break;
        }
    }
    if (bFound == 1 && !s_bControlMapOnStack) {
        Asura_ControlManager::PushOverrideControls(&s_pxMenuControlMaps[s_uControlMapIndexInUse]);
        s_bControlMapOnStack = true;
    }
    if (!uHashID) {
        s_iSelectedMenuIndex = -1;
        if (s_bControlMapOnStack == 1) {
            Asura_ControlManager::PopOverrideControls(&s_pxMenuControlMaps[s_uControlMapIndexInUse]);
            s_bControlMapOnStack = false;
        }
    }
    return iOldFocus;
}

unsigned int Asura_GUIMenu_System::GetFocusedMenuByID()
{
    unsigned int uHashID = 0;
    if (s_iSelectedMenuIndex != -1 && s_iSelectedMenuIndex < 160 && IsMenuPageActive(s_iSelectedMenuIndex) == 1) {
        Asura_GUIMenu_Menu_Page *pxMenuPage = s_apxMenuPages[s_iSelectedMenuIndex];
        if (pxMenuPage)
            uHashID = pxMenuPage->GetID();
    }
    return uHashID;
}

void Asura_GUIMenu_System::StartMenuFadingOut(Asura_GUIMenu_Menu_Page *pxMenuPage)
{
    if (s_uNumMenusFadingOut < 4)
        s_apxMenuPagesFadingOut[s_uNumMenusFadingOut++] = pxMenuPage;
}

void Asura_GUIMenu_System::EndMenuFadingOut(const Asura_GUIMenu_Menu_Page *pxMenu)
{
    for (unsigned int u = 0; u < s_uNumMenusFadingOut; u++) {
        if (s_apxMenuPagesFadingOut[u] == pxMenu) {
            s_apxMenuPagesFadingOut[u] = s_apxMenuPagesFadingOut[--s_uNumMenusFadingOut];
            return;
        }
    }
}

bool Asura_GUIMenu_System::OpenMenuPage(unsigned int uPageHash, bool bFlag1, bool bFlag2)
{
    return OpenMenuPageOnWidget(uPageHash, 0, bFlag1, bFlag2);
}

bool Asura_GUIMenu_System::OpenMenuPageOnWidget(unsigned int uHashMenuPage, unsigned int uHashWidget,
                                                bool bGiveControlFocus, bool bSetBackLink)
{
    bool bRet = false;
    Asura_GUIMenu_Menu_Page *pxMenuPage = FindMenuPageByID(uHashMenuPage);
    if (pxMenuPage && !(pxMenuPage->GetMenuPageFlags() & 0x10)) {
        if (!uHashWidget || DoesWidgetExistOnMenuPage(uHashMenuPage, uHashWidget)) {
            if (bSetBackLink && pxMenuPage->CanBackOutOfThisMenu()) {
                Asura_GUIMenu_Menu_Page *pxFocused;
                if (s_iSelectedMenuIndex != -1 && (pxFocused = s_apxMenuPages[s_iSelectedMenuIndex]) != 0)
                    pxMenuPage->SetBackMenuHash(pxFocused->GetID());
                else
                    pxMenuPage->SetBackMenuHash(0);
            }
            if (!IsMenuPageHashActive(uHashMenuPage)) {
                SetMenuPageActiveByID(uHashMenuPage, true);
                Asura_GUIMenu_Root *pxRoot = FindRootObjectByID(uHashMenuPage);
                if (pxRoot && pxRoot->GetType() == 1)
                    static_cast<Asura_GUIMenu_Menu_Page *>(pxRoot)->ApplyFlagSettings();
                Asura_GUIMenu_MessagePump::PostMessage(uHashMenuPage, 0, 7, 0, 0);
                if (uHashWidget) {
                    Asura_GUIMenu_Root *pxPage = FindRootObjectByID(uHashMenuPage);
                    if (pxPage && pxPage->GetType() == 1)
                        static_cast<Asura_GUIMenu_Menu_Page *>(pxPage)->SetStartupOverrideWidgetID(uHashWidget);
                }
                bRet = true;
            }
            if (bGiveControlFocus == 1) {
                SetFocusedMenuByID(uHashMenuPage);
                bRet = true;
            }
        }
    }
    return bRet;
}

bool Asura_GUIMenu_System::CloseMenuPage(unsigned int uHashMenuPage)
{
    bool bRet = false;
    Asura_GUIMenu_Menu_Page *pxMenuPage = FindMenuPageByID(uHashMenuPage);
    if (pxMenuPage && !(pxMenuPage->GetMenuPageFlags() & 0x10) && IsMenuPageHashActive(uHashMenuPage) == 1) {
        unsigned int uFocusedMenu = GetFocusedMenuByID();
        Asura_GUIMenu_MessagePump::PostMessage(uHashMenuPage, 0, 8, 0, 0);
        SetMenuPageActiveByID(uHashMenuPage, false);
        if (uFocusedMenu == uHashMenuPage)
            SetFocusedMenuByID(0);
        bRet = true;
    }
    return bRet;
}

bool Asura_GUIMenu_System::InitMenuPageData(unsigned int uMenuPageHash, bool bGiveControlFocus)
{
    bool bRet = false;
    Asura_GUIMenu_Menu_Page *pxMenuPage = FindMenuPageByID(uMenuPageHash);
    if (pxMenuPage && (pxMenuPage->GetMenuPageFlags() & 0x10)) {
        Asura_GUIMenu_MessagePump::PostMessage(uMenuPageHash, 0, 7, 0, 0);
        if (bGiveControlFocus == 1)
            SetFocusedMenuByID(uMenuPageHash);
        bRet = true;
    }
    return bRet;
}

bool Asura_GUIMenu_System::DeInitMenuPageData(unsigned int uHashMenuPage)
{
    bool bRet = false;
    Asura_GUIMenu_Menu_Page *pxMenuPage = FindMenuPageByID(uHashMenuPage);
    if (pxMenuPage && (pxMenuPage->GetMenuPageFlags() & 0x10)) {
        unsigned int uFocusedMenu = GetFocusedMenuByID();
        Asura_GUIMenu_MessagePump::PostMessage(uHashMenuPage, 0, 8, 0, 0);
        if (uFocusedMenu == uHashMenuPage)
            SetFocusedMenuByID(0);
        bRet = true;
    }
    return bRet;
}

void Asura_GUIMenu_System::ClearLocalVariables()
{
    for (int i = 0; i < 160; i++) {
        s_apxMenuPages[i] = 0;
        s_aucMenuPageUsageFlags[i] = 0;
    }
    s_uMenuPageCount = 0;
    s_iSelectedMenuIndex = -1;
    s_pfMessageCallback = 0;
    s_bControlMapOnStack = false;
    s_xUniqueName.MakeBlank();
    s_uUniqueMenuNumber = 0;
    s_uUniqueWidgetNumber = 0;
    s_uUniqueElementNumber = 0;
    s_uButtonInput = 0;
    s_pxMenuControlMaps = 0;
    s_uControlMapIndexInUse = 0;
}

#pragma push
#pragma inline_max_auto_size(50)
bool Asura_GUIMenu_System::AddToMenuList(Asura_GUIMenu_Menu_Page *pxMenu)
{
    bool bRet = false;
    if (pxMenu) {
        unsigned int uCount = s_uMenuPageCount;
        if (uCount < 160) {
            const char *pcName = pxMenu->m_xName.GetString();
            int iMenuIndex = -1;
            if (pcName) {
                for (unsigned int u = 0; u < uCount; u++) {
                    if (s_apxMenuPages[u] && s_apxMenuPages[u]->m_xName.Compare(pcName, true) == 0)
                        iMenuIndex = u;
                }
            }
            if (iMenuIndex == -1) {
                iMenuIndex = s_uMenuPageCount;
                s_apxMenuPages[s_uMenuPageCount++] = pxMenu;
            } else {
                delete pxMenu;
            }
            s_apxMenuPages[iMenuIndex]->IncRefCount();
            if ((s_apxMenuPages[iMenuIndex]->GetMenuPageFlags() & 0x10) && (iMenuIndex >= 0 || iMenuIndex < (int)s_uMenuPageCount))
                s_aucMenuPageUsageFlags[iMenuIndex] |= 2;
            bRet = true;
        }
    }
    return bRet;
}
#pragma pop

Asura_GUIMenu_Menu_Page *Asura_GUIMenu_System::GetMenuPageByID(unsigned int uHashID)
{
    Asura_GUIMenu_Menu_Page *pxItem = 0;
    for (unsigned int i = 0; i < s_uMenuPageCount; i++) {
        if (uHashID == s_apxMenuPages[i]->GetID())
            pxItem = s_apxMenuPages[i];
    }
    return pxItem;
}

bool Asura_GUIMenu_System::RemoveFromMenuList(Asura_GUIMenu_Menu_Page *pxMenuPage)
{
    bool bCopy = false;
    for (unsigned int u = 0; u < s_uMenuPageCount; u++) {
        if (s_apxMenuPages[u] == pxMenuPage) {
            s_apxMenuPages[u] = 0;
            bCopy = true;
        } else if (bCopy == 1) {
            s_apxMenuPages[u - 1] = s_apxMenuPages[u];
            s_aucMenuPageUsageFlags[u - 1] = s_aucMenuPageUsageFlags[u];
            s_apxMenuPages[u] = 0;
            s_aucMenuPageUsageFlags[u] = 0;
        }
    }
    if (bCopy == 1)
        s_uMenuPageCount--;
    return bCopy;
}

Asura_GUIMenu_Root *Asura_GUIMenu_System::FindRootObjectByID(unsigned int uHashID)
{
    unsigned int i;
    Asura_GUIMenu_Root *pxItem = 0;
    for (i = 0; i < s_uMenuPageCount; i++) {
        if (uHashID == s_apxMenuPages[i]->GetID()) {
            pxItem = s_apxMenuPages[i];
            break;
        }
        pxItem = s_apxMenuPages[i]->FindContainerItemByID(uHashID);
        if (pxItem)
            break;
    }
    return pxItem;
}

Asura_GUIMenu_Widget_Base *Asura_GUIMenu_System::FindWidgetObjectByID(unsigned int uHashID)
{
    Asura_GUIMenu_Root *pxFound = FindRootObjectByID(uHashID);
    if (pxFound) {
        unsigned int uType = pxFound->GetType();
        if (uType < 2000 || uType > 3999)
            return 0;
    }
    return static_cast<Asura_GUIMenu_Widget_Base *>(pxFound);
}

Asura_GUIMenu_Root *Asura_GUIMenu_System::FindParentMenuOfObjectID(unsigned int uHashID)
{
    Asura_GUIMenu_Root *pxObject = FindRootObjectByID(uHashID);
    Asura_GUIMenu_Root *pxFoundMenu = 0;
    while (pxObject) {
        pxObject = pxObject->m_pxParent;
        if (pxObject && pxObject->GetType() == 1) {
            pxFoundMenu = pxObject;
            break;
        }
    }
    return pxFoundMenu;
}

void Asura_GUIMenu_System::SetControlMapIndexToUse(unsigned int uIndex)
{
    if (uIndex < (unsigned int)Platform_GetNumControlMaps()) {
        if (s_bControlMapOnStack)
            Asura_ControlManager::PopOverrideControls(&s_pxMenuControlMaps[s_uControlMapIndexInUse]);
        s_uControlMapIndexInUse = uIndex;
        if (s_bControlMapOnStack)
            Asura_ControlManager::PushOverrideControls(&s_pxMenuControlMaps[uIndex]);
    }
}

void Asura_GUIMenu_System::LoadMenuText(const char *szFilename, unsigned int uTextPageHash, int iLang, bool bReload)
{
    if (iLang <= 0)
        iLang = Asura_LocalisedText::GetCurrentLanguage();
    char szFile[50];
    Asura_PrintfToBfr(szFile, "Misc\\%s_%s.asrBE", 50, true, szFilename,
                      Asura_LocalisedText::GetTwoCharCodeForLang((Asura_LocalisedText_Language)iLang));
    Asura_ChunkLoading_System::LoadAsuraFile(szFile);
    s_iLanguage = iLang;
}

void Asura_GUIMenu_System::StartTextInput(unsigned int uTextInputID, wchar_t *pwszBuffer, unsigned int uMaxChars,
                                          const wchar_t *pwszTitle)
{
    s_uTextInputID = uTextInputID;
    if (!pwszTitle)
        pwszTitle = L"";
    Platform_BeginTextInput(pwszTitle, pwszBuffer, uMaxChars);
}

Asura_GUIMenu_Menu_Widget_Match *Asura_GUIMenu_System::FastSearchForWidget(unsigned int uHashWidgetID)
{
    return s_xFastWidgetLookUpTree.GetDataByHash(uHashWidgetID, true);
}

void Asura_GUIMenu_System::AddWidgetToSearchCache(Asura_GUIMenu_Widget_Base *pxWidget,
                                                  const Asura_GUIMenu_Menu_Page *pxMenuPage)
{
    Asura_GUIMenu_Menu_Widget_Match xMatch;
    xMatch.pxMenuPage = pxMenuPage;
    xMatch.pxWidgetBase = pxWidget;
    s_xFastWidgetLookUpTree.AddNode(pxWidget->GetID(), xMatch);
}

bool Asura_GUIMenu_System::ShouldPause()
{
    for (unsigned int u = 0; u < s_uMenuPageCount; u++) {
        if (IsMenuPageActive(u) && s_apxMenuPages[u]->ShouldPause())
            return true;
    }
    return false;
}

bool Asura_GUIMenu_System::ConsoleCmd_OpenMenuPage(const char *szMenuName, bool bInterrogate, bool bHelp)
{
    if (bHelp || bInterrogate)
        Asura_CommandConsole::Printf("Opens a menu page with the given name. Never sets back link");
    else
        OpenMenuPageOnWidget(Asura_GetHashID(szMenuName), 0, true, false);
    return true;
}

bool Asura_GUIMenu_System::ConsoleCmd_ChangeMenuPage(const char *szMenuName, bool bInterrogate, bool bHelp)
{
    if (bHelp || bInterrogate) {
        Asura_CommandConsole::Printf("Opens menu page with the given name and closes current one. Never sets back link");
    } else {
        CloseMenuPage(GetFocusedMenuByID());
        OpenMenuPageOnWidget(Asura_GetHashID(szMenuName), 0, true, false);
    }
    return true;
}
