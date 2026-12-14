#ifndef ASURA_CUTSCENE_EVENT_H
#define ASURA_CUTSCENE_EVENT_H

// Cutscene events, triggered at a given time: anim changes, time scale, FOV, messages, loops, attachments, beams,
// fades, depth of field, subtitles, sounds, camera changes.
#include "Asura_StringView.h"
#include "Asura_Vector_3.h"
#include "Asura_Beam.h"

class Asura_Cutscene;
class Asura_Cutscene_Actor;
class Asura_Chunk_CutsceneEvent;
class Asura_Chunk_Stream;

// Event types. These are the engine's; project events start at ACET_FirstProjectSpecific.
enum Asura_Cutscene_Event_Type {
    ACET_AnimationChange = 0,
    ACET_TimeScale = 1,
    ACET_FieldOfView = 2,
    ACET_SecondaryAnimation = 3,
    ACET_Trigger = 4,
    ACET_LoopBack = 5,
    ACET_ActivateAttachment = 6,
    ACET_DeactivateAttachment = 7,
    ACET_NextScriptLine = 8,
    ACET_Beam = 9,
    ACET_Fade = 10,
    ACET_ReactivateAttachment = 11,
    ACET_DepthOfField = 12,
    ACET_TemplateWrapper = 13,
    ACET_TextureAnimation = 14,
    ACET_Subtitle = 15,
    ACET_Sound = 16,
    ACET_ChangeCamera = 17,
    ACET_ChangeCameraTarget = 18,
    ACET_AttachmentControl = 19,
    ACET_Hide = 20,
    ACET_Unhide = 21,
    ACET_ChangeCameraShake = 22,
    ACET_SetAlpha = 23,
    ACET_ChangePlayerCameraControl = 24,
    ACET_GUIMenu = 25,
    ACET_ConsoleVar = 26,
    ACET_HDRSettings = 27,
    ACET_FirstProjectSpecific = 1000
};

//-----------------------------------------------------------------------------
// Purpose: One cutscene event.
//-----------------------------------------------------------------------------
// Type, trigger time, target actor, parent event, anim flag, and the enable ID that switches it on or off.
class Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event(int iType, Asura_Cutscene *pxCutscene);
    virtual ~Asura_Cutscene_Event() {}
    virtual void PreDestructionCleanup(Asura_Cutscene *pxCutscene) {}
    virtual void Initialise();
    virtual void Finish() {}
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual void UpdateAfterTrigger(Asura_Cutscene *pxCutscene);
    virtual void LoadFiles() {}
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *chunk, int fileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    void Update(Asura_Cutscene *pxCutscene);
    bool HasBeenTriggered() const { return m_bTriggered; }
    bool IsTimeToTrigger(float fTime);
    bool IsEnabled() const;
    static Asura_Cutscene_Event *AllocateEvent(int iEventType, Asura_Cutscene *pxCutscene);
    static Asura_Cutscene_Event *Project_AllocateEvent(int iEventType, Asura_Cutscene *pxCutscene);

    Asura_Cutscene *m_pxCutscene;                      // 0x04
    int m_iType;                                       // 0x08
    float m_fTriggerTime;                              // 0x0C
    Asura_Cutscene_Actor *m_pxTargetActor;             // 0x10
    Asura_String m_xTargetActorName;                   // 0x14
    int m_iParentEventIndex;                           // 0x20
    int m_iAnimationFlag;                              // 0x24
    Asura_Cutscene_Actor *m_pxAnimationFlagActor;      // 0x28
    Asura_String m_xAnimationFlagActorName;            // 0x2C
    int m_iEnableID;                                   // 0x38
    union {                                            // 0x3C
        unsigned int m_uEventFlags;
        struct {
            unsigned int m_bIgnoreWhenAdvancingToTime : 1;
            unsigned int m_bDisabled : 1;
        };
    };
    bool m_bTriggered;                                 // 0x40
    float m_fNextTriggerTime;                          // 0x44
};
typedef char AsuraCutsceneEventSize[sizeof(Asura_Cutscene_Event) == 72 ? 1 : -1];

