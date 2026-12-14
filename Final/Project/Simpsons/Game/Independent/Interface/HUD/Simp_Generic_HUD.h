#ifndef SIMP_GENERIC_HUD_H
#define SIMP_GENERIC_HUD_H

class Simp_ClientEntity_PhysicalObject;

// Base for every HUD the HUD system registers. Belongs to one actor and gets updated and rendered every frame.
class Simp_Generic_HUD {
public:
    Simp_Generic_HUD(Simp_ClientEntity_PhysicalObject *pxActor);
    virtual ~Simp_Generic_HUD();
    virtual void Update();
    virtual void Render();
    virtual Simp_ClientEntity_PhysicalObject *GetActor() { return m_pxActor; }

    Simp_ClientEntity_PhysicalObject *m_pxActor;    // 0x04 the actor the HUD belongs to
};
// Layout checks
typedef char GenericHUDSize[sizeof(Simp_Generic_HUD) == 8 ? 1 : -1];
typedef char GenericHUDActorOffset[(unsigned int)&((Simp_Generic_HUD *)0)->m_pxActor == 4 ? 1 : -1];

#endif
