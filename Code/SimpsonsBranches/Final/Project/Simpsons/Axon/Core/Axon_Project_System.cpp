// Project AI system. Sets up and shuts down the brain, route, knowledge and tactical pools, updates the mob centre
// once a second, and reports whether any NPC is fighting the player.
#include "Asura_MemoryManagement_System.h"
#include "Axon_System.h"
#include "Axon_Project_Brain.h"
#include "Axon_Gamescene_AnimSequenceData.h"
#include "Axon_RecoveredLayoutChecks.h"
#include "Asura_Timers.h"
#include "Asura_HashedList.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
inline Axon_System::~Axon_System() {}

class Asura_ResizingMempool_Node {
public:
    ~Asura_ResizingMempool_Node();
    unsigned char *m_pucMemoryPool, **m_pucNextFreeElement;
    unsigned int m_uNumberOfAllocatedBlocks;
    Asura_ResizingMempool_Node *m_pxNextNode;
};
// NOTE: the pool dtor frees the first four nodes of its list in place and deletes the rest through the node dtor,
// same as the original build.
template<int Depth> struct AxonPoolCleanup;
template<> struct AxonPoolCleanup<4> {
    __attribute__((always_inline)) static inline void Destroy(Asura_ResizingMempool_Node *node) {
        Asura_ResizingMempool_Node *second, *third, *fourth;
        if (node) {
            free(node->m_pucMemoryPool);
            second = node->m_pxNextNode;
            if (second) {
                free(second->m_pucMemoryPool);
                third = second->m_pxNextNode;
                if (third) {
                    free(third->m_pucMemoryPool);
                    fourth = third->m_pxNextNode;
                    if (fourth) {
                        free(fourth->m_pucMemoryPool);
                        delete fourth->m_pxNextNode;
                        free(fourth);
                    }
                    free(third);
                }
                free(second);
            }
            free(node);
        }
    }
};
class Asura_ResizingMempool {
public:
    Asura_ResizingMempool(unsigned int count, unsigned int bytes)
        : m_pxHeadOfPoolList(0), m_uNumberOfElementsPerPool(count), m_uSizeOfElementInBytes(bytes) {}
    ~Asura_ResizingMempool() { AxonPoolCleanup<4>::Destroy(m_pxHeadOfPoolList); }
    Asura_ResizingMempool_Node *m_pxHeadOfPoolList;
    unsigned int m_uNumberOfElementsPerPool, m_uSizeOfElementInBytes;
};
class Axon_Knowledge;
template<class T> class Axon_Knowledge_System {
public:
    static int s_iMempoolPageSize;
    static Asura_ResizingMempool *s_pxKnowledgeMempool;
};
template<class T> int Axon_Knowledge_System<T>::s_iMempoolPageSize = 8;

// Only the members this file calls are declared here.
class Axon_Project_Route_Manager {
public:
    static void InitialiseRouteMempool();
    static void ShutdownRouteMempool();
    static void UpdateMobCentre();
};
class Axon_Project_Tactical_System {
public:
    static void AllocateStaticArrays();
    static void DeleteStaticArrays();
    static void UpdateTargetBeingAttackedTimers();
};
#include "Axon_ActorViews.h"
#include "Asura_Guid.h"

// This file's iterator over the NPC hash list.
class AxonCombatIterationState {
public:
    AxonCombatIterationState() {}
    void NextInitial() {
        if (m_pxCurrentNode) goto advance;
        for (; m_uHashIndex < m_pxList->m_uHashSize; ++m_uHashIndex) {
            m_pxCurrentNode = m_pxList->m_ppxHeadOfList[m_uHashIndex];
            while (m_pxCurrentNode) {
                if (!m_pxCurrentNode->m_bDeleted) return;
advance:
                m_pxCurrentNode = static_cast<const volatile AxonCombatIterationState *>(this)->m_pxCurrentNode->m_pxNext;
            }
        }
    }
    void Next() {
        if (m_pxCurrentNode) goto advance;
        for (; m_uHashIndex < m_pxList->m_uHashSize; ++m_uHashIndex) {
            m_pxCurrentNode = m_pxList->m_ppxHeadOfList[m_uHashIndex];
            while (m_pxCurrentNode) {
                if (!m_pxCurrentNode->m_bDeleted) return;
advance:
                m_pxCurrentNode = m_pxCurrentNode->m_pxNext;
            }
        }
    }
    Asura_Hashed_List<Simp_ServerActor_NPC> *m_pxList;
    unsigned int m_uHashIndex;
    Asura_Hashed_Node<Simp_ServerActor_NPC> *m_pxCurrentNode;
};
class AxonCombatIterator : public AxonCombatIterationState {
public:
    // NOTE: the null test on this is written as an integer test. The original build needs it.
    ~AxonCombatIterator() { if (reinterpret_cast<unsigned long>(this)) m_pxList->FinishIteration(); }
    AxonCombatIterator(const Asura_Hashed_List<Simp_ServerActor_NPC> *list) {
        m_pxList = const_cast<Asura_Hashed_List<Simp_ServerActor_NPC> *>(list);
        m_pxList->StartIteration();
        m_uHashIndex = 0;
        m_pxCurrentNode = 0;
        NextInitial();
    }
    const Simp_ServerActor_NPC *GetCurrent() const { return m_pxCurrentNode->m_pxObject; }
    Asura_Hashed_Node<Simp_ServerActor_NPC> *GetNode() const { return m_pxCurrentNode; }
};
typedef char AxonCombatIteratorSize[sizeof(AxonCombatIterator)==12?1:-1];

