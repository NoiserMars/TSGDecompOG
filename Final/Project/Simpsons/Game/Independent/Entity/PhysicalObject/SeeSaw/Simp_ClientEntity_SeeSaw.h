#ifndef SIMP_CLIENTENTITY_SEESAW_H
#define SIMP_CLIENTENTITY_SEESAW_H

#include "Simp_ClientEntity_ActorViews.h"   // Simp_ClientEntity_PhysicalObject

// Client-side see-saw. A physical object with a looping sound.
class Simp_ClientEntity_SeeSaw : public virtual Simp_ClientEntity_PhysicalObject {
public:
    Simp_ClientEntity_SeeSaw();
    virtual bool HandleMessage(const Asura_Message *pxMsg);

    static void Create(const Asura_Message *pxMsg);

    int m_iSoundHandle;                                                              // 0x08 looping sound, -1 when none
};

#endif
