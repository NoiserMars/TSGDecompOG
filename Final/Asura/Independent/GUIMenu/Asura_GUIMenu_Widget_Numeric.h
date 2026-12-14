#ifndef ASURA_GUIMENU_WIDGET_NUMERIC_H
#define ASURA_GUIMENU_WIDGET_NUMERIC_H

#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_ConsoleVar.h"
#include "Asura_RGBA.h"

class Asura_GUIMenu_Element_Text;
class Asura_GUIMenu_Element_Image;

// Numeric widget. Value stepped between a min and max by input or by clicking its decrement / increment images
// (which flash); shown in a feedback text as an int or float; optionally tied to a console variable.
class Asura_GUIMenu_Widget_Numeric : public Asura_GUIMenu_Widget_Base {
public:
    Asura_GUIMenu_Widget_Numeric();
    virtual ~Asura_GUIMenu_Widget_Numeric();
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
    virtual void SetupDefaultElements();
private:
    bool HandleInputAutoRepeat(bool bButtonDown);
    void InitFromConsoleVar();
public:
    // Setters and helpers. Always inlined by the game.
    void SetMinAndMaxValue(float fMinValue, float fMaxValue);
    void SetStepValue(float fStepValue);
    float GetMaximumValue() const { return m_fMaxValue; }
    float GetMinimumValue() const { return m_fMinValue; }
    float GetStepValue() const { return m_fStepValue; }
    void AddStep();
    void SubstractStep();
    void SetDecrementImage(Asura_GUIMenu_Element_Image *pxDecImage);
    void SetIncrementImage(Asura_GUIMenu_Element_Image *pxIncImage);
    void SetFeedbackTextElement(Asura_GUIMenu_Element_Text *pxFeedbackText);
    void StartDecrementFlash();
    void StartIncrementFlash();
    void SetFeedbackTextAsInteger();
    void SetFeedbackTextAsFloatingPoint();
    void SetFeedbackTextFloatingPointPrecision(unsigned int uPrecision);
    void SetFlashTime(float fFlashTime);
    void SetNumericFlags(unsigned int uFlags);
protected:
    void UpdateFlashingElements();
private:
    void SetConsoleVar() const;

    float m_fElapsedTime;                                                    // 0xB0
    unsigned int m_uButtonRepeatPhase;                                       // 0xB4
    float m_fCurrentRepeatDelay;                                             // 0xB8
    float m_fInitialRepeatDelay;                                             // 0xBC
    float m_fSecondaryRepeatDelay;                                           // 0xC0
    float m_fCurrentValue;                                                   // 0xC4
    float m_fMinValue;                                                       // 0xC8
    float m_fMaxValue;                                                       // 0xCC
    float m_fStepValue;                                                      // 0xD0
    Asura_RGBA m_xFlashColour;                                               // 0xD4
    float m_fDecFlashTimerCountdown;                                         // 0xE4
    float m_fIncFlashTimerCountdown;                                         // 0xE8
    float m_fFlashTimerStartVal;                                             // 0xEC
    Asura_GUIMenu_Element_Image *m_pxDecImage;                               // 0xF0
    Asura_GUIMenu_Element_Image *m_pxIncImage;                               // 0xF4
    Asura_GUIMenu_Element_Text *m_pxFeedbackText;                            // 0xF8
    bool m_bDisplayAsInteger;                                                // 0xFC
    unsigned int m_uFloatingPointPrecision;                                  // 0x100
    unsigned int m_uNumericFlags;                                            // 0x104
    Asura_GUIMenu_ConsoleVar m_xConsoleVar;                                  // 0x108
    // 0x118 click state: 0x80000000 when the pointer clicks the increment image, 0x40000000 for the decrement image.
    union {
        unsigned int m_uClickState;
        struct {
            unsigned int m_bClickOnInc : 1;
            unsigned int m_bClickOnDec : 1;
        };
    };
};
typedef char AsuraGUIMenuWidget_NumericSize[sizeof(Asura_GUIMenu_Widget_Numeric) == 284 ? 1 : -1];

#endif
