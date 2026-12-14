#ifndef AXON_PROJECT_BEHAVIOUR_H
#define AXON_PROJECT_BEHAVIOUR_H
#include "Axon_NativeSupport.h"
#include "Axon_Project_Brain.h"
#include "Asura_Message.h"
class Asura_Chunk_Stream;
class Axon_Project_Brain;
//-----------------------------------------------------------------------------
// Purpose: Base for the game's AI behaviours. Belongs to a project brain; can create/destroy child behaviours
//          by type.
//-----------------------------------------------------------------------------
class Axon_Project_Behaviour : public Axon_Behaviour {
public:
    Axon_Project_Behaviour(Axon_Project_Brain *pxBrain, unsigned int uType);
    virtual ~Axon_Project_Behaviour();
    virtual void ResetState();
    bool CreateChildWithType(const unsigned int uType, const Asura_Message *pxMessage);
    void DestroyChildWithType(const unsigned int uType);
    bool CheckForPlayerSwitch(unsigned int &uTargetGuid) const;
    // Both callers pass the dodge direction the brain worked out and true; the flag is never read.
    bool RequestDodgeBehaviour(const Asura_Vector_3 &xDodgeDirection, bool bUnusedFlag);
    Axon_Project_Brain *m_pxBrain;   // 0x18
};
#endif
