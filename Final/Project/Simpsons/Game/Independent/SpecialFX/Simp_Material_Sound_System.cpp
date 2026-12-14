// Material sound system. Per-material sound events: light footstep, heavy footstep, punch-wall, body-fall,
// slingshot impact (looked up once after load), plus one hand-grab event shared by all materials. Last four
// materials have no events.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Material_Sound_System.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Sound_Event.h"        // Asura_Sound_Event::m_fOuterRadius (+84)
#include "Axon_System.h"              // Axon_System::s_pxSoundRegistry, Axon_Sound_Registry
#include "Asura_Vector_3.h"

#ifndef NULL
#define NULL 0
#endif

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Sound events, indexed [material][sound type].
static const Asura_Sound_Event *s_axMaterialSoundEvents[SIMP_NUM_MATERIAL_TYPES][SIMP_NUM_MATERIAL_SOUND_TYPES];

// Plays a material's sound event at a position with the given volume. Slingshot impacts also get registered with
// the AI sound registry at the event's outer radius.
void Simp_Material_Sound_System::PlayEvent(SIMP_MATERIAL_TYPE eMaterialType, SIMP_MATERIAL_SOUNDEVENT_TYPE eSoundType,
                                           const Asura_Vector_3 *pxPos, const unsigned int uSourceGuid, float fVolume)
{
    const Asura_Sound_Event *pxEvent = s_axMaterialSoundEvents[eMaterialType][eSoundType];
    if (pxEvent)
    {
        Asura_Sound_Event_System::PlayEvent(pxEvent, NULL, pxPos, fVolume);

        if (eSoundType == SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT)
        {
            Axon_Sound_Registry *pxSoundRegistry = Axon_System::s_pxSoundRegistry;
            if (pxSoundRegistry)
            {
                // NOTE: the radius is read into a local before the call, as the build needs.
                float fRadius = pxEvent->m_fOuterRadius;
                pxSoundRegistry->RegisterSound(uSourceGuid, 0, *pxPos, fRadius, 2);
            }
        }
    }
}

