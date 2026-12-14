// Asura_ServerEntity_ForceField_Conveyor.cpp - conveyor entity: a force plus a set of oriented volumes. One physics
// conveyor field per volume (oriented box around the volume, moved by the entity's position, carrying the force);
// fields switch on and off with the entity's own activation.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_ForceField_Conveyor.h"
#include "Asura_Physics_ForceField_Conveyor.h"
#include "Asura_ClientEntity_CameraVolume.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Maths.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Entity_Classification.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_ForceField_Conveyor>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_ForceField_Conveyor> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_ForceField_Conveyor>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_ForceField_Conveyor> Asura_ServerEntity_ForceField_Conveyor::s_xList;

// Starts with no force, volumes or fields.
inline Asura_ServerEntity_ForceField_Conveyor::Asura_ServerEntity_ForceField_Conveyor(const unsigned int uGuid)
    : Asura_ServerEntity_ActivatableWithPosition(uGuid)
{
    m_xForce.Zero();
    m_xForceEuler.Zero();
    Classification = AsuraEntityClass_ForceField_Conveyor;
    s_xList.AddToList(this);
    m_uNumVolumes = 0;
    m_pxVolumes = 0;
    m_ppxConveyor = 0;
}

Asura_ServerEntity_ForceField_Conveyor *Asura_ServerEntity_ForceField_Conveyor::Create(const unsigned int uGuid,
                                                                                       Asura_Chunk_Stream &xStream)
{
    Asura_ServerEntity_ForceField_Conveyor *pxConveyor = new Asura_ServerEntity_ForceField_Conveyor(uGuid);
    pxConveyor->ReadFromChunkStream(xStream);
    pxConveyor->CreatePhysicsFields();
    return pxConveyor;
}

void Asura_ServerEntity_ForceField_Conveyor::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion <= 1) {
        Asura_ServerEntity_ActivatableWithPosition::ReadFromChunkStream(xStream);
        xStream >> m_xForce;
        xStream >> m_xForceEuler;
        // Version 0 stored only the force; orientation is rebuilt from the force direction.
        if (uVersion == 0) {
            Asura_Matrix_3x3 xOri;
            Asura_Maths::OrientationFromDirection(xOri, m_xForce);
            m_xForceEuler.FromMatrix(xOri);
        }
        unsigned int uOldNumVolumes = m_uNumVolumes;
        xStream >> m_uNumVolumes;
        if (m_uNumVolumes != uOldNumVolumes) {
            delete[] m_pxVolumes;
            m_pxVolumes = new Asura_OrientedVolume[m_uNumVolumes];
        }
        for (unsigned int u = 0; u < m_uNumVolumes; ++u) {
            xStream >> m_pxVolumes[u].m_xBox;
            xStream >> m_pxVolumes[u].m_xOrient;
        }
    }
}

void Asura_ServerEntity_ForceField_Conveyor::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1u;
    Asura_ServerEntity_ActivatableWithPosition::WriteToChunkStream(xStream);
    xStream << m_xForce;
    xStream << m_xForceEuler;
    xStream << m_uNumVolumes;
    for (unsigned int u = 0; u < m_uNumVolumes; ++u) {
        xStream << m_pxVolumes[u].m_xBox;
        xStream << m_pxVolumes[u].m_xOrient;
    }
}

// One conveyor field per volume: the volume's box at the entity's position, turned by the volume's rotation.
void Asura_ServerEntity_ForceField_Conveyor::CreatePhysicsFields()
{
    Asura_AVector3 xAPosition(m_xPosition);
    Asura_AVector3 xAForce(GetForce());
    m_ppxConveyor = new Asura_Physics_ForceField_Conveyor *[m_uNumVolumes];
    for (unsigned int uVol = 0; uVol < m_uNumVolumes; ++uVol) {
        Asura_AMatrix3x3 xAOri;
        m_pxVolumes[uVol].m_xOrient.ToMatrix(xAOri);
        Asura_OBB xOBB(m_pxVolumes[uVol].m_xBox, xAPosition);
        xOBB.SetOrientation(xAOri);
        m_ppxConveyor[uVol] = new Asura_Physics_ForceField_Conveyor(xAForce, xOBB);
        m_ppxConveyor[uVol]->SetActive(IsActive());
    }
}

void Asura_ServerEntity_ForceField_Conveyor::DestroyPhysicsFields()
{
    if (m_ppxConveyor) {
        for (unsigned int uConveyor = 0; uConveyor < m_uNumVolumes; ++uConveyor)
            delete m_ppxConveyor[uConveyor];
        delete[] m_ppxConveyor;
        m_ppxConveyor = 0;
    }
}

Asura_ServerEntity_ForceField_Conveyor::~Asura_ServerEntity_ForceField_Conveyor()
{
    s_xList.RemoveFromList(this);
    DestroyPhysicsFields();
    if (m_pxVolumes)
        delete[] m_pxVolumes;
}

void Asura_ServerEntity_ForceField_Conveyor::OnActivation()
{
    Asura_ServerEntity_Activatable::OnActivation();
    SetFieldsActive(true);
}

void Asura_ServerEntity_ForceField_Conveyor::OnDeactivation()
{
    Asura_ServerEntity_Activatable::OnDeactivation();
    SetFieldsActive(false);
}

void Asura_ServerEntity_ForceField_Conveyor::SetFieldsActive(bool bActive)
{
    for (unsigned int uVol = 0; uVol < m_uNumVolumes; ++uVol)
        m_ppxConveyor[uVol]->SetActive(bActive);
}
