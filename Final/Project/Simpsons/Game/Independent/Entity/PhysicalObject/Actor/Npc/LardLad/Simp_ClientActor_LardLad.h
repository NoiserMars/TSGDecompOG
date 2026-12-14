#ifndef SIMP_CLIENTACTOR_LARDLAD_H
#define SIMP_CLIENTACTOR_LARDLAD_H

#include "Simp_ClientActor_NPC.h"

// Client half of the Lard Lad boss. No members beyond the client NPC. Aims its head; its LOS test goes straight
// to the physical object's version, skipping the actor's own.
class Simp_ClientActor_LardLad : public Simp_ClientActor_NPC {
public:
    Simp_ClientActor_LardLad();
    virtual ~Simp_ClientActor_LardLad();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual bool LOSTest(const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput);
    virtual bool GetHeadEuler(Asura_Euler_3 &xEuler) const;

    static void Create(const Asura_Message *pxMsg);
};

#endif
