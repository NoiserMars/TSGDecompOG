#ifndef ASURA_GUIMENU_WIDGET_PROGRESSBAR_H
#define ASURA_GUIMENU_WIDGET_PROGRESSBAR_H

#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_Bounding_Rectangle.h"

// Progress bar's own message kinds, in the upper half of a notification's action type (the HUD's gas meter sets its
// position this way).
enum Asura_GUIMenu_ProgressBar_Message {
    ASURA_GUIMENU_PROGRESSBAR_NONE = 0,
    ASURA_GUIMENU_PROGRESSBAR_SETPOSITION = 1,
    ASURA_GUIMENU_PROGRESSBAR_GETPOSITION = 2,
    ASURA_GUIMENU_PROGRESSBAR_ADD_STEP = 3,
    ASURA_GUIMENU_PROGRESSBAR_SUBTRACT_STEP = 4,
    ASURA_GUIMENU_PROGRESSBAR_END_OF_MESSAGES = 5
};

// Direction an overlay image grows in as the bar fills.
enum Asura_GUIMenu_ProgressBar_Axis_Movement {
    ASURA_GUIMENU_PROGRESSBAR_AXIS_NONE,
    ASURA_GUIMENU_PROGRESSBAR_AXIS_NORTH,
    ASURA_GUIMENU_PROGRESSBAR_AXIS_EAST,
    ASURA_GUIMENU_PROGRESSBAR_AXIS_SOUTH,
    ASURA_GUIMENU_PROGRESSBAR_AXIS_WEST
};

// Progress bar overlay image: original and current rectangles and texture coords.
class Asura_GUIMenu_ProgressBar_Overlay_Info {
public:
    unsigned int uHashImageID;
    Asura_GUIMenu_ProgressBar_Axis_Movement eAxisMovement;
    Asura_Bounding_Rectangle xOrgRect;
    Asura_Bounding_Rectangle xCurrentRect;
    Asura_GUIMenu_UV xOrgUV0;
    Asura_GUIMenu_UV xOrgUV1;
    Asura_GUIMenu_UV xCurrentUV0;
    Asura_GUIMenu_UV xCurrentUV1;
    unsigned int uOverlayFlags;
};
typedef char AsuraGUIMenuProgressBarOverlayInfoSize[sizeof(Asura_GUIMenu_ProgressBar_Overlay_Info) == 76 ? 1 : -1];

// Menu progress bar. Position between a min and max, shown by cropping up to four overlay images along their axes.
class Asura_GUIMenu_Widget_ProgressBar : public Asura_GUIMenu_Widget_Base {
public:
    Asura_GUIMenu_Widget_ProgressBar();
    virtual ~Asura_GUIMenu_Widget_ProgressBar();
    virtual void Update(float fElapsedTime);
    virtual void Render(unsigned int uState);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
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
    void RenderImageOverlay(int iOverlayIndex);
public:
    void CopyOverlayInfo(const Asura_GUIMenu_Widget_ProgressBar *pxSourceProgressBar);
private:
    void UpdateProgressBarElementInfo();
public:
    void SetActiveOverlayImageData(unsigned int uIndex, unsigned int uHashImageID,
                                   Asura_GUIMenu_ProgressBar_Axis_Movement eAxisMovement, unsigned int uOverlayFlags);

    // Value range, step, and the position mapped into the range.
    float GetMaximumValue() const { return m_fMaxValue; }
    float GetMinimumValue() const { return m_fMinValue; }
    float GetStepValue() const { return m_fStepValue; }
    void SetMaximumValue(float fMax);
    void SetMinimumValue(float fMin);
    void SetMinAndMaxValue(float fMin, float fMax);
    void SetStepValue(float fStep);
    void AddStep();
    void SubstractStep();
    // Copy of an overlay slot (cleared one for an out-of-range index), or a pointer to it.
    Asura_GUIMenu_ProgressBar_Overlay_Info GetActiveOverlayImageData(unsigned int uIndex) const;
    Asura_GUIMenu_ProgressBar_Overlay_Info *GetActiveOverlayImageDataPtr(unsigned int uIndex);
protected:
    float GetBarPos() const;
    void UpdateBarPos(float fNewPos);
    // Container item with this hash, or null.
    Asura_GUIMenu_Root *SearchForOverlayContainerItem(unsigned int uHashID) const;
private:
    // Overlay slot showing the image with this hash, or -1.
    int IsImageOverlay(unsigned int uHashID);

private:
    float m_fElapsedTime;                                                    // 0xB0
    float m_fPosition;                                                       // 0xB4
    float m_fOldPosition;                                                    // 0xB8
    float m_fMinValue;                                                       // 0xBC
    float m_fMaxValue;                                                       // 0xC0
    float m_fStepValue;                                                      // 0xC4
    Asura_GUIMenu_ProgressBar_Overlay_Info m_axImageOverlayToChange[4];      // 0xC8
};
typedef char AsuraGUIMenuWidget_ProgressBarSize[sizeof(Asura_GUIMenu_Widget_ProgressBar) == 504 ? 1 : -1];

#endif
