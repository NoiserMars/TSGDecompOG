#ifndef ASURA_CLIENTENTITY_ADVANCEDLIGHT_H
#define ASURA_CLIENTENTITY_ADVANCEDLIGHT_H

// Client advanced light. Destructible; can strobe, fade between two colours and pulse its radius, optionally
// following a master entity's marker.
#include "Asura_ClientEntity_DestructibleLight.h"
#include "Asura_Vector_3.h"

class Asura_Matrix_3x3;

// Client light: strobes on / off, fades between start and end colours, grows and shrinks its radius; each phase lasts
// a random time between its min and max. Can follow a master entity at an offset; cutscene-controllable.
class Asura_ClientEntity_AdvancedLight : public virtual Asura_ClientEntity_DestructibleLight {
public:
    enum FADE_PHASE {
        FADE_PHASE_NONE = -1,
        FADE_PHASE_UP = 0,
        FADE_PHASE_DOWN = 1,
        FADE_PHASE_ATEND = 2,
        FADE_PHASE_ATSTART = 3
    };

    Asura_ClientEntity_AdvancedLight();
    virtual ~Asura_ClientEntity_AdvancedLight();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    void ClientSideActivate(bool bActive);
    void SetCutsceneControlled(bool bCutsceneControlled) { m_uCutsceneControlled = bCutsceneControlled; }
    static Asura_ClientEntity_AdvancedLight *FindEntity(unsigned int uGuid) { return s_xList.FindObject(uGuid, false); }
    void SetPositionAndOrientation(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xMat);
protected:
    // Sets the photon's active flag and the corona's hidden flag.
    inline void SetPhotonAndCoronaActive(bool bActive);

private:
    static Asura_Hashed_List<Asura_ClientEntity_AdvancedLight> s_xList;

protected:
    float m_fStrobeTimer;                                                            // 0x08
    float m_fCurrentStrobeDuration;                                                  // 0x0C
    float m_fMinTimeOff;                                                             // 0x10
    float m_fMaxTimeOff;                                                             // 0x14
    float m_fMinTimeOn;                                                              // 0x18
    float m_fMaxTimeOn;                                                              // 0x1C
    float m_fFadeTimer;                                                              // 0x20
    float m_fCurrentFadeDuration;                                                    // 0x24
    FADE_PHASE m_eColourFadePhase;                                                   // 0x28
    float m_fEndColourR;                                                             // 0x2C
    float m_fEndColourG;                                                             // 0x30
    float m_fEndColourB;                                                             // 0x34
    float m_fStartColourR;                                                           // 0x38
    float m_fStartColourG;                                                           // 0x3C
    float m_fStartColourB;                                                           // 0x40
    float m_fMaxFadeDownDuration;                                                    // 0x44
    float m_fMinFadeDownDuration;                                                    // 0x48
    float m_fMaxFadeUpDuration;                                                      // 0x4C
    float m_fMinFadeUpDuration;                                                      // 0x50
    float m_fMinStartColourTime;                                                     // 0x54
    float m_fMaxStartColourTime;                                                     // 0x58
    float m_fMinEndColourTime;                                                       // 0x5C
    float m_fMaxEndColourTime;                                                       // 0x60
    float m_fRadiusTimer;                                                            // 0x64
    float m_fCurrentRadiusDuration;                                                  // 0x68
    FADE_PHASE m_eRadiusPhase;                                                       // 0x6C
    float m_fStartRadius;                                                            // 0x70
    float m_fEndRadius;                                                              // 0x74
    float m_fMaxRadiusDownDuration;                                                  // 0x78
    float m_fMinRadiusDownDuration;                                                  // 0x7C
    float m_fMaxRadiusUpDuration;                                                    // 0x80
    float m_fMinRadiusUpDuration;                                                    // 0x84
    float m_fMinStartRadiusTime;                                                     // 0x88
    float m_fMaxStartRadiusTime;                                                     // 0x8C
    float m_fMinEndRadiusTime;                                                       // 0x90
    float m_fMaxEndRadiusTime;                                                       // 0x94
    unsigned int m_uMasterEntity;                                                    // 0x98
    Asura_Vector_3 m_xOffsetFromMaster;                                              // 0x9C
public:
    unsigned int m_uMasterMarker;                                                    // 0xA8
protected:
    unsigned int m_uLoopFade : 1;                                                    // 0xAC
    unsigned int m_uLoopRadius : 1;
    unsigned int m_uUseMasterOrient : 1;
    unsigned int m_uActive : 1;
    unsigned int m_uCutsceneControlled : 1;
};
typedef char AsuraClientAdvancedLightMasterMarker[
    (unsigned)&((Asura_ClientEntity_AdvancedLight *)0)->m_uMasterMarker == 168 ? 1 : -1];

#endif
