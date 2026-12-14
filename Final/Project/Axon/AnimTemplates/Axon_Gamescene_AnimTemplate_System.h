#ifndef AXON_ANIM_TEMPLATE_SYSTEM_H
#define AXON_ANIM_TEMPLATE_SYSTEM_H
#include "Axon_NativeSupport.h"
#include "Asura_StringView.h"
class Asura_Chunk_Stream;
// Gamescene animation templates: anims an AI actor plays at a gamescene node (static, looping, rigid with a
// movement offset, or fidgets chosen by weight), plus the system holding them.
// Template entry: anim and death anim, how it plays (loop, tween, backwards, mirror), next entry.
class Axon_Gamescene_AnimTemplate_Entry {
public:
    Axon_Gamescene_AnimTemplate_Entry()
    {
        m_uAnimHashID = 0;
        m_uAnimFilenameHashID = 0;
        m_uDeathAnimHashID = 0;
        m_uDeathAnimFilenameHashID = 0;
        m_pxNextEntry = 0;
        m_uAnimTemplateFlags = 0;
        m_bTween = true;
    }
    virtual ~Axon_Gamescene_AnimTemplate_Entry() {}
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);

    union {                                                         // 0x04
        struct {
            unsigned int m_bLoop : 1;
            unsigned int m_bTween : 1;
            unsigned int m_bBackwards : 1;
            unsigned int m_bLoopTimeInSeconds : 1;
            unsigned int m_xDeathType : 1;
            unsigned int m_bMirror : 1;
            unsigned int SpareBits : 26;
        };
        unsigned int m_uAnimTemplateFlags;
    };
    unsigned int m_uAnimHashID;                                     // 0x08
    unsigned int m_uAnimFilenameHashID;                             // 0x0C
    unsigned int m_uDeathAnimHashID;                                // 0x10
    unsigned int m_uDeathAnimFilenameHashID;                        // 0x14
    Axon_Gamescene_AnimTemplate_Entry *m_pxNextEntry;               // 0x18
};
typedef char AxonAnimTemplateEntrySize[sizeof(Axon_Gamescene_AnimTemplate_Entry) == 28 ? 1 : -1];

// Static-template entry: duration and optional fidget behaviour.
class Axon_Gamescene_StaticAnimTemplate_Entry : public Axon_Gamescene_AnimTemplate_Entry {
public:
    Axon_Gamescene_StaticAnimTemplate_Entry() : m_fDuration(0.0f), m_uFidgetBehaviourID(-1) {}
    virtual ~Axon_Gamescene_StaticAnimTemplate_Entry();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    unsigned int GetFidgetBehaviourID() const;
    float m_fDuration;                                              // 0x1C
private:
    unsigned int m_uFidgetBehaviourID;                              // 0x20
};
// Looping-template entry: how long it loops.
class Axon_Gamescene_LoopingAnimTemplate_Entry : public Axon_Gamescene_AnimTemplate_Entry {
public:
    Axon_Gamescene_LoopingAnimTemplate_Entry() : m_fDuration(0.0f) {}
    virtual ~Axon_Gamescene_LoopingAnimTemplate_Entry();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    float m_fDuration;                                              // 0x1C
};
// Rigid-template entry: position and orientation offset it moves the actor by.
class Axon_Gamescene_RigidAnimTemplate_Entry : public Axon_Gamescene_AnimTemplate_Entry {
public:
    Axon_Gamescene_RigidAnimTemplate_Entry();
    virtual ~Axon_Gamescene_RigidAnimTemplate_Entry();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    Asura_Matrix_3x3 m_xOrientationOffset;                          // 0x1C
    Asura_Vector_3 m_xPositionOffset;                               // 0x40
};
// Fidget entry: weight when a fidget is picked at random.
class Axon_Gamescene_FidgetAnimTemplate_Entry : public Axon_Gamescene_AnimTemplate_Entry {
public:
    // A fidget never loops.
    Axon_Gamescene_FidgetAnimTemplate_Entry() : m_fFidgetWeight(1.0f) { m_bLoop = false; }
    virtual ~Axon_Gamescene_FidgetAnimTemplate_Entry();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    float m_fFidgetWeight;                                          // 0x1C
};
typedef char AxonStaticAnimTemplateEntrySize[sizeof(Axon_Gamescene_StaticAnimTemplate_Entry) == 36 ? 1 : -1];
typedef char AxonRigidAnimTemplateEntrySize[sizeof(Axon_Gamescene_RigidAnimTemplate_Entry) == 76 ? 1 : -1];

