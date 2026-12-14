#ifndef ASURA_CUTSCENE_H
#define ASURA_CUTSCENE_H

// Cutscenes. Actors (cameras, camera targets, hierarchies, shapes) with their tracks and attachments, plus events,
// sound track and subtitles.
#include "Asura_StringView.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_NameList.h"
class Asura_Cutscene_Actor_Hierarchy;
class Asura_Cutscene_Track;
class Asura_Chunk_Actor;
class Asura_Chunk_Stream;
class Asura_Entity_Server;
class Asura_Physics_Object;

// Cutscene actor kinds.
enum Asura_Cutscene_Actor_Type {
    ACAT_Camera = 0,
    ACAT_CameraTarget = 1,
    ACAT_Hierarchy = 2,
    ACAT_Shape = 3
};

class Asura_Cutscene_Actor;
class Asura_Cutscene_Actor_Camera;
class Asura_Cutscene_Event;
class Asura_Chunk_Cutscene;
class Asura_Collision_Object;
class Asura_Collision_Box;
class Asura_Animation;
class Asura_Bounding_Rectangle;

// Cutscene profiling counters (triangle counts, frame rates).
class ProfileData {
public:
    bool bProfiling;          // 0x00
    unsigned int uTotalTris;  // 0x04
    unsigned int uMaxTris;    // 0x08
    float fMinFPS;            // 0x0C
    float fFPSSum;            // 0x10
    unsigned int uNumSamples; // 0x14
};

//-----------------------------------------------------------------------------
// Purpose: One cutscene.
//-----------------------------------------------------------------------------
// Holds actors and events, sound track, the skins and anims it loads, timer, start / end times, subtitles, active
// camera and the end-of-cutscene message block. Projects derive their own cutscene types from it.
class Asura_Cutscene {
public:
    Asura_Cutscene(const Asura_String &name);
    virtual ~Asura_Cutscene();
    virtual void PreDestructionCleanup();
    virtual void Initialise();
    virtual void Finish();
    virtual void SkipToEndOfCutscene();
    virtual float GetVolume() const { return 1.0f; }
    virtual void PerformEndOfCutsceneTasks();
    virtual void Update(float fFrameTime);
    virtual void Render();
    virtual void RenderShadows();
    virtual void RenderSubtitle(const wchar_t *wszText, float fAlpha) const;
    virtual bool ShouldRenderWidescreenBars() const;
    virtual bool IsAllowedToPlay() const { return true; }
    virtual bool ShouldUseSoundTrack() const { return UseSoundTrack; }
    virtual int GetCutsceneType() const { return 0; }
    virtual void SetProfiling(bool bProfiling);
    virtual void LoadFromChunk(Asura_Chunk_Cutscene *chunk, int fileHandle);
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual int GetChunkSize();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void LocaliseSoundName(const char *pcName, char *pcResult, unsigned int uResultSize) const;
protected:
    virtual bool CutsceneSoundTrackIsExclusive() const { return true; }

public:
    void AdvanceToTime(float time);
    void SetSubtitle(unsigned int uSubtitleHash, float fEndTime);
    void RenderSubtitles();
    bool ControlsCamera() const;
    bool WouldCutsceneBePlayingAtThisTime(float fTime) const;
    void SendAllMessages();
    Asura_Cutscene_Actor *FindCutsceneActor(unsigned int uGuid);
    Asura_Cutscene_Actor *GetActorByName(const char *pszName);
    bool SetActiveCamera(Asura_Cutscene_Actor_Camera *pxActor);
    bool SetActiveCameraByHash(unsigned int uHash);
    void SetCutsceneEndTimeFromRealTimeDuration(float fDuration);
    static Asura_Cutscene *AllocateCutscene(int iCutsceneType, const Asura_String &xName);
    static Asura_Cutscene *Project_AllocateCutscene(int iType, const Asura_String &xName);
    static float Project_GetDefaultInitialFOV();
    // Camera actor count (counted on first ask), sound-track volume update, subtitle rectangle.
    unsigned int GetNumberOfCameras() const;
    void UpdateVolume(bool bForceUpdate);
    static void GetSubtitleRect(Asura_Bounding_Rectangle &xRect);
    static bool ToolsPlayback; // set while the cutscene is played from the tools

