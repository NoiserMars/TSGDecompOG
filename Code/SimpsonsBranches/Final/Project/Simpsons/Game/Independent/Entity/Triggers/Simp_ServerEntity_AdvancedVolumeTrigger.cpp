// TSG advanced volume trigger: adds who may occupy its volumes. Per list flag of the engine trigger it tests the
// human players and/or the AI buddies, NPCs, one entity by GUID (TSG or engine physical object, or a Hand of
// Buddha, which must also be active), both players at once, or one Simpson (as player or buddy).
// Test pos = entity pos plus a small downward offset. On-ground flag -> only occupants touching the floor count.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_AdvancedVolumeTrigger.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerEntity_Bart.h"
#include "Simp_ServerEntity_Marge.h"
#include "Simp_ServerEntity_Lisa.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Simp_ClientEntity_Player.h"
#include "Asura_Physics_Object.h"
#include "Asura_Chunk_Stream.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Offset added to every occupant's position.
static Asura_Vector_3 xENTITY_OFFSET(0.0f, -0.1f, 0.0f);

Simp_ServerEntity_AdvancedVolumeTrigger::~Simp_ServerEntity_AdvancedVolumeTrigger()
{
}

// Runs the occupant test for every list flag that's set. Homer, Bart, Lisa and Marge are character types 1, 2, 3, 4.
// NOTE: the original calls every header inline out of line in this one function, so inlining is off around it.
#pragma dont_inline on
bool Simp_ServerEntity_AdvancedVolumeTrigger::IsVolumeOccupied()
{
    for (int i = 0; i < 8; i++)
    {
        if (m_iListFlags & (1 << i))
        {
            switch (i)
            {
                case 0:
                {
                    if ((m_bHumanControlled && ContainsPlayer()) || (m_bComputerControlled && ContainsBuddy()))
                        return true;
                    break;
                }

                case 1:
                {
                    if (ContainsNPC())
                        return true;
                    break;
                }

                case 2:
                {
                    Simp_ServerEntity_PhysicalObject *pxSimpPhysicalObject =
                        Simp_ServerEntity_PhysicalObject::FindEntity(m_uSpecificGuid);
                    if (pxSimpPhysicalObject)
                        return Contains(pxSimpPhysicalObject->GetVTPosition() + xENTITY_OFFSET);

                    Asura_ServerEntity_PhysicalObject *pxPhysicalObject =
                        Asura_ServerEntity_PhysicalObject::FindEntity(m_uSpecificGuid);
                    if (pxPhysicalObject)
                        return Contains(*pxPhysicalObject->GetPosition() + xENTITY_OFFSET);

                    Simp_ServerEntity_HandOfBuddha *pxBuddhaObject = Simp_ServerEntity_HandOfBuddha::FindEntity(m_uSpecificGuid);
                    if (pxBuddhaObject)
                        return Contains(pxBuddhaObject->GetPosition() + xENTITY_OFFSET) && pxBuddhaObject->IsActive();
                    break;
                }

                case 3:
                {
                    int iPlayerCount = 0;
                    if (m_bHumanControlled)
                    {
                        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(Simp_ServerEntity_Player::GetList());
                             !xIt.Done(); xIt.Next())
                        {
                            const Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
                            if (m_bOnlyWhenOnGround)
                            {
                                if (!IsPlayerOnGround(pxPlayer->GetGuid()))
                                    continue;
                            }
                            if (Contains(pxPlayer->GetVTPosition() + xENTITY_OFFSET) && pxPlayer->IsActive())
                                iPlayerCount++;
                        }
                    }
                    if (m_bComputerControlled && ContainsBuddy())
                        iPlayerCount++;
                    if (iPlayerCount == 2)
                        return true;
                    break;
                }

                case 4:
                {
                    if (m_bHumanControlled)
                    {
                        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Homer> xIt(Simp_ServerEntity_Homer::GetList());
                             !xIt.Done(); xIt.Next())
                        {
                            const Simp_ServerEntity_Homer *pxHomer = xIt.GetCurrent();
                            if (m_bOnlyWhenOnGround)
                            {
                                if (!IsPlayerOnGround(pxHomer->GetGuid()))
                                    continue;
                            }
                            if (Contains(pxHomer->GetVTPosition() + xENTITY_OFFSET) && pxHomer->IsActive())
                                return true;
                        }
                    }
                    if (m_bComputerControlled && ContainsSpecificBuddy(1))
                        return true;
                    break;
                }

                case 5:
                {
                    if (m_bHumanControlled)
                    {
                        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Bart> xIt(Simp_ServerEntity_Bart::GetList());
                             !xIt.Done(); xIt.Next())
                        {
                            const Simp_ServerEntity_Bart *pxBart = xIt.GetCurrent();
                            if (m_bOnlyWhenOnGround)
                            {
                                if (!IsPlayerOnGround(pxBart->GetGuid()))
                                    continue;
                            }
                            if (Contains(pxBart->GetVTPosition() + xENTITY_OFFSET) && pxBart->IsActive())
                                return true;
                        }
                    }
                    if (m_bComputerControlled && ContainsSpecificBuddy(2))
                        return true;
                    break;
                }

                case 6:
                {
                    if (m_bHumanControlled)
                    {
                        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Marge> xIt(Simp_ServerEntity_Marge::GetList());
                             !xIt.Done(); xIt.Next())
                        {
                            const Simp_ServerEntity_Marge *pxMarge = xIt.GetCurrent();
                            if (m_bOnlyWhenOnGround)
                            {
                                if (!IsPlayerOnGround(pxMarge->GetGuid()))
                                    continue;
                            }
                            if (Contains(pxMarge->GetVTPosition() + xENTITY_OFFSET) && pxMarge->IsActive())
                                return true;
                        }
                    }
                    if (m_bComputerControlled && ContainsSpecificBuddy(4))
                        return true;
                    break;
                }

                case 7:
                {
                    if (m_bHumanControlled)
                    {
                        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Lisa> xIt(Simp_ServerEntity_Lisa::GetList());
                             !xIt.Done(); xIt.Next())
                        {
                            const Simp_ServerEntity_Lisa *pxLisa = xIt.GetCurrent();
                            if (m_bOnlyWhenOnGround)
                            {
                                if (!IsPlayerOnGround(pxLisa->GetGuid()))
                                    continue;
                            }
                            if (Contains(pxLisa->GetVTPosition() + xENTITY_OFFSET) && pxLisa->IsActive())
                                return true;
                        }
                    }
                    if (m_bComputerControlled && ContainsSpecificBuddy(3))
                        return true;
                    break;
                }
            }
        }
    }

    return false;
}
#pragma dont_inline reset

