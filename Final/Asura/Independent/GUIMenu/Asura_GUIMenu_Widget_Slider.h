#ifndef ASURA_GUIMENU_WIDGET_SLIDER_H
#define ASURA_GUIMENU_WIDGET_SLIDER_H

#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_ConsoleVar.h"

class Asura_GUIMenu_Element_Path;

// Menu slider: a position along a path element, stepped by input (auto-repeat) or dragged with the pointer.
// Optionally tied to a console variable between two limits; plays a sound while edited.
class Asura_GUIMenu_Widget_Slider : public Asura_GUIMenu_Widget_Base {
public:
    // The slider flags.
    enum {
        ASURA_GUIMENU_SLIDER_FLAG_VOLUME_FOLLOWS_POSITION = 0x01,
        ASURA_GUIMENU_SLIDER_FLAG_LOOPING_EDIT_SOUND = 0x02,
        ASURA_GUIMENU_SLIDER_FLAG_POINTER_EDIT = 0x04
    };
    Asura_GUIMenu_Widget_Slider();
    virtual ~Asura_GUIMenu_Widget_Slider();
    virtual void Update(float fElapsedTime);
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
    void SetActivePathFromHash(unsigned int uHashActivePath);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                     unsigned int uChunkVersion);
protected:
    virtual void SetupDefaultElements();
private:
    void PlayEditingAudio();
    void StopEditingAudio();
    void InitFromConsoleVar();
    void SetConsoleVar() const;
    void SetSliderFromCursorPos(const Asura_Vector_2 &xPos);
    bool HandleInputAutoRepeat(bool bButtonDown);

    Asura_GUIMenu_Element_Path *m_pxPath;                                    // 0xB0
    float m_fPosition;                                                       // 0xB4
    float m_fOldPosition;                                                    // 0xB8
    float m_fTimeElapsed;                                                    // 0xBC
public:
    float m_fStep;                                                           // 0xC0
private:
    unsigned int m_uEditingAudioHash;                                        // 0xC4 the sound played while editing
    // Slider flags: 0x01 the volume follows the position, 0x02 the editing sound loops, 0x04 drag / edit by pointer.
    unsigned int m_uSliderFlags;                                             // 0xC8
    int m_hAudio;                                                            // 0xCC
    float m_fConsoleVarLowerLimit;                                           // 0xD0
    float m_fConsoleVarUpperLimit;                                           // 0xD4
    Asura_GUIMenu_ConsoleVar m_xConsoleVar;                                  // 0xD8
    bool m_bCursorDrag;                                                      // 0xE8
    unsigned int m_uButtonRepeatPhase;                                       // 0xEC
    float m_fCurrentRepeatDelay;                                             // 0xF0
    float m_fInitialRepeatDelay;                                             // 0xF4
    float m_fSecondaryRepeatDelay;                                           // 0xF8
};
typedef char AsuraGUIMenuWidget_SliderSize[sizeof(Asura_GUIMenu_Widget_Slider) == 252 ? 1 : -1];

#endif
