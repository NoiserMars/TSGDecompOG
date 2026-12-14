#ifndef ASURA_CLIENTENTITY_PFX_EFFECT_H
#define ASURA_CLIENTENTITY_PFX_EFFECT_H

// Client particle-effect entity. Level entity that starts a particle effect, optionally retriggering it at random
// intervals.
#include "Asura_Entity_Renderable.h"
#include "Asura_PFX_Volume.h"
#include "Asura_PFX_Effect.h"
#include "Asura_HashedList.h"

// Renderable client entity owning one particle effect. Template, flags, collision pos and dir, source volume,
// retrigger times.
class Asura_ClientEntity_PFX_Effect : public Asura_Entity_Renderable {
public:
    Asura_ClientEntity_PFX_Effect(const char *&pcChunkBuffer);
    void PerFrameUpdate();
private:
    void StartEffect();
public:
    void SetPositionAndOrientation(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient, bool bTeleport);
    void Activate(bool bActive);
    void SetIgnoreModuleLinking(bool bIgnore);
    static Asura_ClientEntity_PFX_Effect *FindEntity(unsigned int uGUID) { return s_xList.FindObject(uGUID, false); }
    virtual ~Asura_ClientEntity_PFX_Effect();
    virtual Asura_Vector_3 *GetCurrentPosition() const { return (Asura_Vector_3 *)&m_xCurrentPosition; }
    virtual Asura_Matrix_3x3 *GetCurrentOrientation() const { return (Asura_Matrix_3x3 *)&m_xCurrentOrientation; }
    virtual void Render();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual unsigned int CreateEffect(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                                      unsigned int uTemplate, const Asura_PFX_Volume *pxVolumeOverride);
public:
    // Random retrigger, only with a max retrigger time set.
    bool IsRandomRetrigger() const { return m_fMaxRetriggerTime != 0.0f; }
    // Stops the effect. Immediate stop (or effect already gone) -> forget it; otherwise it's left stopping.
    void StopEffect(bool bImmediate)
    {
        m_bEffectActive = false;
        m_fTriggerTimer = 0.0f;
        if (m_iEffectID) {
            Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
            if (pxEffect) {
                pxEffect->Stop(bImmediate);
                if (bImmediate) {
                    m_iEffectID = 0;
                    m_bEffectStopping = false;
                } else {
                    m_bEffectStopping = true;
                }
            } else {
                m_iEffectID = 0;
                m_bEffectStopping = false;
            }
        }
    }
private:
    static Asura_Hashed_List<Asura_ClientEntity_PFX_Effect> s_xList;

public:
    int m_iEffectID;                      // 0x58
    union {
        unsigned int m_uFlags;            // 0x5C
        struct {
            unsigned int m_bEffectActive:1, m_bEffectStopping:1, m_bStartsActive:1,
                m_bIgnoreModuleLinking:1, m_bSkyboxEffect:1,
                m_bDeactivateOnEffectLost:1, m_bWaterDistorterEffect:1;
        };
    };
    unsigned int m_uEffectTemplateHash;   // 0x60
    Asura_Vector_3 m_xCollisionPosition;  // 0x64
    Asura_Vector_3 m_xCollisionDirection; // 0x70
    Asura_PFX_Volume m_xSourceVolume;     // 0x7C
    float m_fMinRetriggerTime;            // 0x9C
    float m_fMaxRetriggerTime;            // 0xA0
    float m_fStartTime;                   // 0xA4
    float m_fTriggerTimer;                // 0xA8
};
// Layout checks
#define ASURA_PFX_OFFSET(member, offset) \
    typedef char AsuraPFX_##member##_offset[(unsigned)&((Asura_ClientEntity_PFX_Effect *)0)->member == offset ? 1 : -1]
ASURA_PFX_OFFSET(m_iEffectID, 88);
ASURA_PFX_OFFSET(m_uFlags, 92);
ASURA_PFX_OFFSET(m_uEffectTemplateHash, 96);
ASURA_PFX_OFFSET(m_xCollisionPosition, 100);
ASURA_PFX_OFFSET(m_xCollisionDirection, 112);
ASURA_PFX_OFFSET(m_xSourceVolume, 124);
ASURA_PFX_OFFSET(m_fMinRetriggerTime, 156);
ASURA_PFX_OFFSET(m_fMaxRetriggerTime, 160);
ASURA_PFX_OFFSET(m_fStartTime, 164);
ASURA_PFX_OFFSET(m_fTriggerTimer, 168);
#undef ASURA_PFX_OFFSET

#endif
