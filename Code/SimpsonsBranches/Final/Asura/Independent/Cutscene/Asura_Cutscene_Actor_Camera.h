#ifndef ASURA_CUTSCENE_ACTOR_CAMERA_H
#define ASURA_CUTSCENE_ACTOR_CAMERA_H

// The cutscene camera actor.
#include "Asura_Cutscene.h"

class Asura_Hierarchy_Anim;

// Cutscene camera. Target actor, FOV, optional camera anim, hand-held shake (frequency, pitch, yaw, roll, scales).
class Asura_Cutscene_Actor_Camera : public Asura_Cutscene_Actor {
public:
    Asura_Cutscene_Actor_Camera(Asura_Cutscene *pxCutscene)
        : Asura_Cutscene_Actor(pxCutscene, ACAT_Camera), Target(0), m_pxAnim(0)
    {
        m_fInitialFOV = Asura_Cutscene::Project_GetDefaultInitialFOV();
        m_bHandheldCamera = false;
        m_fHandheldFrequency = 4.0f;
        m_fHandheldPitch = 0.1f;
        m_fHandheldYaw = 0.1f;
        m_fHandheldRoll = 0.05f;
        m_fHandheldSpeedScale = 1.0f;
        m_fHandheldMinScale = 0.2f;
    }
    virtual ~Asura_Cutscene_Actor_Camera() {}
    virtual void Initialise();
    virtual void Update(float fFrameTime);
    virtual unsigned int GetDefaultTrackFlags() const;
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_Actor *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void ChangeAnimation(int iAnimID, float fTime, int iFlags);
    void SetCameraTarget(const char *pcTargetName);

    bool m_bHandheldCamera;                            // 0x70
    float m_fHandheldFrequency;                        // 0x74
    float m_fHandheldPitch;                            // 0x78
    float m_fHandheldYaw;                              // 0x7C
    float m_fHandheldRoll;                             // 0x80
    float m_fHandheldSpeedScale;                       // 0x84
    float m_fHandheldMinScale;                         // 0x88
    friend class Asura_Cutscene_Event_FieldOfView;
protected:
    Asura_String m_xTargetName;                        // 0x8C
    float m_fInitialFOV;                               // 0x98
    Asura_Cutscene_Actor *Target;                      // 0x9C
    Asura_Hierarchy_Anim *m_pxAnim;                    // 0xA0
    float m_fAnimTimer;                                // 0xA4
    float m_fLastAnimUpdateTime;                       // 0xA8
    int m_iAnimationFlags;                             // 0xAC
    float m_fCurrentFOV;                               // 0xB0
};

#endif
