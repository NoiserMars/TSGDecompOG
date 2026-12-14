#ifndef ASURA_PFX_CODE_EFFECTS_H
#define ASURA_PFX_CODE_EFFECTS_H

// Code-driven particle effects (no template): a fire that can follow an animation's bones.
#include "Asura_PFX_Effect.h"
#include "Asura_PFX_Classes.h"

class Asura_Animation;
class Asura_Photon;

// Max particles one fire keeps alive.
enum { ASURA_PFX_MAXFIREPARTICLES = 200 };

// Fire effect at a position or on an animation's bones. Releases particles on a timer, lights its surroundings with
// a photon, dies out on request.
class Asura_PFX_Entity_Fire : public Asura_PFX_Effect {
public:
    static int Create(const Asura_Vector_3 &xPosition, const unsigned int uBone);
    static int Create(const Asura_Vector_3 &xPosition);
    void UpdatePosition(const Asura_Animation *pxAnimation, const Asura_Vector_3 xOffset);
    void DieOut(bool bDieOut);
    void UpdatePhotonPosition(const Asura_Vector_3 &xPosition);

private:
    Asura_PFX_Entity_Fire(const Asura_Vector_3 &xPosition, const unsigned int uBone);
    virtual ~Asura_PFX_Entity_Fire() {}
    virtual void Update();
    virtual void Render();

    Asura_PFX_Particle m_axParticles[ASURA_PFX_MAXFIREPARTICLES];
    unsigned int m_uNumberOfActiveParticles;
    float m_fReleaseTimer;
    Asura_Vector_3 m_xPosition;
    Asura_Vector_3 m_xOffset;
    bool m_bDieOut;
    Asura_Photon *m_pxPhoton;
    unsigned int m_uBone;
    unsigned int m_uNumberOfBones;
    Asura_Vector_3 *m_pxBonePositions;
    Asura_Vector_3 *m_pxBoneDirections;
    unsigned int m_uLastFramePosWasUpdated;
};

#endif