// Post-load lookup of every material's sound events: five groups (one per sound type, materials in the same
// order each time), then the shared hand-grab event. Last four materials get none.
void Simp_Material_Sound_System::PostLoad_Initialise()
{
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_SOFT][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x9a253c20u, true);   // "code_footstep_light_candy_soft"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_HARD][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x9a2008e1u, true);   // "code_footstep_light_candy_hard"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CARPET][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xce8faf27u, true);   // "code_footstep_light_carpet"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CLOUD][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x383b2459u, true);   // "code_footstep_light_cloud"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CONCRETE][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x4672e9e1u, true);   // "code_footstep_light_concrete"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DEFAULT][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x3e702365u, true);
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DIRT][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xd88672e3u, true);   // "code_footstep_light_dirt"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRASS][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x387607dau, true);   // "code_footstep_light_grass"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRAVEL][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xd64afd63u, true);   // "code_footstep_light_gravel"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_ICE][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xfeba15afu, true);   // "code_footstep_light_ice"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_METAL][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x38c4f12bu, true);   // "code_footstep_light_metal"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_PUDDLE][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xe5d1fbdau, true);   // "code_footstep_light_puddle"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_RUBBER][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xe93abc0cu, true);   // "code_footstep_light_rubber"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_WOOD][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xd88f2c09u, true);   // "code_footstep_light_wood"

    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_SOFT][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x92dff7cfu, true);   // "code_footstep_heavy_candy_soft"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_HARD][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x92dac490u, true);   // "code_footstep_heavy_candy_hard"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CARPET][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc5a19a56u, true);   // "code_footstep_heavy_carpet"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CLOUD][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x50b7974au, true);   // "code_footstep_heavy_cloud"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CONCRETE][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc0b6c550u, true);
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DEFAULT][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x299b9e16u, true);   // "code_footstep_heavy_default"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DIRT][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x34275dd2u, true);   // "code_footstep_heavy_dirt"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRASS][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x50f27acbu, true);   // "code_footstep_heavy_grass"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRAVEL][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xcd5ce892u, true);   // "code_footstep_heavy_gravel"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_ICE][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xe8e890e0u, true);   // "code_footstep_heavy_ice"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_METAL][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x5141641cu, true);   // "code_footstep_heavy_metal"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_PUDDLE][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xdce3e709u, true);   // "code_footstep_heavy_puddle"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_RUBBER][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xe04ca73bu, true);   // "code_footstep_heavy_rubber"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_WOOD][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x343016f8u, true);   // "code_footstep_heavy_wood"

    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_SOFT][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x54834387u, true);   // "code_punch_candy_soft"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_HARD][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x547e1048u, true);   // "code_punch_candy_hard"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CARPET][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xf46f820eu, true);   // "code_punch_carpet"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CLOUD][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x3131d892u, true);   // "code_punch_cloud"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CONCRETE][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x73a99f08u, true);   // "code_punch_concrete"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DEFAULT][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xd48aad5eu, true);   // "code_punch_default"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DIRT][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x963bd38au, true);   // "code_punch_dirt"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRASS][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x316cbc13u, true);   // "code_punch_grass"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRAVEL][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xfc2ad04au, true);   // "code_punch_gravel"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_ICE][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xec128428u, true);   // "code_punch_ice"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_METAL][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x31bba564u, true);   // "code_punch_metal"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_PUDDLE][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x0bb1cec1u, true);   // "code_punch_puddle"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_RUBBER][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x0f1a8ef3u, true);   // "code_punch_rubber"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_WOOD][SIMP_MATERIAL_SOUND_PUNCH_WALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x96448cb0u, true);   // "code_punch_wood"

    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_SOFT][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7903efd4u, true);   // "code_bodyfall_candy_soft"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_HARD][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x78febc95u, true);   // "code_bodyfall_candy_hard"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CARPET][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc7a45cdbu, true);   // "code_bodyfall_carpet"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CLOUD][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x2fbff025u, true);   // "code_bodyfall_cloud"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CONCRETE][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x4d12fa95u, true);   // "code_bodyfall_concrete"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DEFAULT][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x67f12c31u, true);   // "code_bodyfall_default"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DIRT][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x2292fd97u, true);   // "code_bodyfall_dirt"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRASS][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x2ffad3a6u, true);   // "code_bodyfall_grass"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRAVEL][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xcf5fab17u, true);   // "code_bodyfall_gravel"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_ICE][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xe857647bu, true);   // "code_bodyfall_ice"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_METAL][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x3049bcf7u, true);   // "code_bodyfall_metal"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_PUDDLE][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xdee6a98eu, true);   // "code_bodyfall_puddle"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_RUBBER][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xe24f69c0u, true);   // "code_bodyfall_rubber"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_WOOD][SIMP_MATERIAL_SOUND_BODYFALL] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x229bb6bdu, true);   // "code_bodyfall_wood"

    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_SOFT][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x2e3cb54eu, true);   // "code_slingshot_bullet_impact_candy_soft"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_HARD][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x2e37820fu, true);   // "code_slingshot_bullet_impact_candy_hard"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CARPET][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x09beef55u, true);   // "code_slingshot_bullet_impact_carpet"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CLOUD][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x5b2c266bu, true);   // "code_slingshot_bullet_impact_cloud"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CONCRETE][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x72d2d68fu, true);   // "code_slingshot_bullet_impact_concrete"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DEFAULT][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x6928e8f7u, true);   // "code_slingshot_bullet_impact_default"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DIRT][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x4d43e691u, true);   // "code_slingshot_bullet_impact_dirt"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRASS][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x5b6709ecu, true);   // "code_slingshot_bullet_impact_grass"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRAVEL][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x117a3d91u, true);   // "code_slingshot_bullet_impact_gravel"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_ICE][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x2bc87441u, true);   // "code_slingshot_bullet_impact_ice"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_METAL][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x5bb5f33du, true);   // "code_slingshot_bullet_impact_metal"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_PUDDLE][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x21013c08u, true);   // "code_slingshot_bullet_impact_puddle"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_RUBBER][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x2469fc3au, true);   // "code_slingshot_bullet_impact_rubber"
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_WOOD][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x4d4c9fb7u, true);   // "code_slingshot_bullet_impact_wood"

    const Asura_Sound_Event *pSndEvnt = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x4568e74cu, true);   // "code_hand_grab_default"

    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_SOFT][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CANDY_HARD][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CARPET][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CLOUD][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CONCRETE][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DEFAULT][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_DIRT][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRASS][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GRAVEL][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_ICE][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_METAL][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_PUDDLE][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_RUBBER][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_WOOD][SIMP_MATERIAL_SOUND_HAND_GRAB] = pSndEvnt;

    // The last four materials have no events.
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_BLOOD][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_LAVA][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GOO][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CHOCOLATE][SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_BLOOD][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_LAVA][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GOO][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CHOCOLATE][SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_BLOOD][SIMP_MATERIAL_SOUND_PUNCH_WALL] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_LAVA][SIMP_MATERIAL_SOUND_PUNCH_WALL] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GOO][SIMP_MATERIAL_SOUND_PUNCH_WALL] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CHOCOLATE][SIMP_MATERIAL_SOUND_PUNCH_WALL] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_BLOOD][SIMP_MATERIAL_SOUND_BODYFALL] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_LAVA][SIMP_MATERIAL_SOUND_BODYFALL] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GOO][SIMP_MATERIAL_SOUND_BODYFALL] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CHOCOLATE][SIMP_MATERIAL_SOUND_BODYFALL] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_BLOOD][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_LAVA][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GOO][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CHOCOLATE][SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_BLOOD][SIMP_MATERIAL_SOUND_HAND_GRAB] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_LAVA][SIMP_MATERIAL_SOUND_HAND_GRAB] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_GOO][SIMP_MATERIAL_SOUND_HAND_GRAB] = NULL;
    s_axMaterialSoundEvents[SIMP_MATERIAL_TYPE_CHOCOLATE][SIMP_MATERIAL_SOUND_HAND_GRAB] = NULL;
}

// A material's sound event of one type.
const Asura_Sound_Event *Simp_Material_Sound_System::GetMaterialSoundEvent(SIMP_MATERIAL_TYPE eMaterialType,
                                                                          SIMP_MATERIAL_SOUNDEVENT_TYPE eSoundType)
{
    return s_axMaterialSoundEvents[eMaterialType][eSoundType];
}
