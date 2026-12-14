// Project AI sound registry. A sound already registered for the same source and type gets refreshed in place
// rather than added again.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Sound_Registry.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline Axon_Sound_Registry::~Axon_Sound_Registry() {}
inline Axon_Project_Sound_Registry::~Axon_Project_Sound_Registry() {}
Axon_Project_Sound_Registry::Axon_Project_Sound_Registry() {}
void Axon_Project_Sound_Registry::RegisterSound(unsigned int source, unsigned int classification,
                                               const Asura_Vector_3 &position, float range, unsigned int type)
{
    Asura_List_Node<SoundEntry> *node;
    Asura_List_Node<SoundEntry> *head=m_xEntryList.m_pxHead;
    node=head;
    for (; node; node=node ? node->m_pxNext : head) {
        SoundEntry *pxEntry=node->m_pxObject;
        if (pxEntry && pxEntry->m_uSourceGuid == source && pxEntry->m_uSoundType == type) {
            pxEntry->m_xPosition=position;
            pxEntry->m_fRange=range;
            pxEntry->m_fLifeTime=s_fSoundDuration;
            return;
        }
    }
    Axon_Sound_Registry::RegisterSound(source, classification, position, range, type);
}
