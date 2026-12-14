#include "Asura_MemoryManagement_System.h"
#include "Axon_System.h"
#include "Axon_Brain.h"
#include "Axon_RecoveredLayoutChecks.h"
#include "Axon_Gamescene_AnimTemplate_System.h"
#include "Asura_Timers.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template<class T> class AxonSystemListIterator {
public:
    explicit AxonSystemListIterator(const Asura_List<T> *source) {
        list = source;
        node = list->m_pxHead;
    }
    void Next() { node = node ? node->m_pxNext : list->m_pxHead; }
    const volatile Asura_List<T> *list;
    Asura_List_Node<T> *node;
};
Axon_System *Axon_System::s_pxAxonSystem;
Axon_Sound_Registry *Axon_System::s_pxSoundRegistry;
Asura_List<Axon_Brain> Axon_System::s_xBrainList;
Asura_Scheduler Axon_System::s_xBehaviourUpdateScheduler;
Asura_Scheduler Axon_System::s_xKnowledgeUpdateScheduler;

void Axon_System::Initialise()
{
    if (!s_pxAxonSystem) s_pxAxonSystem = Project_CreateAxonSystem();
    if (s_pxAxonSystem) s_pxAxonSystem->InitialiseThis();
}
void Axon_System::Update() { if (s_pxAxonSystem) s_pxAxonSystem->UpdateThis(); }
void Axon_System::Shutdown()
{
    if (s_pxAxonSystem) {
        s_pxAxonSystem->ShutdownThis();
        delete s_pxAxonSystem;
    }
}
void Axon_System::Reset() { if (s_pxAxonSystem) s_pxAxonSystem->ResetThis(); }
void Axon_System::PostLoadInitialise() { if (s_pxAxonSystem) s_pxAxonSystem->PostLoadInitialiseThis(); }
void Axon_System::InitialiseThis()
{
    Axon_Gamescene_AnimTemplate_System::Initialise();
    s_pxSoundRegistry = s_pxAxonSystem->CreateSoundRegistry();
    if (s_pxSoundRegistry) s_pxSoundRegistry->Initialise();
}
void Axon_System::UpdateThis()
{
    float fTimeslice = Asura_Timers::GetGameTimeSlice();
    for (AxonSystemListIterator<Axon_Brain> it(&s_xBrainList); it.node; it.Next())
        it.node->m_pxObject->DoPerFrameUpdate(fTimeslice);
    s_xBehaviourUpdateScheduler.Update();
    s_xKnowledgeUpdateScheduler.Update();
    if (s_pxSoundRegistry) s_pxSoundRegistry->Update();
}
void Axon_System::ShutdownThis()
{
    if (s_pxSoundRegistry) s_pxSoundRegistry->Shutdown();
    DestroySoundRegistry(s_pxSoundRegistry);
    Axon_Gamescene_AnimTemplate_System::Shutdown();
}
void Axon_System::ResetThis() { if (s_pxSoundRegistry) s_pxSoundRegistry->Clear(); }
void Axon_System::PostLoadInitialiseThis() {}
void Axon_System::DestroySoundRegistry(Axon_Sound_Registry *&pxRegistry)
{
    delete pxRegistry;
    pxRegistry = 0;
}
