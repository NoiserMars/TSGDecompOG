#ifndef ASURA_SERVERENTITY_LIFT_H
#define ASURA_SERVERENTITY_LIFT_H
#include "Asura_Attractor_EntityViews.h"
#include "Asura_HashedList.h"

class Asura_Message;
class Asura_Chunk_Stream;
class Asura_Physics_RigidBodyInstance;
class Asura_ServerNode_LiftNode;
class Asura_ServerNode_LiftSpline;

// Lift settings message. Each setting is switched on, off (off wins) or left alone.
class Asura_Message_Lift_SetFlags {
public:
    bool GetAutoReverseOn() const { return m_bAutoReverseOn; }
    bool GetPauseOnCollideOn() const { return m_bPauseOnCollideOn; }
    bool GetCollideEnvOn() const { return m_bCollideEnvOn; }
    bool GetCollideStaticOn() const { return m_bCollideStaticOn; }
    bool GetCollideDynamicOn() const { return m_bCollideDynamicOn; }
    bool GetAutoReverseOff() const { return m_bAutoReverseOff; }
    bool GetPauseOnCollideOff() const { return m_bPauseOnCollideOff; }
    bool GetCollideEnvOff() const { return m_bCollideEnvOff; }
    bool GetCollideStaticOff() const { return m_bCollideStaticOff; }
    bool GetCollideDynamicOff() const { return m_bCollideDynamicOff; }
protected:
    union {
        unsigned int m_uFlags;
        struct {
            unsigned int m_bAutoReverseOn : 1, m_bAutoReverseOff : 1, m_bPauseOnCollideOn : 1, m_bPauseOnCollideOff : 1,
                m_bCollideEnvOn : 1, m_bCollideEnvOff : 1, m_bCollideStaticOn : 1, m_bCollideStaticOff : 1,
                m_bCollideDynamicOn : 1, m_bCollideDynamicOff : 1;
        };
    };
};

// Lift: physical object moving along a spline to a goto node, forwards or reverse (can reverse by itself), pausing
// on collision. Client updates carry start / stop sound events while their send flags are set; each flag clears
// once sent. Kept in one hashed list.
class Asura_ServerEntity_Lift : public virtual Asura_ServerEntity_PhysicalObject {
public:
    Asura_ServerEntity_Lift();
    // NOTE: virtuals declared in the game's vtable order.
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void Update();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsActive() const { return m_bActive; }
protected:
    virtual ~Asura_ServerEntity_Lift();
    virtual void MakeClientUpdateMessage();
    virtual bool IsInstanceBlockingMovement(const Asura_Physics_RigidBodyInstance *pxInstance, const Asura_Vector_3 &xPosition,
                                            const Asura_Matrix_3x3 &xOrientation) const;

public:
    void SetActive(const bool bActive, bool bSendMessages);
    // Start -> start sound, stop -> stop sound; both go out with the next client update.
    void SetRunning(const bool bRunning)
    {
        if (bRunning != m_bRunning) {
            if (bRunning)
                m_bSendStartSound = true;
            else
                m_bSendStopSound = true;
            RequestClientUpdate();
        }
        m_bRunning = bRunning;
    }
    bool GetReversing() const { return m_bReversing; }
    void SetReversing(bool bReversing) { m_bReversing = bReversing; }
    void GotoNode(unsigned int uGuid);
    void SetAutoReverse(bool bAutoReverse) { m_bAutoReverse = bAutoReverse; }
    void SetPauseOnCollide(bool bPause) { m_bPauseOnCollide = bPause; }
    void SetCollideEnv(bool bCollide) { m_bCollideEnv = bCollide; }
    void SetCollideStatic(bool bCollide) { m_bCollideStatic = bCollide; }
    void SetCollideDynamic(bool bCollide) { m_bCollideDynamic = bCollide; }
    // Moves a lift along its spline; reports the node it arrived at.
    static bool UpdateLift(unsigned int &uSpline, float &fProgress, bool &bReverse, bool bAutoReverse,
                           Asura_Vector_3 &xPos, Asura_Matrix_3x3 &xOri, unsigned int uGotoNodeGuid,
                           Asura_ServerNode_LiftNode **ppxNodeArrivedAt, bool bJustStarted);

    // Start / stop sound events + send flags.
    bool ShouldSendStartSound() { return m_bSendStartSound; }
    bool ShouldSendStopSound() { return m_bSendStopSound; }
    unsigned int GetStartSoundEventHash() { return m_uStartSoundEventHash; }
    unsigned int GetStopSoundEventHash() { return m_uStopSoundEventHash; }
    void SendStartSound(bool bSend) { m_bSendStartSound = bSend; }
    void SendStopSound(bool bSend) { m_bSendStopSound = bSend; }

protected:
    union {
        unsigned int m_uLiftFlags;                                             // 0x8
        struct {
            unsigned int m_bActive:1, m_bReversing:1, m_bAutoReverse:1, m_bPauseOnCollide:1, m_bCollideEnv:1,
                m_bCollideStatic:1, m_bCollideDynamic:1, m_bRunning:1, m_bJustStarted:1,
                m_bSendStartSound:1, m_bSendStopSound:1,                       // bits 9 / 10
                m_uLiftSpareFlags:21;
        };
    };
    float m_fProgress;                                                         // 0xC
public:
    unsigned int m_uSpline;                                                    // 0x10
protected:
    unsigned int m_uGotoNodeGuid;                                              // 0x14
    unsigned int m_uStartSoundEventHash;                                       // 0x18
public:
    unsigned int m_uStopSoundEventHash;                                        // 0x1C

protected:
    inline void HandleLiftFlagsMessage(const Asura_Message_Lift_SetFlags *pxLiftMessage);
private:
    const Asura_ServerNode_LiftSpline *GetNextSpline(const Asura_ServerNode_LiftSpline *pxSpline, bool bForwards);
    static Asura_Hashed_List<Asura_ServerEntity_Lift> s_xList;
};
typedef char AsuraServerLiftStopSoundOffset[(unsigned)&((Asura_ServerEntity_Lift *)0)->m_uStopSoundEventHash == 28 ? 1 : -1];

#endif