Axon_System *Axon_System::Project_CreateAxonSystem() { return new Axon_Project_System; }
void Axon_Project_System::InitialiseThis()
{
    Axon_System::InitialiseThis();
    Axon_Project_Brain::DetermineLargestBehaviourSize();
    Axon_Project_Brain::InitialiseMempools();
    Axon_Project_Route_Manager::InitialiseRouteMempool();
    if (!Axon_Knowledge_System<Axon_Knowledge>::s_pxKnowledgeMempool)
        Axon_Knowledge_System<Axon_Knowledge>::s_pxKnowledgeMempool =
            new Asura_ResizingMempool(Axon_Knowledge_System<Axon_Knowledge>::s_iMempoolPageSize, 56);
    Axon_Project_Tactical_System::AllocateStaticArrays();
    Axon_Project_Brain::AddConsoleCommands();
}
void Axon_Project_System::ShutdownThis()
{
    Axon_System::ShutdownThis();
    if (Axon_Knowledge_System<Axon_Knowledge>::s_pxKnowledgeMempool) {
        delete Axon_Knowledge_System<Axon_Knowledge>::s_pxKnowledgeMempool;
        Axon_Knowledge_System<Axon_Knowledge>::s_pxKnowledgeMempool = 0;
    }
    Axon_Project_Route_Manager::ShutdownRouteMempool();
    Axon_Project_Brain::ShutdownMempools();
    Axon_Project_Tactical_System::DeleteStaticArrays();
}
void Axon_Project_System::UpdateThis()
{
    Axon_System::UpdateThis();
    m_fUpdateMobCentreTimer -= Asura_Timers::GetGameTimeSlice();
    if (m_fUpdateMobCentreTimer <= 0.0f) {
        Axon_Project_Route_Manager::UpdateMobCentre();
        m_fUpdateMobCentreTimer = 1.0f;
    }
    Axon_Project_Tactical_System::UpdateTargetBeingAttackedTimers();
}
Axon_Sound_Registry *Axon_Project_System::CreateSoundRegistry() { return new Axon_Project_Sound_Registry; }
// NOTE: the original is compiled with copy propagation off here.
// A player-hostile NPC counts as fighting if it's active, alive and running one of the combat behaviours.
bool Axon_Project_System::IsEngagedInPlayerCombat()
{
    for (AxonCombatIterator it(&Simp_ServerActor_NPC::s_xList); it.GetNode(); it.Next()) {
        const Simp_ServerActor_NPC *actor = it.GetCurrent();
        if (!actor) continue;
        if (!actor->m_bIsActive) continue;
        if (actor->IsDead()) continue;
        if (actor->IsHostileTowards(SIMP_ALLEGIANCE_PLAYER)) {
            Axon_Project_Brain *brain = actor->m_pxBrain;
            Axon_Behaviour *behaviour = brain->m_pxFirstBehaviour;
            if (brain && behaviour) {
                if (behaviour->GetType() == 5) {
                    if (brain->m_uCurrentTargetGuid != ASURA_GUID_UNREGISTERED && brain->m_bCanGamesceneFire) return true;
                } else {
                    while (behaviour) {
                        unsigned int type = behaviour->GetType();
                        if (type == 1000 || type == 1015 || type == 1023 || type == 1024 || type == 1005 || type == 1012)
                            return true;
                        behaviour = behaviour->m_pxChild;
                    }
                }
            }
        }
    }
    return false;
}
