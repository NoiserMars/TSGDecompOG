#ifndef ASURA_CLIENTENTITY_GLASS_H
#define ASURA_CLIENTENTITY_GLASS_H

// The client glass entity. The game never creates glass, so only the factories and the fake shape hash remain.
#include "Asura_ClientEntity_PhysicsObject.h"

class Asura_Message;

// Breakable glass pane; only its static factories and shape hash are declared.
class Asura_ClientEntity_Glass : public Asura_ClientEntity_PhysicsObject {
public:
    static void Create(const Asura_Message *pxMessage);
    static Asura_ClientEntity_Glass *Project_Create(const Asura_Message *pxMessage);

protected:
    friend struct Asura_SortedRenderItem_Glass;
    virtual void MakeDead();
    virtual ~Asura_ClientEntity_Glass();
    virtual void Render();
    virtual void Platform_Render(unsigned int uCamVisFlags);
    static unsigned int s_uFakeShapeHashID;
};

#endif
