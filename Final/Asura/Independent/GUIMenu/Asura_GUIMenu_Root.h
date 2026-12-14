#ifndef ASURA_GUIMENU_ROOT_H
#define ASURA_GUIMENU_ROOT_H

// Base of every menu page, element and widget, plus the small value classes, message types and button bits shared
// by the menu code.
#include "Asura_Overlay_Quad.h"   // ASURA_TRANSLUCENCY_MODE
#include "Asura_StringView.h"
#include "Asura_Vector_3.h"
#include "Asura_RGBA.h"

// Only referenced here; defined in both Asura_Vector_2.h and Asura_StreamValueViews.h.
class Asura_Vector_2;
class Asura_Chunk_Stream;
class Asura_GUIMenu_Input;
class Asura_Message_GUIMenu_Notify;
class Asura_GUIMenu_Menu_Page;

// Texture coordinate pair.
class Asura_GUIMenu_UV {
public:
    float u; // 0x00
    float v; // 0x04
};
// Two texture corners.
class Asura_GUIMenu_UV_Set {
public:
    Asura_GUIMenu_UV xUV0; // 0x00
    Asura_GUIMenu_UV xUV1; // 0x08
};
// Width and height.
class Asura_GUIMenu_Dims {
public:
    float width, height; // 0x00, 0x04
};

#include "Asura_GUIMenu_Modifier.h"
// Plays one animator sequence on a menu object: sequence, timer, speed, frame of the last update.
class Asura_GUIMenu_Animator_Sequence;
class Asura_Chunk_Stream;

class Asura_GUIMenu_Animator {
public:
    Asura_GUIMenu_Animator();
    Asura_GUIMenu_Animator &operator=(const Asura_GUIMenu_Animator &xOther);
    bool ShouldUseAnimator(unsigned int uStateFlags) const;
    unsigned int GetStateFlags() const;
    unsigned int GetModifyType() const;
    bool IsLooping() const;
    float GetDuration() const;
    Asura_Vector_2 GetVector2Data();
    Asura_RGBA GetRGBAData();
    float GetFloatData();
    Asura_GUIMenu_UV_Set GetUVSetData();
    bool ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    // Resets the timer and marks the animator not updated (for when it's not in use).
    void Reset()
    {
        m_fTimer = 0.0f;
        m_uFrameStamp = 0xFFFFFFFF;
    }

private:
    bool Update(unsigned int &uFrameOut, unsigned int &uNextFrameOut, float &fLerpOut);

    const Asura_GUIMenu_Animator_Sequence *m_pxSequence;   // 0x00
    float m_fTimer;             // 0x04
    float m_fSpeed;             // 0x08
    unsigned int m_uFrameStamp; // 0x0C
};

// Display condition: threshold + comparison.
class Asura_GUIMenu_Display_Condition_Params {
public:
    int m_iDisplayConditionThreshold; // 0x00
    int m_eConditionCompare;          // 0x04
};
#include "Asura_GUIMenu_CommandConsole.h"

// Menu notify message kind (low half of the action type; a widget's own message goes in the high half).
enum Asura_GUIMenu_Data_Message_Type {
    ASURA_GUIMENU_UI_MSG_NO_TYPE = 0,         // no hook
    ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE = 1,  // the widget's OnDataChange
    ASURA_GUIMENU_UI_MSG_ON_DATA_REQUEST = 2, // OnDataRequest
    ASURA_GUIMENU_UI_MSG_ON_CLICKED = 3,      // OnClicked (unless the widget is disabled)
    ASURA_GUIMENU_UI_MSG_ON_ROLL_IN = 4,      // OnRollIn (the cursor is over it)
    ASURA_GUIMENU_UI_MSG_ON_ROLL_OUT = 5,     // OnRollOut (the cursor has left it)
    ASURA_GUIMENU_UI_MSG_ENABLE_DISABLE = 6,  // OnEnable
    ASURA_GUIMENU_UI_MSG_ON_INIT = 7,         // OnInit
    ASURA_GUIMENU_UI_MSG_ON_DEINIT = 8        // OnDeInit
};