    Asura_String CutsceneName;                      // 0x04
    Asura_String CutsceneDirectory;                 // 0x10
    int NumberOfActors;                             // 0x1C
    Asura_Cutscene_Actor **Actors;                  // 0x20
    int NumberOfEvents;                             // 0x24
    Asura_Cutscene_Event **Events;                  // 0x28
    Asura_String SoundTrackName;                    // 0x2C
    int SoundTrackHandle;                           // 0x38
    float m_fSoundTrackVolume;                      // 0x3C
    float m_fCutsceneStartTime;                     // 0x40
    float CutsceneEndTime;                          // 0x44
    int m_iCutsceneFlags;                           // 0x48
    bool PlaysOnServer;                             // 0x4C
    unsigned short m_usEndCutsceneMessageBlock;     // 0x4E
    Asura_NameList SkinNames;                       // 0x50
    Asura_NameList SkinFileNames;                   // 0x5C
    Asura_NameList AnimationNames;                  // 0x68
    Asura_NameList AnimationFileNames;              // 0x74
    bool Playing;                                   // 0x80
    bool m_bHasEverPlayed;                          // 0x81
    float Timer;                                    // 0x84
    bool UseSoundTrack;                             // 0x88
    bool HadAnUpdate;                               // 0x89
    unsigned int m_uSubtitleHash;                   // 0x8C
    float m_fSubtitleStartTime;                     // 0x90
    float m_fSubtitleEndTime;                       // 0x94
    bool m_bWaitingForSoundTrack;                   // 0x98
    bool m_bAdvancingToTime;                        // 0x99
    bool m_bSkipMessagesAfterLoad;                  // 0x9A
    unsigned int m_uEnabledEvents;                  // 0x9C
    Asura_Cutscene_Actor_Camera *m_pxActiveCamera;  // 0xA0
    Asura_Vector_3 Position;                        // 0xA4
protected:
    ProfileData *m_pxProfileData;                   // 0xB0
private:
    int m_iNumberOfCameras;                         // 0xB4
    float m_fCurrentVolume;                         // 0xB8
};

// Cutscene actor: type, name, GUID (plus the GUID of the entity it replaces), tracks, position and orientation, and
// an optional dynamic object.
class Asura_Cutscene_Actor {
public:
    Asura_Cutscene_Actor(Asura_Cutscene *pxCutscene, int iType);
    virtual ~Asura_Cutscene_Actor();
    virtual void PreDestructionCleanup() {}
    virtual bool IsCollisionsSupported() const { return Type == ACAT_Hierarchy; }
    virtual void Initialise();
    virtual void InitialiseAttachments() {}
    virtual void Finish();
    virtual void Update(float fFrameTime);
    virtual void Render() {}
    virtual void RenderShadow() {}
    virtual void LoadFiles() {}
    virtual bool IsHierarchyActor() const { return false; }
    virtual bool IsCamera() const { return Type == ACAT_Camera; }
    virtual bool IsCameraTarget() const { return Type == ACAT_CameraTarget; }
    virtual unsigned int GetDefaultTrackFlags() const { return 0; }
    virtual int GetAnimationFlagsForLastFrame() const { return 0; }
    virtual void GetSoundPosition(Asura_Vector_3 &xPosition) const { xPosition = Position; }
    virtual void UpdateOrientation();
    virtual bool LoadAnimFile(const Asura_String &xAnimName, Asura_String &xAnimFileName);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_Actor *chunk, int fileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void NotifyDestruction(const Asura_Entity_Server *pxEntity) {}
    virtual bool SetCollisionObject() { return false; }
    float GetLastPointTime() const;
    void HideEntityToReplace(bool bHide);
    static Asura_Cutscene_Actor *AllocateActor(int iActorType, bool bServer, Asura_Cutscene *pxCutscene);
    static Asura_Cutscene_Actor *Project_AllocateActor(int iType, bool bFlag, Asura_Cutscene *pxCutscene);

