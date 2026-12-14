// Code-driven particle effects. TSG creates none, so the linker strips all of this file's code. Only the base
// effect's default answers and its type info survive, since the other effects share them.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_PFX_Code_Effects.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// By default an effect has no collision plane, no gravity position, no orientation and no sources.
inline bool Asura_PFX_Effect::GetCollisionPlane(Asura_Vector_3 *pxPosition, Asura_Vector_3 *pxDirection) const { return false; }
inline bool Asura_PFX_Effect::GetGravityPosition(Asura_Vector_3 *pxPosition) const { return false; }
inline Asura_Matrix_3x3 *Asura_PFX_Effect::GetOrientation() const { return 0; }
inline Asura_PFX_Source *Asura_PFX_Effect::GetSource(unsigned int uSourceNum) const { return 0; }

void Asura_PFX_Entity_Fire::Update()
{
}

void Asura_PFX_Entity_Fire::Render()
{
}