// Bit positions in the menu button word. Up / down take the navigation exits; left / right toggle a check box or step
// a carousel; the alternative accepts are a button's further actions; the held bits scroll text boxes and repeat
// sliders; click is the pointer click (click held drags a slider).
enum Asura_GUIMenu_Action_BitShift {
    ASURA_GUIMENU_ACTION_BITSHIFT_UP = 0,
    ASURA_GUIMENU_ACTION_BITSHIFT_DOWN = 1,
    ASURA_GUIMENU_ACTION_BITSHIFT_LEFT = 2,
    ASURA_GUIMENU_ACTION_BITSHIFT_RIGHT = 3,
    ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT = 4,
    ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT1 = 5,
    ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT2 = 6,
    ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT3 = 7,
    ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT4 = 8,
    ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT5 = 9,
    ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT6 = 10,
    ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT7 = 11,
    ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT8 = 12,
    ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT9 = 13,
    ASURA_GUIMENU_ACTION_BITSHIFT_CANCEL = 14,
    ASURA_GUIMENU_ACTION_BITSHIFT_UP_HELD = 15,
    ASURA_GUIMENU_ACTION_BITSHIFT_DOWN_HELD = 16,
    ASURA_GUIMENU_ACTION_BITSHIFT_LEFT_HELD = 17,
    ASURA_GUIMENU_ACTION_BITSHIFT_RIGHT_HELD = 18,
    ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT_HELD = 19,
    ASURA_GUIMENU_ACTION_BITSHIFT_CLICK = 30,
    ASURA_GUIMENU_ACTION_BITSHIFT_CLICK_HELD = 31
};

