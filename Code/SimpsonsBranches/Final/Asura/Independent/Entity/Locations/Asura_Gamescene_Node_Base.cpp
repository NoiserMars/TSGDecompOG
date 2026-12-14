// Gamescene node base. Crouch, stand and follow-ground on by default. Version 2 streams carry separate min and max exit
// waits; versions 1 and 0 one wait for both, and version 0 a guard word before and after the data. Writer always
// writes version 2. IsBaseOrDerivativeOf answers classification 61 alone.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Gamescene_Node_Base.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Gamescene_Node_Base::Asura_Gamescene_Node_Base()
    : m_uGamesceneBaseFlags(0), m_iAStarIndex(-1), m_fSpecialActionChance(1.0f), m_fMinExitWaitTime(0.0f),
      m_fMaxExitWaitTime(0.0f), m_uAnimationSequenceID(0xffffffff), m_uExitConditions(0), m_uSpecialAction(0),
      m_fRangeFromActor(0.0f), m_uRangeActorGuid(ASURA_GUID_UNREGISTERED)
{
    m_bCanCrouch = true;
    m_bCanStand = true;
    m_bFollowGround = true;
}

Asura_Gamescene_Node_Base::~Asura_Gamescene_Node_Base()
{
}

void Asura_Gamescene_Node_Base::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2;
    xStream << m_uGamesceneBaseFlags;
    xStream << m_fMinExitWaitTime << m_fMaxExitWaitTime;
    xStream << m_fSpecialActionChance;
    xStream << m_fRangeFromActor;
    xStream << m_uRangeActorGuid;
    xStream << m_uAnimationSequenceID;
    xStream << m_uExitConditions;
    xStream << m_uSpecialAction;
}

void Asura_Gamescene_Node_Base::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GAMESCENE);
    int iVersion;
    xStream >> iVersion;
    if (iVersion == 2) {
        xStream >> m_uGamesceneBaseFlags;
        xStream >> m_fMinExitWaitTime >> m_fMaxExitWaitTime;
        xStream >> m_fSpecialActionChance;
        xStream >> m_fRangeFromActor;
        xStream >> m_uRangeActorGuid;
        xStream >> m_uAnimationSequenceID;
        xStream >> m_uExitConditions;
        xStream >> m_uSpecialAction;
    } else if (iVersion == 1) {
        xStream >> m_uGamesceneBaseFlags;
        xStream >> m_fMinExitWaitTime;
        m_fMaxExitWaitTime = m_fMinExitWaitTime;
        xStream >> m_fSpecialActionChance;
        xStream >> m_fRangeFromActor;
        xStream >> m_uRangeActorGuid;
        xStream >> m_uAnimationSequenceID;
        xStream >> m_uExitConditions;
        xStream >> m_uSpecialAction;
    } else if (iVersion == 0) {
        unsigned int uGuard;
        xStream >> uGuard;
        xStream >> m_uGamesceneBaseFlags;
        xStream >> m_fMinExitWaitTime;
        m_fMaxExitWaitTime = m_fMinExitWaitTime;
        xStream >> m_fSpecialActionChance;
        xStream >> m_fRangeFromActor;
        xStream >> m_uRangeActorGuid;
        xStream >> m_uAnimationSequenceID;
        xStream >> m_uExitConditions;
        xStream >> m_uSpecialAction;
        xStream >> uGuard;
    }
    Asura_ResourceAllocator::PopResource();
}

bool Asura_Gamescene_Node_Base::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    return usClassification == AsuraEntityClass_GamesceneBase;
}
