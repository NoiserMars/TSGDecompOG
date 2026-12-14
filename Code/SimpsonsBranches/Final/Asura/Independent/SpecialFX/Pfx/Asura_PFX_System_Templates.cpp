// Particle system templates. Particle, source and effect templates added under their name hashes, looked up, and
// cleared together.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_HashTree.h"
#include "Asura_PFX_Effect.h"
#include "Asura_PFX_Templates.h"
#include "Asura_PFX_Classes.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Deletes every template and empties the trees.
void Asura_PFX_System::ClearAllTemplates()
{
    while (s_uNumParticleTemps)
    {
        s_uNumParticleTemps--;
        delete s_ppxParticleTempStorage[s_uNumParticleTemps];
    }
    s_uFirstSortedTranslucentTemp = 0;
    s_xParticleTempTree.Reset();

    while (s_uNumSourceTemps)
    {
        s_uNumSourceTemps--;
        delete s_ppxSourceTempStorage[s_uNumSourceTemps];
    }
    s_xSourceTempTree.Reset();

    while (s_uNumEffectTemps)
    {
        s_uNumEffectTemps--;
        delete s_ppxEffectTempStorage[s_uNumEffectTemps];
    }
    s_xEffectTempTree.Reset();
}

// Added only while there's room and the name hash is new; it takes the next index.
inline bool Asura_PFX_System::CanParticleTemplateBeAdded(unsigned int uNameHash)
{
    if (s_uNumParticleTemps >= 1024)
    {
        return false;
    }
    int iIndex;
    if (s_xParticleTempTree.FindNodeIndexByHash(uNameHash, true, iIndex))
    {
        return false;
    }
    return iIndex == s_uNumParticleTemps;
}

inline bool Asura_PFX_System::CanSourceTemplateBeAdded(unsigned int uNameHash)
{
    if (s_uNumSourceTemps >= 1024)
    {
        return false;
    }
    int iIndex;
    if (s_xSourceTempTree.FindNodeIndexByHash(uNameHash, true, iIndex))
    {
        return false;
    }
    return iIndex == s_uNumSourceTemps;
}

inline bool Asura_PFX_System::CanEffectTemplateBeAdded(unsigned int uNameHash)
{
    if (s_uNumEffectTemps >= 512)
    {
        return false;
    }
    int iIndex;
    if (s_xEffectTempTree.FindNodeIndexByHash(uNameHash, true, iIndex))
    {
        return false;
    }
    return iIndex == s_uNumEffectTemps;
}

// Adds a particle template. Sorted list: opaque templates first, translucent after; a new one goes next to the first
// template using the same texture.
int Asura_PFX_System::AddParticleTemplate(unsigned int uNameHash, Asura_PFX_Particle_Template *pxTemplate)
{
    if (CanParticleTemplateBeAdded(uNameHash))
    {
        unsigned int uInsertPoint, uShuffle;
        if (pxTemplate->m_eTranslucency == ASURA_TRANSLUCENCY_OFF)
        {
            for (uInsertPoint = 0; uInsertPoint < s_uFirstSortedTranslucentTemp; uInsertPoint++)
            {
                if (pxTemplate->m_iTextureHandle == s_ppxParticleTempStorageSorted[uInsertPoint]->m_iTextureHandle)
                {
                    break;
                }
            }
            s_uFirstSortedTranslucentTemp++;
        }
        else
        {
            for (uInsertPoint = s_uFirstSortedTranslucentTemp; uInsertPoint < s_uNumParticleTemps; uInsertPoint++)
            {
                if (pxTemplate->m_iTextureHandle == s_ppxParticleTempStorageSorted[uInsertPoint]->m_iTextureHandle)
                {
                    break;
                }
            }
        }
        for (uShuffle = s_uNumParticleTemps; uShuffle > uInsertPoint; uShuffle--)
        {
            s_ppxParticleTempStorageSorted[uShuffle] = s_ppxParticleTempStorageSorted[uShuffle - 1];
        }
        s_ppxParticleTempStorageSorted[uInsertPoint] = pxTemplate;
        s_ppxParticleTempStorage[s_uNumParticleTemps] = pxTemplate;
        return s_uNumParticleTemps++;
    }
    return -1;
}

int Asura_PFX_System::AddSourceTemplate(unsigned int uNameHash, Asura_PFX_Source_Template *pxTemplate)
{
    if (CanSourceTemplateBeAdded(uNameHash))
    {
        s_ppxSourceTempStorage[s_uNumSourceTemps] = pxTemplate;
        return s_uNumSourceTemps++;
    }
    return -1;
}

int Asura_PFX_System::AddEffectTemplate(unsigned int uNameHash, Asura_PFX_Effect_Template *pxTemplate)
{
    if (CanEffectTemplateBeAdded(uNameHash))
    {
        s_ppxEffectTempStorage[s_uNumEffectTemps] = pxTemplate;
        return s_uNumEffectTemps++;
    }
    return -1;
}

Asura_PFX_Particle_Template *Asura_PFX_System::GetParticleTempByHash(unsigned int uHash)
{
    int iIndex = -1;
    if (s_xParticleTempTree.FindNodeIndexByHash(uHash, false, iIndex) && s_ppxParticleTempStorage)
    {
        return s_ppxParticleTempStorage[iIndex];
    }
    return 0;
}

Asura_PFX_Source_Template *Asura_PFX_System::GetSourceTempByHash(unsigned int uHash)
{
    int iIndex = -1;
    if (s_xSourceTempTree.FindNodeIndexByHash(uHash, false, iIndex) && s_ppxSourceTempStorage)
    {
        return s_ppxSourceTempStorage[iIndex];
    }
    return 0;
}

Asura_PFX_Effect_Template *Asura_PFX_System::GetEffectTempByHash(unsigned int uHash)
{
    int iIndex = -1;
    if (s_xEffectTempTree.FindNodeIndexByHash(uHash, false, iIndex) && s_ppxEffectTempStorage)
    {
        return s_ppxEffectTempStorage[iIndex];
    }
    return 0;
}

bool Asura_PFX_System::DoesSourceHashExist(unsigned int uNameHash)
{
    int iIndex;
    return s_xSourceTempTree.FindNodeIndexByHash(uNameHash, false, iIndex);
}