//-----------------------------------------------------------------------------
// Purpose: Base of every menu object.
//-----------------------------------------------------------------------------
// Type, local and world pos, colour and translucency, child objects (its container), display conditions, name and
// hash ID, flags, modifiers, animators, parent. Reads itself and its children from the menu chunk.
class Asura_GUIMenu_Root {
public:
    Asura_GUIMenu_Root();
    virtual ~Asura_GUIMenu_Root();
    virtual void Render(unsigned int uState) = 0;
    virtual void Update(float fElapsedTime);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual unsigned int ProcessInputActivity(const Asura_GUIMenu_Input &xInput) { return 0; }
    virtual bool HandleMessage(const Asura_Message_GUIMenu_Notify *pxMessage) { return false; }
    virtual Asura_Vector_3 GetLocalPos() const;
    virtual void SetLocalPos(float fX, float fY, float fZ);
    virtual void SetLocalPos(Asura_Vector_3 &xPos);
    virtual void SetLocalPos(Asura_Vector_3 *pxPos);
    virtual Asura_Vector_3 GetWorldPos() const;
    virtual void GetWorldPos(float *pfX, float *pfY, float *pfZ) const;
    virtual void GetWorldPos(float &fX, float &fY, float &fZ) const;
    virtual void SetWorldPos(float fX, float fY, float fZ);
    virtual void SetWorldPos(Asura_Vector_3 &xPos);
    virtual void SetWorldPos(Asura_Vector_3 *pxPos);
    virtual Asura_Vector_3 GetNonAnimatedLocalPos() const { return GetLocalPos(); }
    Asura_Vector_3 GetNonAnimatedWorldPos() const;
    virtual Asura_GUIMenu_Root *FindSelectableWidgetAtPos(const Asura_Vector_2 &xPos);
    virtual bool ContainsPos(const Asura_Vector_2 &xPos) const;
    virtual void CalculateWorldPos();
    virtual void RecurseCalcWorldPosOnChildren();
    // Flag 0x200: hidden by its console conditions.
    virtual void SetHiddenByConditionVar(bool bHidden) { ChangeFlag(0x200, bHidden); }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uVersion);
    virtual void ChildIDChanged(unsigned int uOldID, unsigned int uNewID) {}
    virtual void SetName(const Asura_String &xName);
    virtual void SetName(const char *szName);
    virtual void ForceGenerateAllSubIDs();
    virtual void OutputGUIMenuIDInfo(const Asura_String &xOutputFileName);
    virtual bool Whisper(const Asura_Message_GUIMenu_Notify *pxNotify) { return false; }
    virtual void TextInputEnded();
    virtual bool AddToThisContainer(Asura_GUIMenu_Root *pxObject);
    virtual unsigned int GetContainerCount() const { return m_uContainerPartsCount; }
    virtual Asura_GUIMenu_Root *GetContainerItem(unsigned int uIndex) const;
    virtual bool RemoveFromThisContainer(Asura_GUIMenu_Root *pxChild);
    virtual bool IsContainerFull();
    virtual bool IsContainerEmpty();
    virtual ASURA_TRANSLUCENCY_MODE GetTranslucencyMode() const;
    virtual void SetTranslucencyMode(ASURA_TRANSLUCENCY_MODE eMode);
    virtual float GetLongestAnimatorDuration(unsigned int uStateFlags) const;

    const Asura_RGBA &GetColour() const;
    void SetColour(const Asura_RGBA &xColour);
    void SetColour(const Asura_RGBA *pxColour);
    void SetColour(unsigned int uColour);
    void ChangeFlag(unsigned int uFlag, bool bSet);
    bool GetFlag(unsigned int uFlag) const;
    unsigned int GetFlags() const;
    Asura_GUIMenu_Menu_Page *FindOwnerMenu() const;
    void GenerateHashID();
    Asura_GUIMenu_Root *FindContainerObject(unsigned int uHashID);
    void CheckAndExpandContainerIfNecessary();
    Asura_GUIMenu_Root *FindContainerItemByID(unsigned int uHashID);
    Asura_GUIMenu_Root *FindContainerItemByLocalName(Asura_String &xItemName);
    bool IsDisplayConditionMet(int iValidate);
    unsigned int ReadVersionNumber(Asura_Chunk_Stream &xStream);
    // Type of each menu object class (widgets lie between WIDGET_BEGIN and WIDGET_END), plus the chunk types of the shared
    // base data.
    enum Asura_GUIMenu_Object_Type {
        ASURA_GUIMENU_TYPEID_NONE = 0,
        ASURA_GUIMENU_TYPEID_MENUPAGE = 1,
        ASURA_GUIMENU_TYPEID_ELEMENT_IMAGE = 1001,
        ASURA_GUIMENU_TYPEID_ELEMENT_TEXT = 1002,
        ASURA_GUIMENU_TYPEID_ELEMENT_PATH = 1003,
        ASURA_GUIMENU_TYPEID_ELEMENT_ANIMATION = 1004,
        ASURA_GUIMENU_TYPEID_ELEMENT_STATUSTEXT = 1005,
        ASURA_GUIMENU_TYPEID_WIDGET_BEGIN = 2000,
        ASURA_GUIMENU_TYPEID_WIDGET_BUTTON = 2001,
        ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX = 2002,
        ASURA_GUIMENU_TYPEID_WIDGET_SLIDER = 2003,
        ASURA_GUIMENU_TYPEID_WIDGET_TEXTBOX = 2004,
        ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX = 2005,
        ASURA_GUIMENU_TYPEID_WIDGET_GROUP = 2006,
        ASURA_GUIMENU_TYPEID_WIDGET_ANIMATINGIMAGE = 2007,
        ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR = 2008,
        ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC = 2009,
        ASURA_GUIMENU_TYPEID_WIDGET_LISTBOX = 2010,
        ASURA_GUIMENU_TYPEID_WIDGET_LISTBOXENTRY = 2011,
        ASURA_GUIMENU_TYPEID_WIDGET_CAROUSEL = 2012,
        ASURA_GUIMENU_TYPEID_WIDGET_END = 2999,
        ASURA_GUIMENU_CHUNK_TYPE_ROOT = 10001,
        ASURA_GUIMENU_CHUNK_TYPE_ELEMENT_BASE = 10002,
        ASURA_GUIMENU_CHUNK_TYPE_WIDGET_BASE = 10003
    };
    bool CheckVersionNumber(unsigned int uVersion, Asura_GUIMenu_Object_Type eType);
    unsigned int ReadLocalChunkHeader(Asura_Chunk_Stream &xStream, unsigned int &uType);
    bool ReadAllChildObjects(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent);
    bool ReadChildObject(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent);
    bool IsActionEnabled(unsigned int uAction);
    unsigned int GetType() const;
    unsigned int GetID() const { return m_uHashID; }
    bool IsWidget() const;
    unsigned int GetModifierCount() const;
    unsigned int GetAnimatorCount() const { return m_uAnimatorCount; }
    Asura_GUIMenu_Modifier *GetModifier(unsigned int uIndex) const;
    void CopyModifiers(const Asura_GUIMenu_Root &xSource);
    Asura_GUIMenu_Animator *GetAnimator(unsigned int uIndex) const;
    void RecurseRestartAnimators();
    void CopyAnimators(const Asura_GUIMenu_Root &xSource);
    bool AddInternalDisplayCondition(const int iThreshold, const Asura_GUIMenu_Display_Condition eCompare);
    void RemoveAllInternalDisplayConditions();

