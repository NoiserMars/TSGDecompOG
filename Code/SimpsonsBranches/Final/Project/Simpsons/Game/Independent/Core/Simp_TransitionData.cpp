// Level-transition snapshot. What the player characters carry from one level to the next: Bart's ammo, Homer's
// calories and gummi, Marge's mob, every character's power. Plus the level timer and death count.
#include "Asura_MemoryManagement_System.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_HashedList.h"
#include "Simp_TransitionData.h"
#include "Simp_ServerEntity_Bart.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerEntity_Lisa.h"
#include "Simp_ServerEntity_Marge.h"
#include "Simp_Game_Core.h"

// Clears the snapshot, then records each player character that's present: power and presence bit for each, plus
// Bart's ammo, Homer's calories and gummi and Marge's mob. Then the level timer and death count, and the valid bit.
void Simp_TransitionData::SaveData()
{
    m_uFlags = 0;
    for (int i = 0; i < 6; ++i) m_afPlayerResources[i] = 0.0f;
    for (int j = 0; j < 46; ++j) m_auPlayerInventory[j] = 0;
    m_fLevelTimer = 0.0f;
    m_uNumDeaths = 0;

    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Bart> xIt(&Simp_ServerEntity_Bart::s_xList); !xIt.Done(); xIt.Next())
    {
        Simp_ServerEntity_Bart *pxBart = (Simp_ServerEntity_Bart *)xIt.GetCurrent();
        for (unsigned int uAmmoType = 0; uAmmoType < 38; ++uAmmoType)
        {
            m_auBartAmmo[uAmmoType] = pxBart->GetAmmoCount((SIMP_PROJECTILE)uAmmoType);
        }
        m_fBartPower = pxBart->m_fPower;
        m_bBart = true;
    }

    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Homer> xIt(&Simp_ServerEntity_Homer::s_xList); !xIt.Done(); xIt.Next())
    {
        const Simp_ServerEntity_Homer *pxHomer = xIt.GetCurrent();
        m_fHomerCalories = pxHomer->m_fHomerCalories;
        m_fHomerGummi = pxHomer->m_fGummi;
        m_fHomerPower = pxHomer->m_fPower;
        m_bHomer = true;
    }

    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Lisa> xIt(&Simp_ServerEntity_Lisa::s_xList); !xIt.Done(); xIt.Next())
    {
        const Simp_ServerEntity_Lisa *pxLisa = xIt.GetCurrent();
        m_fLisaPower = pxLisa->m_fPower;
        m_bLisa = true;
    }

    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Marge> xIt(&Simp_ServerEntity_Marge::s_xList); !xIt.Done(); xIt.Next())
    {
        const Simp_ServerEntity_Marge *pxMarge = xIt.GetCurrent();
        pxMarge->HandleTransitionSave(m_xMobSkinHashes, 8);
        m_fMargePower = pxMarge->m_fPower;
        m_bMarge = true;
    }

    m_fLevelTimer = Simp_Game_Core::s_fLevelTimer;
    m_uNumDeaths = Simp_Game_Core::s_uNumDeaths;
    m_bValid = true;
}

// Applies a valid snapshot. Each character's power, plus Bart's ammo (written straight into the entity's array),
// Homer's calories and gummi and Marge's mob. Then the level timer and death count.
void Simp_TransitionData::LoadData() const
{
    if (m_bValid)
    {
        for (Asura_Hashed_List_It<Simp_ServerEntity_Bart> xIt(&Simp_ServerEntity_Bart::s_xList); !xIt.Done(); xIt.Next())
        {
            Simp_ServerEntity_Bart *pxBart = xIt.GetCurrent();
            for (unsigned int uAmmoType = 0; uAmmoType < 38; ++uAmmoType)
            {
                pxBart->m_auAmmoCounts[(SIMP_PROJECTILE)uAmmoType] = m_auBartAmmo[uAmmoType];
            }
            pxBart->m_fPower = m_fBartPower;
        }

        for (Asura_Hashed_List_It<Simp_ServerEntity_Homer> xIt(&Simp_ServerEntity_Homer::s_xList); !xIt.Done(); xIt.Next())
        {
            Simp_ServerEntity_Homer *pxHomer = xIt.GetCurrent();
            pxHomer->m_fHomerCalories = m_fHomerCalories;
            pxHomer->m_fGummi = m_fHomerGummi;
            pxHomer->m_fPower = m_fHomerPower;
        }

        for (Asura_Hashed_List_It<Simp_ServerEntity_Lisa> xIt(&Simp_ServerEntity_Lisa::s_xList); !xIt.Done(); xIt.Next())
        {
            Simp_ServerEntity_Lisa *pxLisa = xIt.GetCurrent();
            pxLisa->m_fPower = m_fLisaPower;
        }

        for (Asura_Hashed_List_It<Simp_ServerEntity_Marge> xIt(&Simp_ServerEntity_Marge::s_xList); !xIt.Done(); xIt.Next())
        {
            Simp_ServerEntity_Marge *pxMarge = xIt.GetCurrent();
            pxMarge->HandleTransitionLoad(m_xMobSkinHashes, 8);
            pxMarge->m_fPower = m_fMargePower;
        }

        Simp_Game_Core::s_fLevelTimer = m_fLevelTimer;
        Simp_Game_Core::s_uNumDeaths = m_uNumDeaths;
    }
}
