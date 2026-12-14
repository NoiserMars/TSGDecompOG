#ifndef ASURA_GUIMENU_WIDGET_LISTBOX_H
#define ASURA_GUIMENU_WIDGET_LISTBOX_H

#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_CommandManager.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_TemplateHashTree.h"

class Asura_GUIMenu_Widget_ListBox;
class Asura_GUIMenu_Element_Base;
class Asura_GUIMenu_ConsoleCmd;

// List box entry, itself a widget. Filled from a template entry: the population callbacks add text, image and anim
// elements to the entry being populated.
class Asura_GUIMenu_Widget_ListBoxEntry : public Asura_GUIMenu_Widget_Base {
public:
    Asura_GUIMenu_Widget_ListBoxEntry();
    virtual ~Asura_GUIMenu_Widget_ListBoxEntry() {}
    virtual bool OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage) { return false; }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uVersion);
protected:
    virtual void SetupDefaultElements() {}
public:
    virtual void CalculateWorldPos();
    virtual void ChildIDChanged(unsigned int uOldID, unsigned int uNewID);
    virtual bool AddToThisContainer(Asura_GUIMenu_Root *pxObject);
    virtual bool RemoveFromThisContainer(Asura_GUIMenu_Root *pxObject);
    // Population callbacks; each passes its string to the entry being populated.
    static inline void AddTextElementCallback(const wchar_t *pwszPopulationData);
    static inline void AddImageElementCallback(const wchar_t *pwszPopulationData);
    static inline void AddAnimElementCallback(const wchar_t *pwszPopulationData);
protected:
    Asura_GUIMenu_Element_Base *GetElementToPopulate(Asura_GUIMenu_Element_Base *pxTemplateElement);
    inline bool ShouldUsePopulationFunction(const Asura_GUIMenu_ConsoleCmd *pxPopulationFunction) const;
    inline Asura_GUIMenu_ConsoleCmd *GetPopulationFunctionForItem(unsigned int uHashID) const;
public:
    // True if this entry is its list box's entry template.
    inline bool IsEntryTemplate() const;
    void SetParentListBox(Asura_GUIMenu_Widget_ListBox *pxParentListBox) { m_pxParentListBox = pxParentListBox; }
    inline void AddTextElement(const wchar_t *pwszTextString);
    void AddAnimElement(const wchar_t *pwszAnimString);
    void AddImageElement(const wchar_t *pwszImageString);
    bool PopulateElements(unsigned int uEntry, const Asura_GUIMenu_Widget_ListBoxEntry &xTemplate);

protected:
    static Asura_GUIMenu_Widget_ListBoxEntry *s_pxPopulationEntry;          // entry being populated
    static const Asura_GUIMenu_Widget_ListBoxEntry *s_pxPopulationTemplate; // template it's populated from
    static unsigned int s_uPopulationItem;

    Asura_GUIMenu_Widget_ListBox *m_pxParentListBox;                         // 0xB0
};
typedef char AsuraGUIMenuWidget_ListBoxEntrySize[sizeof(Asura_GUIMenu_Widget_ListBoxEntry) == 180 ? 1 : -1];

// Scrolling list of entries built from a template entry. Auto-repeating selection, optional wrap-around, and a
// command manager run for the selected entry.
class Asura_GUIMenu_Widget_ListBox : public Asura_GUIMenu_Widget_Base {
public:
    Asura_GUIMenu_Widget_ListBox();
    virtual ~Asura_GUIMenu_Widget_ListBox();
    virtual void Update(float fElapsedTime);
    virtual void Render(unsigned int uState);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual unsigned int ProcessInputActivity(const Asura_GUIMenu_Input &xInput);
    virtual bool OnInit(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject, unsigned int uChunkVersion);
protected:
    virtual void SetupDefaultElements() {}
public:
    virtual void SetName(const Asura_String &xName);
    virtual void SetName(const char *szName);
    inline void FocusOnSelected();
    float GetEntryOffset() { return m_fEntryGapY; }
    Asura_GUIMenu_Dims GetDims() const { return m_xDims; }
    void SetDims(float fWidth, float fHeight)
    {
        m_xDims.width = fWidth;
        m_xDims.height = fHeight;
    }
    // Population functions, keyed by the ID of the template element each one fills.
    inline Asura_GUIMenu_ConsoleCmd *GetPopulationFunctionForItem(unsigned int uHashID);
    inline Asura_GUIMenu_ConsoleCmd *AddPopulationFunction(unsigned int uHashID);
    inline void RemovePopulationFunction(unsigned int uHashID);
    inline void RemapPopulationFunction(unsigned int uOldHashID, unsigned int uNewHashID);
    inline void SetMaxAllowedEntries(unsigned int uMaxAllowedEntries);
    inline void SetMaxDisplayedEntries(unsigned int uMaxDisplayedEntries);
    friend class Asura_GUIMenu_Widget_ListBoxEntry;
protected:
    inline void ClearAllEntries();
    inline void AllocateEntryList(unsigned int uNewListSize);
    inline void DeallocateEntryList();
    bool HandleInputAutoRepeat(bool bButtonDown);

    float m_fElapsedTime;                                                    // 0xB0
    unsigned int m_uButtonRepeatPhase;                                       // 0xB4
    float m_fCurrentRepeatDelay;                                             // 0xB8
    float m_fInitialRepeatDelay;                                             // 0xBC
    float m_fSecondaryRepeatDelay;                                           // 0xC0
    Asura_GUIMenu_Widget_ListBoxEntry m_xEntryTemplate;                      // 0xC4
    Asura_GUIMenu_Widget_ListBoxEntry *m_pxEntries;                          // 0x178
    unsigned int m_uEntryCount;                                              // 0x17C
public:
    Asura_GUIMenu_Dims m_xDims;                                              // 0x180
protected:
    unsigned int m_uSelectedIndex;                                           // 0x188
public:
    float m_fDisplayListOffsetY;                                             // 0x18C
    float m_fDisplayTargetOffsetY;                                           // 0x190
protected:
    float m_fMoveDir;                                                        // 0x194
    unsigned int m_uMaxAllowedEntries;                                       // 0x198
    unsigned int m_uMaxDisplayedEntries;                                     // 0x19C
public:
    float m_fEntryGapY;                                                      // 0x1A0
protected:
    bool m_bDirtyRect;                                                       // 0x1A4
    bool m_bLoopSelection;                                                   // 0x1A5
    Asura_GUIMenu_CommandManager m_xCommandManager;                          // 0x1A8
    Asura_TemplateHashTree<Asura_GUIMenu_ConsoleCmd> m_xPopulationFunctionTree;                        // 0x1B0
};
typedef char AsuraGUIMenuWidget_ListBoxSize[sizeof(Asura_GUIMenu_Widget_ListBox) == 456 ? 1 : -1];

#endif
