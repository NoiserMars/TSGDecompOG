#ifndef ASURA_PHYSICS_VEHICLE_H
#define ASURA_PHYSICS_VEHICLE_H

#include "Asura_HashedList.h"

// Physics vehicles. The game has no vehicles; only the empty vehicle list remains.
class Asura_Physics_Vehicle {
public:
    Asura_Physics_Vehicle();
    virtual ~Asura_Physics_Vehicle();
    unsigned int GetGuid() const { return m_uGuid; }
    bool IsDestroyed() const;
    virtual void Update();
    virtual void DebuggingRender();
    static Asura_Hashed_List<Asura_Physics_Vehicle> &GetVehicleList() { return s_xVehicleList; }

private:
    unsigned int m_uGuid;

    static unsigned int s_uNextGuid;
    static Asura_Hashed_List<Asura_Physics_Vehicle> s_xVehicleList;
};

#endif
