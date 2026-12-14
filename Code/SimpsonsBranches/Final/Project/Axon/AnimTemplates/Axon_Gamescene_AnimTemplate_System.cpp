// Anim template system. Table of loaded templates, lookup by unique ID, and the clock anim sequences run on.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Gamescene_AnimTemplate_System.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// NOTE: the timer statics are read directly here rather than through the timer accessors, as in the original.
#include "Asura_Network.h"
#include "Asura_Timers.h"
unsigned int Axon_Gamescene_AnimTemplate_System::s_uNumberOfAnimTemplates;
Axon_Gamescene_AnimTemplate **Axon_Gamescene_AnimTemplate_System::s_ppxAnimTemplates;
void Axon_Gamescene_AnimTemplate_System::Initialise()
{
    s_uNumberOfAnimTemplates = 0;
    s_ppxAnimTemplates = 0;
}
void Axon_Gamescene_AnimTemplate_System::Shutdown()
{
    if (s_uNumberOfAnimTemplates) {
        for (unsigned int u=0; u<s_uNumberOfAnimTemplates; ++u)
            delete s_ppxAnimTemplates[u];
        free(s_ppxAnimTemplates);
        s_ppxAnimTemplates = 0;
        s_uNumberOfAnimTemplates = 0;
    }
}
void Axon_Gamescene_AnimTemplate_System::Reset()
{
    Shutdown();
    Initialise();
}
// Online: sequences run on the server's absolute time. Otherwise on the local scaled time.
float Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence()
{
    if (Asura_Network::s_bIsPlayingOnInternet)
        return Asura_Timers::s_fServerAbsoluteTime;
    return Asura_Timers::s_fLocalScaledTime;
}
void Axon_Gamescene_AnimTemplate_System::AllocateAnimTemplatePointers(unsigned int count)
{
    s_uNumberOfAnimTemplates = count;
    s_ppxAnimTemplates = static_cast<Axon_Gamescene_AnimTemplate **>(malloc(count * sizeof(*s_ppxAnimTemplates)));
}
void Axon_Gamescene_AnimTemplate_System::SetAnimTemplatePointer(unsigned int index, Axon_Gamescene_AnimTemplate *value)
{
    s_ppxAnimTemplates[index] = value;
}
// Index of the template with this unique ID, or 0xffffffff if none.
unsigned int Axon_Gamescene_AnimTemplate_System::GetIndexFromUniqueID(unsigned int uUniqueID)
{
    for (unsigned int i=0; i<s_uNumberOfAnimTemplates; ++i)
        if (s_ppxAnimTemplates[i]->m_uUniqueID == uUniqueID) return i;
    return 0xffffffff;
}
Axon_Gamescene_AnimTemplate *Axon_Gamescene_AnimTemplate_System::GetAnimTemplate(unsigned int index)
{
    return s_ppxAnimTemplates[index];
}
