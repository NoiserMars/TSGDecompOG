#ifndef ASURA_GUIMENU_WIDGET_ANIMATINGIMAGE_H
#define ASURA_GUIMENU_WIDGET_ANIMATINGIMAGE_H

#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_Bounding_Rectangle.h"

// Playback mode for the current sequence.
enum Asura_GUIMenu_AnimImage_Mode {
    ASURA_GUIMENU_ANIMMODE_NONE = 0,
    ASURA_GUIMENU_ANIMMODE_ONESHOT = 1,
    ASURA_GUIMENU_ANIMMODE_LOOP = 2,
    ASURA_GUIMENU_ANIMMODE_PINGPONG = 3,
    ASURA_GUIMENU_ANIMMODE_EOL = 4
};

// Notification actions it answers: play forwards, play backwards, stop.
enum Asura_GUIMenu_AnimatingImage_Message {
    ASURA_GUIMENU_ANIMIMAGE_NONE = 0,
    ASURA_GUIMENU_ANIMIMAGE_PLAY = 1,
    ASURA_GUIMENU_ANIMIMAGE_PLAY_BACKWARDS = 2,
    ASURA_GUIMENU_ANIMIMAGE_STOP = 3,
    ASURA_GUIMENU_ANIMIMAGE_END_OF_MESSAGES = 4
};

// Animating image frame: texture, screen rectangle, texture coords.
struct ANIMIMAGE_FRAME {
    ANIMIMAGE_FRAME() {}

    unsigned int uHashTextureName;
    Asura_String xTextureName;
    unsigned int uTexureID;
    Asura_Bounding_Rectangle xRect;
    Asura_GUIMenu_UV axUV[2];
};
typedef char AnimImageFrameSize[sizeof(ANIMIMAGE_FRAME) == 52 ? 1 : -1];

// Frame ID sequence with its own frame rate.
struct ANIMIMAGE_SEQUENCE {
    unsigned short uMaxNumberFrames;
    unsigned short uCurrentNumFrames;
    unsigned int *puSequenceFrameId;
    float fFPS;
};
typedef char AnimImageSequenceSize[sizeof(ANIMIMAGE_SEQUENCE) == 12 ? 1 : -1];

// Flips through up to eight image frames, playing one of four frame sequences with repeat counts and ping-pong or
// reversed playback.
class Asura_GUIMenu_Widget_AnimatingImage : public Asura_GUIMenu_Widget_Base {
public:
    Asura_GUIMenu_Widget_AnimatingImage();
    virtual ~Asura_GUIMenu_Widget_AnimatingImage();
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
    unsigned int AddFrame(unsigned int uTexID, float u0, float v0, float u1, float v1, Asura_Bounding_Rectangle xRect);
    unsigned int GetFrameCount() const;
    const ANIMIMAGE_FRAME *GetFrame(unsigned int uFrame) const;
    virtual bool AddToThisContainer(Asura_GUIMenu_Root *pxObject);
    float GetFPSScale();
    void SetFPSScale(float fFPSScale);
    inline void StartAnim(unsigned int uSequence, unsigned short uMode, unsigned short uRepeatCount);
    inline void StartAnimReversed(unsigned int uSequence, unsigned short uMode, unsigned short uRepeatCount);
    inline void StopAnim();
    void SetReverseDirection(bool bReverse);
    short GetAnimDirection();
    unsigned int CreateSequence(unsigned short uMaxNumFrames, float fFPS);
    inline bool DestroySequence(unsigned int uSequence);
    inline bool AddFrameToSequence(unsigned int uSequence, unsigned int uFrameID);
    inline bool IsValidAnimSequence(short iSequence) const;
    const ANIMIMAGE_SEQUENCE *GetSequence(short iSequence) const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uVersion);

protected:
    virtual void SetupDefaultElements();

protected:
    float m_fFPSScale;                                                       // 0xB0 playback speed multiplier
    float m_fTimeLapse;                                                      // 0xB4 time since the last frame step
    ANIMIMAGE_FRAME m_axFrameInfo[8];                                        // 0xB8
    unsigned int m_uFrameCount;                                              // 0x258
    ANIMIMAGE_SEQUENCE m_axAnimSequence[4];                                  // 0x25C
    unsigned int m_uCurrentFrame;                                            // 0x28C frame index within the current sequence
    unsigned short m_uAnimMode;                                              // 0x290
    short m_iPingPongDir;                                                    // 0x292 ping-pong direction, +1 or -1
    unsigned short m_uStoredRepeatCount;                                     // 0x294 repeat count a sequence starts with
    unsigned short m_uCurrentRepeatCount;                                    // 0x296 repeats left
    short m_iAnimDirection;                                                  // 0x298 +1 forwards, -1 reversed
    short m_iCurrentAnimSequence;                                            // 0x29A -1 when no sequence plays
};
typedef char AsuraGUIMenuWidget_AnimatingImageSize[sizeof(Asura_GUIMenu_Widget_AnimatingImage) == 668 ? 1 : -1];

#endif
