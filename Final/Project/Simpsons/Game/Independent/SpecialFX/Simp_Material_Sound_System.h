#ifndef SIMP_MATERIAL_SOUND_SYSTEM_H
#define SIMP_MATERIAL_SOUND_SYSTEM_H

#include "Simp_Material_Enums.h"

class Asura_Vector_3;
class Asura_Sound_Event;

// Material sound per contact type (footsteps, punches, body falls, slingshot hits, hand grabs). Sound events are
// looked up after a level loads.
class Simp_Material_Sound_System {
public:
    static void PlayEvent(SIMP_MATERIAL_TYPE eMaterialType, SIMP_MATERIAL_SOUNDEVENT_TYPE eSoundType,
                          const Asura_Vector_3 *pxPos, const unsigned int uSourceGuid, float fVolume);
    static void PostLoad_Initialise();
    static const Asura_Sound_Event *GetMaterialSoundEvent(SIMP_MATERIAL_TYPE eMaterialType,
                                                         SIMP_MATERIAL_SOUNDEVENT_TYPE eSoundType);
};

#endif