private:
    // Allocates the child, modifier and animator pointer arrays (once, zero-filled); grows the child array by five.
    void AllocateContainerArraySpace(unsigned int uMaxContainerCount);
    void ExpandContainerArraySpace();
    void AllocateModifierArraySpace(unsigned int uMaxModifierCount);
    void AllocateAnimatorArraySpace(unsigned int uMaxAnimatorCount);

protected:
    unsigned int m_uType; // 0x04
public:
    Asura_Vector_3 m_xLocalPos; // 0x08
    Asura_Vector_3 m_xWorldPos; // 0x14
protected:
    Asura_RGBA m_xColour;                     // 0x20
    Asura_GUIMenu_Root **m_ppxContainerParts; // 0x30
public:
    unsigned int m_uContainerPartsCount;                             // 0x34
    unsigned int m_uMaxContainerPartsCount;                          // 0x38
    Asura_GUIMenu_Display_Condition_Params m_axDisplayConditions[2]; // 0x3C
    unsigned int m_uDisplayConditionCount;                           // 0x4C
protected:
    unsigned int m_uHashName; // 0x50
public:
    Asura_String m_xName; // 0x54
protected:
    ASURA_TRANSLUCENCY_MODE m_eTranslucencyMode;            // 0x60
    Asura_GUIMenu_ConditionVarManager m_xDisplayConditions; // 0x64
public:
    unsigned int m_uFlags; // 0x74
private:
    Asura_GUIMenu_Modifier **m_ppxModifiers; // 0x78
public:
    unsigned int m_uModifierCount;    // 0x7C
    unsigned int m_uMaxModifierCount; // 0x80
private:
    Asura_GUIMenu_Animator **m_ppxAnimators; // 0x84
public:
    unsigned int m_uAnimatorCount;    // 0x88
    unsigned int m_uMaxAnimatorCount; // 0x8C
    unsigned int m_uHashID;           // 0x90
    Asura_GUIMenu_Root *m_pxParent;   // 0x94
};
// Layout checks
typedef char GUIMenuRootSize[sizeof(Asura_GUIMenu_Root) == 0x98 ? 1 : -1];
typedef char GUIMenuRootHashOffset[(unsigned int)&((Asura_GUIMenu_Root *)0)->m_uHashID == 144 ? 1 : -1];

#endif
