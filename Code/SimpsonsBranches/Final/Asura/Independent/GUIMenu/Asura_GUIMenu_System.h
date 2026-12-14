#ifndef ASURA_GUIMENU_SYSTEM_H
#define ASURA_GUIMENU_SYSTEM_H

class Asura_GUIMenu_Menu_Page;
class Asura_GUIMenu_Root;
class Asura_Bounding_Rectangle;
class Asura_Message_GUIMenu_Notify;
class Asura_ControlMap;

class Asura_GUIMenu_Element_Text;
class Asura_GUIMenu_Widget_Base;
template <class T> class Asura_TemplateHashTree;
template <int N> class Asura_StringBuffer;

// Widget search cache entry: the menu page holding a widget, and the widget.
struct Asura_GUIMenu_Menu_Widget_Match {
    const Asura_GUIMenu_Menu_Page *pxMenuPage; // 0x00
    Asura_GUIMenu_Widget_Base *pxWidgetBase;   // 0x04
};

//-----------------------------------------------------------------------------
// Purpose: Static menu system.
//-----------------------------------------------------------------------------
// Creates, opens, closes and finds menu pages, updates and renders them, loads the menu text, passes notifications
// to an external callback. The Platform_ functions are the platform's input mappings and on-screen text entry.
class Asura_GUIMenu_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Update();
    static void Render();
    static bool ShouldPause();
    static void DestroyAllMenuPages();
    static bool DestroyMenuPage(unsigned int uPageHash, bool bImmediate);
    static bool InitMenuPageData(unsigned int uMenuPageHash, bool bGiveControlFocus);
    static Asura_GUIMenu_Element_Text *CreateTextElementArray(unsigned int uCount);
    // Creates a menu object of a type, or sets an existing one up as that type.
    static Asura_GUIMenu_Root *Create(unsigned int uType, const Asura_Bounding_Rectangle &xRect);
    static void InitTypeInstance(unsigned int uType, Asura_GUIMenu_Root *pxItem, const Asura_Bounding_Rectangle &xRect);
    static bool DeInitMenuPageData(unsigned int uHashMenuPage);
    static bool IsMenuPageHashActive(unsigned int uHashMenuPageID);
    static bool DoesMenuPageExist(unsigned int uPageHash);
    static Asura_GUIMenu_Menu_Page *FindMenuPageByID(unsigned int uPageHash);
    static Asura_GUIMenu_Menu_Page *GetMenuPageByID(unsigned int uHashID);
    static unsigned int GetFocusedMenuByID();
    static int SetFocusedMenuByID(unsigned int uHashID);
    static bool OpenMenuPage(unsigned int uPageHash, bool bFlag1, bool bFlag2);
    static bool CloseMenuPage(unsigned int uHashMenuPage);
    // Pages fading out. While any is, the others wait before fading in.
    static bool IsMenuFadingOut() { return s_uNumMenusFadingOut != 0; }
    static void StartMenuFadingOut(Asura_GUIMenu_Menu_Page *pxMenuPage);
    static void EndMenuFadingOut(const Asura_GUIMenu_Menu_Page *pxMenu);
    static bool AddToMenuList(Asura_GUIMenu_Menu_Page *pxMenu);
    static Asura_GUIMenu_Menu_Widget_Match *FastSearchForWidget(unsigned int uHashWidgetID);
    static void AddWidgetToSearchCache(Asura_GUIMenu_Widget_Base *pxWidget, const Asura_GUIMenu_Menu_Page *pxMenuPage);
    static Asura_GUIMenu_Root *FindRootObjectByID(unsigned int uHashID);
    static Asura_GUIMenu_Widget_Base *FindWidgetObjectByID(unsigned int uHashID);
    static bool OpenMenuPageOnWidget(unsigned int uHashMenuPage, unsigned int uHashWidget, bool bGiveControlFocus,
                                     bool bSetBackLink);
    static Asura_GUIMenu_Root *FindParentMenuOfObjectID(unsigned int uHashID);
    static void LoadMenuText(const char *szFilename, unsigned int uTextPageHash, int iLang, bool bReload);
    static void RegisterExternalMessageCallback(void (*pfnCallback)(const Asura_Message_GUIMenu_Notify *));
    static void SetControlMapIndexToUse(unsigned int uIndex);
    static void StartTextInput(unsigned int uTextInputID, wchar_t *pwszBuffer, unsigned int uMaxChars,
                               const wchar_t *pwszTitle);
    static bool DestroyMenuPage(Asura_GUIMenu_Menu_Page *pxMenuPage, bool bImmediate);
    static bool RemoveFromMenuList(Asura_GUIMenu_Menu_Page *pxMenuPage);
    static inline bool IsMenuPageActive(int iIndex);
    static inline void SetMenuPageActive(int iIndex, bool bActive);
    static inline void SetMenuPageActiveByID(unsigned int uHashID, bool bTF);
    static inline bool DoesWidgetExistOnMenuPage(unsigned int uHashMenuPageID, unsigned int uHashWidgetID);
    static inline int FindExistingMenuPage(const unsigned int uPageHash);
    static inline bool IsSpecificMenuFadingOut(const Asura_GUIMenu_Menu_Page *pxMenuPage);
    static inline void ResetFastWidgetLookUpTree();
