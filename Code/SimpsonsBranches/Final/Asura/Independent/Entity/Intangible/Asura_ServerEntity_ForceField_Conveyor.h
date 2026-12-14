#ifndef ASURA_SERVERENTITY_FORCEFIELD_CONVEYOR_H
#define ASURA_SERVERENTITY_FORCEFIELD_CONVEYOR_H
#include "Asura_ServerEntity_ActivatableWithPosition.h"
#include "Asura_StreamValueViews.h"   // Asura_Euler_3
#include "Asura_HashedList.h"

class Asura_OrientedVolume;
class Asura_Physics_ForceField_Conveyor;
class Asura_Chunk_Stream;

// Conveyor. Force over its oriented volumes, direction stored as an Euler rotation, applied through physics
// conveyor force fields that activation switches on/off. Kept in one hashed list.
class Asura_ServerEntity_ForceField_Conveyor : public Asura_ServerEntity_ActivatableWithPosition {
public:
    inline Asura_ServerEntity_ForceField_Conveyor(const unsigned int uGuid);
    static Asura_ServerEntity_ForceField_Conveyor *Create(const unsigned int uGuid, Asura_Chunk_Stream &xStream);
    virtual ~Asura_ServerEntity_ForceField_Conveyor();
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void CreatePhysicsFields();
    virtual void DestroyPhysicsFields();
    virtual void SetFieldsActive(bool bActive);
    const Asura_Vector_3 GetForce() const { return m_xForce; }

private:
    static Asura_Hashed_List<Asura_ServerEntity_ForceField_Conveyor> s_xList;

protected:
    Asura_Vector_3 m_xForce;                                // 0x48
    Asura_Euler_3 m_xForceEuler;                            // 0x54
    unsigned int m_uNumVolumes;                             // 0x60
    Asura_OrientedVolume *m_pxVolumes;                      // 0x64
    Asura_Physics_ForceField_Conveyor **m_ppxConveyor;      // 0x68
};
typedef char AsuraServerForceFieldConveyorSize[sizeof(Asura_ServerEntity_ForceField_Conveyor) == 108 ? 1 : -1];

#endif