    int Type;                                // 0x04
    Asura_String ActorName;                  // 0x08
    unsigned int m_uActorFlags;              // 0x14
    unsigned int m_uGuid;                    // 0x18
    unsigned int m_uGuidToReplace;           // 0x1C
    int NumberOfTracks;                      // 0x20
    Asura_Cutscene_Track **Tracks;           // 0x24
    Asura_Cutscene *Cutscene;                // 0x28
    int CurrentTrack;                        // 0x2C
    float m_fTrackTimer;                     // 0x30
    bool m_bTryToHideEntityAgain;            // 0x34
    Asura_Vector_3 Position;                 // 0x38
    Asura_Matrix_3x3 Orientation;            // 0x44
    bool m_bAttached;                        // 0x68
    Asura_Physics_Object *m_pxDynamicObject; // 0x6C
};

class Asura_Cutscene_Attachment;

// Skinned-model cutscene actor: skin, anim, texture, attachments, collision object. The anim calls are implemented by
// the client hierarchy actor.
class Asura_Cutscene_Actor_Hierarchy : public Asura_Cutscene_Actor {
public:
    Asura_Cutscene_Actor_Hierarchy(Asura_Cutscene *pxCutscene, Asura_Cutscene_Actor_Type eType)
        : Asura_Cutscene_Actor(pxCutscene, eType)
    {
        SkinID = -1;
        AnimID = -1;
        m_iAnimationFlags = 0;
        m_fAnimationDelay = 0.0f;
        m_uHierarchyFlags = 1;
        m_uTextureHash = 0;
        m_iNumberOfAttachments = 0;
        m_ppxAttachments = 0;
        m_bIgnoreAnimMovement = false;
        m_pxCollisionObject = 0;
    }
    virtual ~Asura_Cutscene_Actor_Hierarchy();
    virtual void PreDestructionCleanup();
    virtual void Initialise();
    virtual void Finish();
    virtual void Update(float frameTime);
    virtual void LoadFiles();
    virtual bool IsHierarchyActor() const { return true; }
    virtual bool LoadAnimFile(const Asura_String &animName, Asura_String &animFileName);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&chunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_Actor *chunk, int fileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool SetCollisionObject();
    virtual Asura_Animation *GetAnimation() { return 0; }
    virtual Asura_Animation *GetAnimation() const { return 0; }
    virtual void UpdateAnimTimers() {}
    virtual void ChangeAnimation(int iAnimID, float fBlendTime, int iFlags, float fStartTime) = 0;
    virtual void ChangeAnimation(unsigned int uAnimHash, float fBlendTime, int iFlags, float fStartTime) = 0;
    virtual void PlayAnimationToPos(int iAnimID, float fBlendTime, float fStartPos, float fEndPos, int iFlags,
                                    float fStartTime) = 0;
    virtual int PlaySecondaryAnimation(int iAnimID, float fBlendTime, int iFlags, float fStartTime, float fWeight,
                                       bool bFlag) = 0;
    virtual int PlaySecondaryAnimationToPos(int iAnimID, float fBlendTime, float fStartPos, float fEndPos, int iFlags,
                                            float fStartTime, float fWeight, bool bFlag) = 0;
    virtual void RemoveSecondaryAnimation(int iHandle) = 0;
    virtual void ChangeTextureAnimation(int iAnimID, float fTime, unsigned int uFlags) = 0;
    void ActivateAttachment(unsigned int uID, bool bActivate);

    Asura_Collision_Box *m_pxCollisionObject;       // 0x70
    int SkinID;                                     // 0x74
    int AnimID;                                     // 0x78
    int m_iAnimationFlags;                          // 0x7C
    float m_fAnimationDelay;                        // 0x80
    unsigned int m_uHierarchyFlags;                 // 0x84
    unsigned int m_uTextureHash;                    // 0x88
    int m_iNumberOfAttachments;                     // 0x8C
    Asura_Cutscene_Attachment **m_ppxAttachments;   // 0x90
    bool m_bIgnoreAnimMovement;                     // 0x94
};


// Layout checks
typedef char AsuraCutsceneSize[sizeof(Asura_Cutscene) == 188 ? 1 : -1];
typedef char AsuraCutsceneActorSize[sizeof(Asura_Cutscene_Actor) == 112 ? 1 : -1];
typedef char AsuraCutsceneActorHierarchySize[sizeof(Asura_Cutscene_Actor_Hierarchy) == 152 ? 1 : -1];

#endif