// Plays an anim on the target actor. A hierarchy blends to it (or plays part of it); a camera starts its camera anim.
class Asura_Cutscene_Event_AnimationChange : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_AnimationChange(Asura_Cutscene *_Cutscene);
    virtual void PreDestructionCleanup(Asura_Cutscene *cutscene);
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual void LoadFiles();
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *chunk, int fileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    int m_iAnimationIndex;                             // 0x48
    int m_iAnimationFlags;                             // 0x4C
    float m_fTweenDuration;                            // 0x50
    float m_fStartTimer;                               // 0x54
    float m_fEndTimer;                                 // 0x58
};

// Weighted secondary anim on a hierarchy actor, removed after its duration.
class Asura_Cutscene_Event_SecondaryAnimation : public Asura_Cutscene_Event_AnimationChange {
public:
    Asura_Cutscene_Event_SecondaryAnimation(Asura_Cutscene *_Cutscene);
    virtual void Initialise();
    virtual void Finish();
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual void UpdateAfterTrigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    float m_fWeight;                                   // 0x5C
    float m_fDuration;                                 // 0x60
    int m_iAnimHandle;                                 // 0x64
};

// Starts a texture anim sequence on the target actor.
class Asura_Cutscene_Event_TextureAnimation : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_TextureAnimation(Asura_Cutscene *pxCutscene);
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    int m_iSequence;                                   // 0x48
    float m_fSpeed;                                    // 0x4C
    unsigned int m_uTextureAnimFlags;                  // 0x50
};

// Changes the game time scale; remembers the pre-cutscene one.
class Asura_Cutscene_Event_TimeScale : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_TimeScale(Asura_Cutscene *pxCutscene);
    virtual void Initialise();
    virtual void Finish();
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    float m_fTimeScale;                                // 0x48
    float m_fPreCutsceneTimeScale;                     // 0x4C
};
typedef char AsuraCutsceneEventTimeScaleSize[sizeof(Asura_Cutscene_Event_TimeScale) == 80 ? 1 : -1];

// Blends the FOV of the target camera (or all cameras) to a final value over a duration.
class Asura_Cutscene_Event_FieldOfView : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_FieldOfView(Asura_Cutscene *pxCutscene);
    virtual void Trigger(Asura_Cutscene *cutscene);
    virtual void UpdateAfterTrigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    float m_fDuration;                                 // 0x48
    float m_fFinalFOV;                                 // 0x4C
    float m_fInitialFOV;                               // 0x50
    bool m_bFinished;                                  // 0x54
};

// Sends a static message block when triggered.
class Asura_Cutscene_Event_Trigger : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_Trigger(Asura_Cutscene *pxCutscene);
    virtual void PreDestructionCleanup(Asura_Cutscene *pxCutscene);
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    unsigned short m_sMessageBlock;                    // 0x48
};

// Loops the cutscene (or one actor's events) back by N seconds or to another event.
class Asura_Cutscene_Event_LoopBack : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_LoopBack(Asura_Cutscene *pxCutscene);
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *chunk, int fileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    float m_fNumSecondsToLoopBack;                     // 0x48
    int m_iEventToLoopBackTo;                          // 0x4C
};

// Activate / deactivate / restart one attachment of a hierarchy actor; the event type picks which.
class Asura_Cutscene_Event_Attachment : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_Attachment(int iType, Asura_Cutscene *pxCutscene);
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    unsigned int m_uAttachmentID;                      // 0x48
};

// Attachment control entry: attachment + what to do with it.
class Asura_Cutscene_Event_AttachmentControl_Attachment {
public:
    enum Asura_Cutscene_AttachmentControlType {
        ACT_None,
        ACT_Activate,
        ACT_Deactivate,
        ACT_Restart
    };
    unsigned int m_uID;                                // 0x00
    unsigned int m_uType;                              // 0x04
};

