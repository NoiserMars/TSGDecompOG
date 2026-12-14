#ifndef ASURA_CUTSCENE_ATTACHMENT_H
#define ASURA_CUTSCENE_ATTACHMENT_H

// Cutscene attachments, carried by a hierarchy actor at one of its markers and switched on / off as the cutscene
// plays. Kinds: hierarchy, shape, another actor, entity, corona, particle effect.
#include "Asura_Cutscene.h"
#include "Asura_Animation.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Guid.h"

class Asura_Chunk_CutsceneAttachment;
class Asura_AnimationAttachment_Corona;

enum Asura_Cutscene_Attachment_Type {
    AsuraCutsceneAttachment_Hierarchy = 0,
    AsuraCutsceneAttachment_Shape = 1,
    AsuraCutsceneAttachment_Actor = 2,
    AsuraCutsceneAttachment_Entity = 3,
    AsuraCutsceneAttachment_Corona = 4,
    AsuraCutsceneAttachment_PFX = 5,
    AsuraCutsceneAttachment_FirstProjectSpecific = 1000
};

// Attachment on a hierarchy actor's marker, with its own anim. Can be activated / deactivated during the cutscene.
class Asura_Cutscene_Attachment {
public:
    Asura_Cutscene_Attachment(Asura_Cutscene_Actor_Hierarchy *pxActor)
    {
        m_pxActor = pxActor;
        m_uFlags = 1;
        m_bActive = false;
        m_uID = 0;
        m_pxAnimation = 0;
    }
    virtual ~Asura_Cutscene_Attachment();
    virtual int GetType() const = 0;
    virtual void Initialise();
    virtual void Finish();
    virtual void Update(float fFrameTime) {}
    virtual void Render() {}
    virtual void RenderShadow() {}
    virtual void PreDestructionCleanup() {}
    void Activate(bool bActive);
    bool IsActive() const { return m_bActive; }
    virtual void InvalidateBonesUpdateFrameStamp() {}
    static Asura_Cutscene_Attachment *AllocateAttachment(Asura_Cutscene_Actor_Hierarchy *pxActor, int iType);
    Asura_Cutscene *GetCutscene() { return m_pxActor->Cutscene; }
    bool GetPosition(Asura_Vector_3 &xPosition, Asura_Matrix_3x3 &xOrientation);
    unsigned int GetID() const { return m_uID; }
    bool IsPlayingOnServer() { return GetCutscene()->PlaysOnServer; }
    Asura_Animation *GetAnimation() { return m_pxAnimation; }
    const Asura_Animation *GetAnimation() const { return m_pxAnimation; }
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
protected:
    virtual void HandleActiveStatusChange();
private:
    static Asura_Cutscene_Attachment *Project_AllocateAttachment(Asura_Cutscene_Actor_Hierarchy *pxActor, int iType);

protected:
    Asura_Cutscene_Actor_Hierarchy *m_pxActor;      // 0x04
public:
    Asura_String m_xMarkerName;                     // 0x08
protected:
    unsigned int m_uFlags;                          // 0x14
    Asura_String m_xName;                           // 0x18
    unsigned int m_uID;                             // 0x24
    bool m_bActive;                                 // 0x28
    Asura_Animation *m_pxAnimation;                 // 0x2C
};

// World pos of the attachment's marker: its place on the actor's anim, moved by the actor.
inline bool Asura_Cutscene_Attachment::GetPosition(Asura_Vector_3 &xPos, Asura_Matrix_3x3 &xMat)
{
    Asura_Animation *pxAnimation = m_pxActor->GetAnimation();
    if (!pxAnimation)
        return false;
    if (m_xMarkerName.IsNull())
        return false;
    Asura_Vector_3 xMarkerPosition;
    Asura_Matrix_3x3 xMarkerOrientation;
    if (!pxAnimation->GetMarkerLocation(m_xMarkerName.GetString(), &xMarkerPosition, &xMarkerOrientation, false, -1))
        return false;
    xPos = m_pxActor->Position + xMarkerPosition * m_pxActor->Orientation;
    xMat = m_pxActor->Orientation * xMarkerOrientation;
    return true;
}

// Skinned model with its own anim, linked to the actor's marker while active.
class Asura_Cutscene_Attachment_Hierarchy : public Asura_Cutscene_Attachment {
public:
    Asura_Cutscene_Attachment_Hierarchy(Asura_Cutscene_Actor_Hierarchy *pxActor)
        : Asura_Cutscene_Attachment(pxActor), m_iSkinID(-1), m_iAnimID(-1)
    {
    }
    virtual ~Asura_Cutscene_Attachment_Hierarchy();
    virtual int GetType() const { return AsuraCutsceneAttachment_Hierarchy; }
    virtual void Initialise();
    virtual void Finish();
    virtual void PreDestructionCleanup();
    virtual void InvalidateBonesUpdateFrameStamp();
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
protected:
    virtual void HandleActiveStatusChange();

    int m_iSkinID;                                  // 0x30
    int m_iAnimID;                                  // 0x34
};

// Shape drawn at the actor's marker while active.
class Asura_Cutscene_Attachment_Shape : public Asura_Cutscene_Attachment {
public:
    Asura_Cutscene_Attachment_Shape(Asura_Cutscene_Actor_Hierarchy *pxActor) : Asura_Cutscene_Attachment(pxActor) {}
    virtual ~Asura_Cutscene_Attachment_Shape();
    virtual void Initialise();
    virtual int GetType() const { return AsuraCutsceneAttachment_Shape; }
    virtual void Render();
    virtual void RenderShadow();
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
protected:
    virtual void HandleActiveStatusChange();

