#ifndef ASURA_LIGHTING_SYSTEM_H
#define ASURA_LIGHTING_SYSTEM_H

class Asura_Light;

//-----------------------------------------------------------------------------
// Purpose: Lighting system (static service).
//-----------------------------------------------------------------------------
// Light storage, ambient colours (general, bottom, entity; optional hemisphere ambient), static photon list.
class Asura_Lighting_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static Asura_Light *AllocateLight();
    static void MakeStaticPhotonsList();
    static int NumberOfActiveLights;
    static Asura_Light *LightStorage;
    static float AmbientR;
    static float AmbientG;
    static float AmbientB;
    static float s_fBottomAmbientR;
    static float s_fBottomAmbientG;
    static float s_fBottomAmbientB;
    static float s_fEntityAmbientR;
    static float s_fEntityAmbientG;
    static float s_fEntityAmbientB;
    static unsigned int s_uEntityAmbientRGB;
    static bool s_bUseHemisphereAmbient;
};

#endif
