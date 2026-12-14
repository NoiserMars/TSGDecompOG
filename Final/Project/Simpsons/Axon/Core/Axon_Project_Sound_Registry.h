#ifndef AXON_PROJECT_SOUND_REGISTRY_H
#define AXON_PROJECT_SOUND_REGISTRY_H
#include "Axon_NativeSupport.h"
#include "Asura_List.h"
#include "Axon_Sound_Registry.h"
// Records the sounds the AI can hear.
class Axon_Project_Sound_Registry : public Axon_Sound_Registry {
public:
    Axon_Project_Sound_Registry();
    virtual ~Axon_Project_Sound_Registry();
    virtual void RegisterSound(unsigned int source, unsigned int classification, const Asura_Vector_3 &position, float range, unsigned int type);
};
typedef char AxonSoundRegistrySize[sizeof(Axon_Project_Sound_Registry)==32?1:-1];
#endif