    Asura_Shape_Instance m_xShapeInstance;          // 0x30
};

// Another cutscene actor carried at the marker. Follows the marker, drawn through the attachment.
class Asura_Cutscene_Attachment_Actor : public Asura_Cutscene_Attachment {
public:
    Asura_Cutscene_Attachment_Actor(Asura_Cutscene_Actor_Hierarchy *pxActor)
        : Asura_Cutscene_Attachment(pxActor), m_pxAttachedActor(0)
    {
    }
    virtual int GetType() const { return AsuraCutsceneAttachment_Actor; }
    virtual void Initialise();
    virtual void Update(float fFrameTime);
    virtual void Render();
    virtual void RenderShadow();
    Asura_Cutscene_Actor *GetActor() const { return m_pxAttachedActor; }
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
protected:
    virtual void HandleActiveStatusChange();

    Asura_String m_xAttachedActorName;              // 0x30
    Asura_Cutscene_Actor *m_pxAttachedActor;        // 0x3C
};

// Client entity (light, particle effect or sound) the cutscene switches on / off and moves to the marker.
class Asura_Cutscene_Attachment_Entity : public Asura_Cutscene_Attachment {
public:
    Asura_Cutscene_Attachment_Entity(Asura_Cutscene_Actor_Hierarchy *pxActor)
        : Asura_Cutscene_Attachment(pxActor), m_xLastPosition(0.0f, 0.0f, 0.0f), m_uEntityGUID(ASURA_GUID_UNREGISTERED),
          m_usEntityClassification(0), m_bHasUpdated(false)
    {
    }
    virtual int GetType() const { return AsuraCutsceneAttachment_Entity; }
    virtual void Render();
    virtual void Initialise();
    virtual void Finish();
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    static void ActivateEntity(unsigned int uGUID, unsigned short usClassification, bool bActivate,
                               bool bIgnoreModuleLinking);
    static bool MoveEntity(unsigned int uGuid, unsigned short usClassification, const Asura_Vector_3 &xPosition,
                           const Asura_Matrix_3x3 &xOrientation, const Asura_Vector_3 *pxVelocity, bool bTeleport);
protected:
    virtual void HandleActiveStatusChange();
    void UpdatePosition();

    Asura_Vector_3 m_xLastPosition;                 // 0x30
    unsigned int m_uEntityGUID;                     // 0x3C
    unsigned short m_usEntityClassification;       // 0x40
    bool m_bHasUpdated;                             // 0x42
};

// Corona drawn at the marker while active.
class Asura_Cutscene_Attachment_Corona : public Asura_Cutscene_Attachment {
public:
    Asura_Cutscene_Attachment_Corona(Asura_Cutscene_Actor_Hierarchy *pxActor)
        : Asura_Cutscene_Attachment(pxActor), m_fRed(0.5f), m_fGreen(0.5f), m_fBlue(0.5f), m_fSize(0.25f),
          m_uCoronaFlags(1), m_iTextureID(-1), m_iTextureIDForSave(-1), m_pxAnimationAttachment(0)
    {
    }
    virtual int GetType() const { return AsuraCutsceneAttachment_Corona; }
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
protected:
    virtual void HandleActiveStatusChange();

    float m_fRed;                                   // 0x30
    float m_fGreen;                                 // 0x34
    float m_fBlue;                                  // 0x38
    float m_fSize;                                  // 0x3C
    unsigned int m_uCoronaFlags;                    // 0x40
    int m_iTextureID;                               // 0x44
    int m_iTextureIDForSave;                        // 0x48
    Asura_AnimationAttachment_Corona *m_pxAnimationAttachment; // 0x4C
};

// Particle effect started at the marker when the attachment goes active; follows the marker.
class Asura_Cutscene_Attachment_PFX : public Asura_Cutscene_Attachment {
public:
    Asura_Cutscene_Attachment_PFX(Asura_Cutscene_Actor_Hierarchy *pxActor)
        : Asura_Cutscene_Attachment(pxActor), m_uEffectTemplateHash(0), m_iEffectID(0), m_bHasUpdatedPosition(false)
    {
    }
    virtual int GetType() const { return AsuraCutsceneAttachment_PFX; }
    virtual void Finish();
    virtual void Update(float fFrameTime);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
protected:
    virtual void HandleActiveStatusChange();
    void UpdatePosition();

    unsigned int m_uEffectTemplateHash;             // 0x30
    int m_iEffectID;                                // 0x34
    bool m_bHasUpdatedPosition;                     // 0x38
};

typedef char AsuraCutsceneAttachmentSize[sizeof(Asura_Cutscene_Attachment) == 48 ? 1 : -1];
typedef char AsuraCutsceneAttachmentHierarchySize[sizeof(Asura_Cutscene_Attachment_Hierarchy) == 56 ? 1 : -1];
typedef char AsuraCutsceneAttachmentShapeSize[sizeof(Asura_Cutscene_Attachment_Shape) == 200 ? 1 : -1];
typedef char AsuraCutsceneAttachmentActorSize[sizeof(Asura_Cutscene_Attachment_Actor) == 64 ? 1 : -1];
typedef char AsuraCutsceneAttachmentEntitySize[sizeof(Asura_Cutscene_Attachment_Entity) == 68 ? 1 : -1];
typedef char AsuraCutsceneAttachmentCoronaSize[sizeof(Asura_Cutscene_Attachment_Corona) == 80 ? 1 : -1];
typedef char AsuraCutsceneAttachmentPFXSize[sizeof(Asura_Cutscene_Attachment_PFX) == 60 ? 1 : -1];

#endif
