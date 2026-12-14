#ifndef ASURA_CLIENTENTITY_ACTIVATABLE_H
#define ASURA_CLIENTENTITY_ACTIVATABLE_H

// Client activatable entity. Base for client entities that messages can activate, deactivate, trigger and destroy.
#include "Asura_Entity_Renderable.h"   // Asura_Entity_Client

class Asura_Chunk_Stream;
class Asura_Message;

//-----------------------------------------------------------------------------
// Purpose: Client entity with an active flag and activate / deactivate / trigger / untrigger / destroy hooks.
//-----------------------------------------------------------------------------
// The activation and trigger hooks do nothing here; derived entities override them.
class Asura_ClientEntity_Activatable : public Asura_Entity_Client {
public:
    Asura_ClientEntity_Activatable(unsigned int uGuid, const char *&pcChunkBuffer);
    Asura_ClientEntity_Activatable(unsigned int uGuid);
    virtual ~Asura_ClientEntity_Activatable() {}
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void OnTrigger();
    virtual void OnUnTrigger();
    virtual void OnDestruction();
public:
    // NOTE: bytes 0x0A..0x0B are tail padding that Asura_ClientEntity_Trigger reuses for its message block.
    unsigned char m_bActive : 1;   // 0x08
};

// Activatable entity with a pos and orientation. Unused by the game itself.
class Asura_ClientEntity_ActivatableWithPosition : public Asura_ClientEntity_Activatable {
public:
    Asura_ClientEntity_ActivatableWithPosition(unsigned int uGuid, const char *&pcChunkBuffer);
    Asura_ClientEntity_ActivatableWithPosition(unsigned int uGuid);
    virtual ~Asura_ClientEntity_ActivatableWithPosition();
    virtual void SetPositionAndOrientation(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
protected:
    Asura_Vector_3 m_xPosition;        // 0x0C
    Asura_Matrix_3x3 m_xOrientation;   // 0x18
};

#endif