// Animation template: type (0 static, 1 looping, 2 rigid, 3 fidget), unique ID, name, entry list.
class Axon_Gamescene_AnimTemplate {
public:
    Axon_Gamescene_AnimTemplate(const unsigned int uTemplateType, const char *szTemplateName = "")
        : m_uTemplateType(uTemplateType), m_uUniqueID(-1), m_xTemplateName(szTemplateName), m_pxFirstEntry(0) {}
    virtual ~Axon_Gamescene_AnimTemplate();
    void Empty();
    Axon_Gamescene_AnimTemplate_Entry *GetCurrentEntry(float fTime) const;
    virtual void GetMovementOffset(float fTime, Asura_Vector_3 &xPosOffset, Asura_Matrix_3x3 &xOriOffset) const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    unsigned int m_uTemplateType, m_uUniqueID;                      // 0x04, 0x08
    Asura_String m_xTemplateName;                                   // 0x0C
    Axon_Gamescene_AnimTemplate_Entry *m_pxFirstEntry;              // 0x18
};
// Static, looping, rigid and fidget templates. A fidget template picks a fidget by weight after a random delay.
class Axon_Gamescene_StaticAnimTemplate : public Axon_Gamescene_AnimTemplate {
public:
    Axon_Gamescene_StaticAnimTemplate();
    virtual ~Axon_Gamescene_StaticAnimTemplate();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
};
class Axon_Gamescene_LoopingAnimTemplate : public Axon_Gamescene_AnimTemplate {
public:
    Axon_Gamescene_LoopingAnimTemplate();
    virtual ~Axon_Gamescene_LoopingAnimTemplate();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
};
class Axon_Gamescene_RigidAnimTemplate : public Axon_Gamescene_AnimTemplate {
public:
    Axon_Gamescene_RigidAnimTemplate();
    virtual ~Axon_Gamescene_RigidAnimTemplate();
    virtual void GetMovementOffset(float fTime, Asura_Vector_3 &xPosOffset, Asura_Matrix_3x3 &xOriOffset) const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
};
class Axon_Gamescene_FidgetAnimTemplate : public Axon_Gamescene_AnimTemplate {
public:
    Axon_Gamescene_FidgetAnimTemplate();
    virtual ~Axon_Gamescene_FidgetAnimTemplate();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    Axon_Gamescene_FidgetAnimTemplate_Entry *ChooseFidget();
    float m_fMaxFidgetDelay, m_fMinFidgetDelay, m_fTotalWeighting;  // 0x1C, 0x20, 0x24
};
// Layout checks
typedef char AxonAnimTemplateSize[sizeof(Axon_Gamescene_AnimTemplate)==28?1:-1];
typedef char AxonFidgetTemplateSize[sizeof(Axon_Gamescene_FidgetAnimTemplate)==40?1:-1];
// Every animation template, looked up by index or unique ID.
class Axon_Gamescene_AnimTemplate_System {
    static unsigned int s_uNumberOfAnimTemplates;
    static Axon_Gamescene_AnimTemplate **s_ppxAnimTemplates;
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static float GetTimeForAnimSequence();
    static void AllocateAnimTemplatePointers(unsigned int count);
    static void SetAnimTemplatePointer(unsigned int index, Axon_Gamescene_AnimTemplate *value);
    static unsigned int GetIndexFromUniqueID(unsigned int uUniqueID);
    static Axon_Gamescene_AnimTemplate *GetAnimTemplate(unsigned int index);
};
#endif