// Activate / deactivate / restart a list of attachments of a hierarchy actor.
class Asura_Cutscene_Event_AttachmentControl : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_AttachmentControl(Asura_Cutscene *pxCutscene);
    virtual ~Asura_Cutscene_Event_AttachmentControl();
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    unsigned int m_uNumAttachments;                                     // 0x48
    Asura_Cutscene_Event_AttachmentControl_Attachment *m_pxAttachments; // 0x4C
};

// Point where the cutscene moves on to its next script line.
class Asura_Cutscene_Event_NextScriptLine : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_NextScriptLine(Asura_Cutscene *pxCutscene);
    virtual void Trigger(Asura_Cutscene *pxCutscene);
};

// Cutscene beam positions, duration and template.
class Asura_Cutscene_BeamParameters {
public:
    Asura_Vector_3 m_xInitialPosition;                 // 0x00
    Asura_Vector_3 m_xEndPosition;                     // 0x0C
    float m_fDuration;                                 // 0x18
    Asura_Beam_Template m_xTemplate;                   // 0x1C
};

// Creates a beam for a duration and advances it with cutscene time.
class Asura_Cutscene_Event_Beam : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_Beam(Asura_Cutscene *pxCutscene);
    virtual void Finish();
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual void UpdateAfterTrigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    Asura_Cutscene_BeamParameters m_xParam;            // 0x48
    unsigned int m_uBeamID;                            // 0xC0
    float m_fLastTimer;                                // 0xC4
};
typedef char AsuraCutsceneEventBeamSize[sizeof(Asura_Cutscene_Event_Beam) == 200 ? 1 : -1];

// Screen fade to or from a colour.
class Asura_Cutscene_Event_Fade : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_Fade(Asura_Cutscene *pxCutscene);
    virtual void Finish();
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    float m_fRed;                                      // 0x48
    float m_fGreen;                                    // 0x4C
    float m_fBlue;                                     // 0x50
    float m_fDuration;                                 // 0x54
    unsigned int m_uFlags;                             // 0x58
};

// Sets the depth-of-field distances (around the target actor if any); the pre-cutscene ones come back when it
// finishes.
class Asura_Cutscene_Event_DepthOfField : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_DepthOfField(Asura_Cutscene *pxCutscene);
    virtual void Initialise();
    virtual void Finish();
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    float m_fDistInFront;                              // 0x48
    float m_fDistBehind;                               // 0x4C
    float m_fPreCutscene_NearZ;                        // 0x50
    float m_fPreCutscene_FarZ;                         // 0x54
    float m_fPreCutscene_DistInFront;                  // 0x58
    float m_fPreCutscene_DistBehind;                   // 0x5C
    unsigned int m_uPreCutscene_Guid;                  // 0x60
};
typedef char AsuraCutsceneEventDepthOfFieldSize[sizeof(Asura_Cutscene_Event_DepthOfField) == 100 ? 1 : -1];

// Plain event, used by the event templates.
class Asura_Cutscene_Event_TemplateWrapper : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_TemplateWrapper(Asura_Cutscene *pxCutscene) : Asura_Cutscene_Event(13, pxCutscene) {}
};

// Shows a subtitle until the next subtitle event, or for its own duration.
class Asura_Cutscene_Event_Subtitle : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_Subtitle(Asura_Cutscene *pxCutscene);
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    unsigned int m_uTextHash;                          // 0x48
    float m_fDuration;                                 // 0x4C
};

// Plays a named sound.
class Asura_Cutscene_Event_Sound : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_Sound(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    Asura_String m_xSoundName;                         // 0x48
};

// Makes the target camera the active one.
class Asura_Cutscene_Event_ChangeCamera : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_ChangeCamera(Asura_Cutscene *pxCutscene);
    virtual void Trigger(Asura_Cutscene *pxCutscene);
};

// Points the target camera at another actor, by name.
class Asura_Cutscene_Event_ChangeCameraTarget : public Asura_Cutscene_Event {
public:
    Asura_Cutscene_Event_ChangeCameraTarget(Asura_Cutscene *pxCutscene);
    virtual void Trigger(Asura_Cutscene *pxCutscene);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    Asura_String m_xCameraTargetName;                  // 0x48
};

#endif
