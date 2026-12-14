#ifndef ASURA_PHYSICS_FORCEFIELD_CONVEYOR_H
#define ASURA_PHYSICS_FORCEFIELD_CONVEYOR_H
// Asura_Physics_ForceField_Conveyor (October 23, 2026, batch as169). Prototype class DIE 0xbb6e9, 84 bytes: the
// force field, then m_xOBB +12 and m_xVelocity +72. Retail RTTI: Asura_Physics_ForceField at 0; vtable 0x803d93f8
// (20 bytes: dtor, Update, DebugRender). Prototype CU 0xbb563: ctor (line 22; retail 0x8010c9e0), dtor (26, a WEAK
// copy in retail), Update (28), DebugRender (59).
// RECOVERY DEBT: owner Asura_Physics_ForceField_Conveyor.cpp (not yet reconstructed).
#include "Asura_Physics_ForceField.h"
#include "Asura_OBB.h"

class Asura_Physics_ForceField_Conveyor : public Asura_Physics_ForceField {
public:
    Asura_Physics_ForceField_Conveyor(const Asura_AVector3 &xVelocity, const Asura_OBB &xVolume);
    virtual void Update();
    virtual void DebugRender();

protected:
    Asura_OBB m_xOBB;                       // +12
    Asura_AVector3 m_xVelocity;             // +72
};
typedef char AsuraPhysicsForceFieldConveyorSize[sizeof(Asura_Physics_ForceField_Conveyor) == 84 ? 1 : -1];

#endif
