// Lighting system, up to 2048 lights. Reset and Shutdown remove every light (each removal moves the last light into
// the first slot); Reset also restores the default ambient colours and rebuilds the (now empty) static photon list.
// That list has one photon per light that affects the entities and has a range: shadow-volume photons take the shadow
// strength as colour, others the light's colour scaled by its brightness. The photons go into an AABB tree.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Light.h"
#include "Asura_Lighting_System.h"
#include "Asura_Photon.h"
#include "Asura_AABB_Tree.h"
#include "MSL_new.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Asura_Lighting_System::NumberOfActiveLights;
Asura_Light *Asura_Lighting_System::LightStorage;
float Asura_Lighting_System::AmbientR;
float Asura_Lighting_System::AmbientG;
float Asura_Lighting_System::AmbientB;
float Asura_Lighting_System::s_fBottomAmbientR;
float Asura_Lighting_System::s_fBottomAmbientG;
float Asura_Lighting_System::s_fBottomAmbientB;
float Asura_Lighting_System::s_fEntityAmbientR;
float Asura_Lighting_System::s_fEntityAmbientG;
float Asura_Lighting_System::s_fEntityAmbientB;
unsigned int Asura_Lighting_System::s_uEntityAmbientRGB;
bool Asura_Lighting_System::s_bUseHemisphereAmbient;

void Asura_Lighting_System::Initialise()
{
    // DOES_NOTHING: the original has code here (a 0 to 255 range) that compiles to nothing.
    float fMin = 0.0f;
    float fMax = 255.0f;
    Asura_Photon_System::Initialise();
}

void Asura_Lighting_System::Reset()
{
    for (int i = NumberOfActiveLights; i != 0; i--)
        new (LightStorage) Asura_Light(LightStorage[--NumberOfActiveLights]);
    NumberOfActiveLights = 0;
    AmbientR = 20.0f;
    AmbientG = 20.0f;
    AmbientB = 20.0f;
    s_fBottomAmbientR = 0.0f;
    s_fBottomAmbientG = 0.0f;
    s_fBottomAmbientB = 0.0f;
    s_fEntityAmbientR = 0.0f;
    s_fEntityAmbientG = 0.0f;
    s_fEntityAmbientB = 0.0f;
    s_uEntityAmbientRGB = 0;
    s_bUseHemisphereAmbient = false;
    MakeStaticPhotonsList();
    Asura_Photon_System::Reset();
    if (LightStorage) {
        delete[] LightStorage;
        LightStorage = 0;
    }
}

void Asura_Lighting_System::Shutdown()
{
    for (int i = NumberOfActiveLights; i != 0; i--)
        new (LightStorage) Asura_Light(LightStorage[--NumberOfActiveLights]);
    NumberOfActiveLights = 0;
    Asura_Photon_System::Shutdown();
    if (LightStorage) {
        delete[] LightStorage;
        LightStorage = 0;
    }
}

Asura_Light *Asura_Lighting_System::AllocateLight()
{
    Asura_Light *lightPtr = 0;
    if (NumberOfActiveLights != 2048) {
        lightPtr = &LightStorage[NumberOfActiveLights];
        NumberOfActiveLights++;
    }
    return lightPtr;
}

void Asura_Lighting_System::MakeStaticPhotonsList()
{
    delete[] Asura_Photon_System::s_pxStaticPhotonStorage;
    delete Asura_Photon_System::s_pxStaticPhotonTree;
    unsigned int uNumberOfStaticPhotons = 0;
    for (int i = 0; i < NumberOfActiveLights; i++) {
        if (LightStorage[i].AffectsEntities && LightStorage[i].Range > 0.0f) {
            uNumberOfStaticPhotons++;
        }
    }
    Asura_Photon_System::s_uNumberOfStaticPhotons = uNumberOfStaticPhotons;
    if (uNumberOfStaticPhotons == 0) {
        Asura_Photon_System::s_pxStaticPhotonStorage = 0;
        Asura_Photon_System::s_pxStaticPhotonTree = 0;
        return;
    }
    Asura_Photon_System::s_pxStaticPhotonStorage = new Asura_Photon[uNumberOfStaticPhotons];
    unsigned int uPhoton = 0;
    for (int i = 0; i < NumberOfActiveLights; i++) {
        const Asura_Light *xLight = &LightStorage[i];
        if (xLight->AffectsEntities && xLight->Range > 0.0f) {
            Asura_Photon *xPhoton = &Asura_Photon_System::s_pxStaticPhotonStorage[uPhoton];
            xPhoton->m_uFlags = 0;
            xPhoton->m_bActive = true;
            if (xLight->m_bIsShadowVolume) {
                xPhoton->m_fB = xPhoton->m_fG = xPhoton->m_fR = xLight->ShadowStrength;
            } else {
                float fScale = xLight->Brightness / 255.0f / 2.0f;
                xPhoton->SetColours(xLight->R * fScale, xLight->G * fScale, xLight->B * fScale);
            }
            xPhoton->m_xPosition.x = xLight->Position.x;
            xPhoton->m_xPosition.y = xLight->Position.y;
            xPhoton->m_xPosition.z = xLight->Position.z;
            xPhoton->m_fRange = xLight->Range;
            xPhoton->m_bUseBoundingBox = xLight->UseBoundingBox;
            if (xLight->UseBoundingBox)
                xPhoton->m_xBoundingBox = xLight->m_xBoundingBox;
            xPhoton->m_bIsShadowVolume = xLight->m_bIsShadowVolume;
            xPhoton->m_bIsStatic = true;
            uPhoton++;
        }
    }
    Asura_Photon_System::s_pxStaticPhotonTree =
        Asura_AABB_Tree_Creator::Create(uNumberOfStaticPhotons, Asura_Photon_System::AABBTreeCreateCallback);
}
