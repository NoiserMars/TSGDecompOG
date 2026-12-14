#ifndef AXON_RECOVERED_LAYOUT_CHECKS_H
#define AXON_RECOVERED_LAYOUT_CHECKS_H
// AI class layout checks: each field's offset in the original.
#include "Axon_System.h"
#include "Axon_Project_Brain.h"
#define AXON_OFFSET_CHECK(type, field, offset) \
    typedef char Check_##type##_##field[(unsigned)&((type *)0)->field == offset ? 1 : -1]
AXON_OFFSET_CHECK(Asura_Scheduler, m_fMaxPerFrameTime, 0);
AXON_OFFSET_CHECK(Asura_Scheduler, m_iNextHandle, 4);
AXON_OFFSET_CHECK(Asura_Scheduler, m_bMidUpdate, 8);
AXON_OFFSET_CHECK(Asura_Scheduler, m_xQueue, 12);
AXON_OFFSET_CHECK(Asura_Scheduler, m_xToBeRegistered, 32);
AXON_OFFSET_CHECK(Asura_Scheduler, m_xToBeUnregistered, 52);
AXON_OFFSET_CHECK(Axon_Sound_Registry, m_pxEntryMempool, 4);
AXON_OFFSET_CHECK(Axon_Sound_Registry, m_pxListEntryMempool, 8);
AXON_OFFSET_CHECK(Axon_Sound_Registry, m_xEntryList, 12);
AXON_OFFSET_CHECK(Axon_Brain, m_uOwnerGuid, 4);
AXON_OFFSET_CHECK(Axon_Brain, m_iBehaviourUpdateHandle, 8);
AXON_OFFSET_CHECK(Axon_Brain, m_pxFirstBehaviour, 12);
AXON_OFFSET_CHECK(Axon_Brain, m_uBrainFlags, 16);
AXON_OFFSET_CHECK(Axon_Brain, m_xMessageQueue, 20);
AXON_OFFSET_CHECK(Axon_Behaviour, m_uID, 4);
AXON_OFFSET_CHECK(Axon_Behaviour, m_uBehaviourFlags, 8);
AXON_OFFSET_CHECK(Axon_Behaviour, m_pxSibling, 12);
AXON_OFFSET_CHECK(Axon_Behaviour, m_pxChild, 16);
AXON_OFFSET_CHECK(Axon_Behaviour, m_pxStackChild, 20);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_pxMyServerActor, 40);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_pxMyClientActor, 44);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_iKnowledgeUpdateHandle, 48);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_pxKnowledgeSystem, 52);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_pxTacticalSystem, 56);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_uCurrentTargetGuid, 60);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_uCodeAnimFlags, 64);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_uStartGamesceneNode, 68);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_uCurrentGuardZone, 72);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_xCurrentDestination, 76);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_fMeleeBlockChance, 88);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_fRangedBlockChance, 92);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_uProjectBrainFlags, 96);
AXON_OFFSET_CHECK(Axon_Project_Brain, m_uMoveableFlags, 100);
#undef AXON_OFFSET_CHECK
#endif
