#ifndef ASURA_CLIENTENTITY_DESTRUCTIBLELIGHT_H
#define ASURA_CLIENTENTITY_DESTRUCTIBLELIGHT_H

// Client destructible light: physics object with a light (photon) and an optional corona.
#include "Asura_ClientEntity_PhysicsObject.h"
#include "Asura_HashedList.h"

class Asura_Photon;
class Asura_Message_DestructibleLight_ClientUpdate;

// Client physics object carrying a light and optional corona; updated from the server's messages.
class Asura_ClientEntity_DestructibleLight : public virtual Asura_ClientEntity_PhysicsObject {
public:
    Asura_ClientEntity_DestructibleLight();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
protected:
    virtual ~Asura_ClientEntity_DestructibleLight();
    void UpdateCorona(const Asura_Message_DestructibleLight_ClientUpdate *pxData);
    void SetPhotonAndCoronaColour(float fRed, float fGreen, float fBlue);
public:
    // True if the light has a corona (handle not -1).
    bool HasCorona() const { return m_iCoronaHandle != -1; }
private:
    static Asura_Hashed_List<Asura_ClientEntity_DestructibleLight> s_xDestructibleLightList;

protected:
    Asura_Photon *m_pxPhoton;                                                        // 0x08
    int m_iCoronaHandle;                                                             // 0x0C
};

#endif