protected:
    static void ClearLocalVariables();
    static void Handle_MenuPageUpdate(unsigned int uButtons);
    static unsigned int Handle_ControllerInput();
    static inline bool IsActionRequested(unsigned int uControl);
    static void GenerateUniqueMenuName();
    static void GenerateUniqueWidgetName(unsigned int uType);
    static void GenerateUniqueElementName(unsigned int uType);
    static void ReleaseAllMenuPages();
    static bool ConsoleCmd_OpenMenuPage(const char *szMenuName, bool bInterrogate, bool bHelp);
    static bool ConsoleCmd_ChangeMenuPage(const char *szMenuName, bool bInterrogate, bool bHelp);
    // Platform services: input mappings and the text-entry screen.
    static void Platform_InitInputMappings();
    static void Platform_ShutdownInputMappings();
    static int Platform_GetNumControlMaps();
    static bool Platform_ShouldUpdateControls();
    static bool Platform_ShouldRenderMenuPages();
public:
    static bool Platform_ProcessMenuBackControls(unsigned int uButtons, unsigned int uPreviousButtons);
    static void Platform_BeginTextInput(const wchar_t *pwszTitle, wchar_t *pwszBuffer, unsigned int uMaxChars);
    static void Platform_UpdateTextInput();
    static void Platform_RenderTextInput();
    static bool Platform_IsTextInputFinished();
    static bool Platform_IsTextInputCancelled();
    static void Platform_EndTextInput();
private:
    static Asura_GUIMenu_Menu_Page *s_apxMenuPages[160];
    static unsigned char s_aucMenuPageUsageFlags[160];          // bit 0: active, bit 1: holds page data
    static Asura_GUIMenu_Menu_Page *s_apxMenuPagesFadingOut[4];
    static Asura_StringBuffer<64> s_xUniqueName;
    static Asura_TemplateHashTree<Asura_GUIMenu_Menu_Widget_Match> s_xFastWidgetLookUpTree;
    static int s_iSelectedMenuIndex;
    static Asura_ControlMap *s_pxMenuControlMaps;               // the menu control maps
    static bool s_bControlMapOnStack;
    static unsigned int s_uMenuPageCount;
    static void (*s_pfMessageCallback)(const Asura_Message_GUIMenu_Notify *);
    static unsigned int s_uUniqueMenuNumber;
    static unsigned int s_uUniqueWidgetNumber;
    static unsigned int s_uUniqueElementNumber;
    static bool s_bRenderDebugInfo;
    static bool s_bUseCursor;
    static int s_iLanguage;

public:
    static unsigned int s_uNumMenusFadingOut;
    static int s_iConsoleVar_ActiveWidget;                      // active widget of the focused menu (a console var)
    static bool s_bShouldUpdateControls;
    static unsigned int s_uTextInputID;                         // ID of the text input in progress
    static unsigned int s_uButtonInput;
    static unsigned int s_uControlMapIndexInUse;                // control map the menus read
};

#endif