// Creates a trigger for the GUID from the level chunk.
void Simp_ServerEntity_AdvancedVolumeTrigger::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    new Simp_ServerEntity_AdvancedVolumeTrigger(uGuid, pcChunkBuffer);
}

// Human player inside a volume (on the floor when required) and active.
bool Simp_ServerEntity_AdvancedVolumeTrigger::ContainsPlayer() const
{
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList); !xIt.Done(); xIt.Next())
    {
        const Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
        if (m_bOnlyWhenOnGround)
        {
            if (!IsPlayerOnGround(pxPlayer->GetGuid()))
                continue;
        }
        if (Contains(pxPlayer->GetVTPosition() + xENTITY_OFFSET) && pxPlayer->IsActive())
            return true;
    }
    return false;
}

// An NPC that isn't a buddy.
bool Simp_ServerEntity_AdvancedVolumeTrigger::ContainsNPC() const
{
    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xNotBuddies); !xIt.Done(); xIt.Next())
    {
        const Simp_ServerActor_NPC *pxNPC = xIt.GetCurrent();
        if (!m_bOnlyWhenOnGround || (pxNPC->m_pxDynamicObject ? pxNPC->m_pxDynamicObject->IsInContactWithFloor() : false))
        {
            if (Contains(pxNPC->GetVTPosition() + xENTITY_OFFSET) && pxNPC->IsActive())
                return true;
        }
    }
    return false;
}

// A computer-controlled buddy.
bool Simp_ServerEntity_AdvancedVolumeTrigger::ContainsBuddy() const
{
    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done(); xIt.Next())
    {
        const Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
        if (!m_bOnlyWhenOnGround || (pxBuddy->m_pxDynamicObject ? pxBuddy->m_pxDynamicObject->IsInContactWithFloor() : false))
        {
            if (Contains(pxBuddy->GetVTPosition() + xENTITY_OFFSET) && pxBuddy->IsActive())
                return true;
        }
    }
    return false;
}

// One Simpson as a computer-controlled buddy.
bool Simp_ServerEntity_AdvancedVolumeTrigger::ContainsSpecificBuddy(const int iSimpsonType) const
{
    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done(); xIt.Next())
    {
        const Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
        if (!m_bOnlyWhenOnGround || (pxBuddy->m_pxDynamicObject ? pxBuddy->m_pxDynamicObject->IsInContactWithFloor() : false))
        {
            if (iSimpsonType == pxBuddy->m_eCharacterType && Contains(pxBuddy->GetVTPosition() + xENTITY_OFFSET) && pxBuddy->IsActive())
                return true;
        }
    }
    return false;
}

// True if the client player with this GUID is touching the floor.
bool Simp_ServerEntity_AdvancedVolumeTrigger::IsPlayerOnGround(const unsigned int &uGuid) const
{
    const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(uGuid);
    return pxPlayer->GetPhysicsObject()->IsInContactWithFloor();
}

// Saves the engine trigger's record, version (1) and flags.
void Simp_ServerEntity_AdvancedVolumeTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_AdvancedVolumeTrigger::WriteToChunkStream(xStream);
    xStream << 1;
    xStream << m_uAllSimpAVTFlags;
}

// The engine trigger reads its record, then the version and flags. A version 0 record lets both humans and buddies
// occupy the volumes.
inline Simp_ServerEntity_AdvancedVolumeTrigger::Simp_ServerEntity_AdvancedVolumeTrigger(unsigned int uGuid,
                                                                                 const char *&pcChunkBuffer)
    : Asura_ServerEntity_AdvancedVolumeTrigger(uGuid, pcChunkBuffer)
{
    m_uAllSimpAVTFlags = 0;
    int iVersion = *(const int *)pcChunkBuffer; pcChunkBuffer += sizeof(int);
    if (iVersion > 0)
    {
        m_uAllSimpAVTFlags = *(const unsigned int *)pcChunkBuffer; pcChunkBuffer += sizeof(unsigned int);
    }
    else
    {
        m_bHumanControlled = true;
        m_bComputerControlled = true;
    }
}
