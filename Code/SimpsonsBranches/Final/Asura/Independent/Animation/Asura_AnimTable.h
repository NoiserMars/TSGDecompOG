#ifndef ASURA_ANIMTABLE_H
#define ASURA_ANIMTABLE_H

// Animation tables. Per weapon state, primary state and secondary state: the animation ID to play plus mirrored /
// reversed flags.
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ResourceAllocator.h"

// Playback flags of one animation-table entry, packed in a byte.
class Asura_AnimTable_AnimFlags {
public:
    union {
        unsigned char m_ucAllFlags;
        struct {
            unsigned char m_bMirrored : 1;
            unsigned char m_bReversed : 1;
            unsigned char m_ucUnusedFlags : 6;
        };
    };
};
typedef char AnimFlagsSize[sizeof(Asura_AnimTable_AnimFlags) == 1 ? 1 : -1];

// Named animation table. IDs stored per weapon state (two at most) as a primary x secondary grid; arrays are
// allocated under the animation resource as entries get set.
class Asura_AnimTable {
public:
    Asura_AnimTable()
        : m_uNameHash(0),
          m_ppxAnimFlags(0),
          m_uNoOfWeaponStates(0),
          m_uNoOfPrimaryStates(0),
          m_uNoOfSecondaryStates(0)
    {
        m_appuAnimIDs[0] = 0;
        m_appuAnimIDs[1] = 0;
    }
    // Frees every weapon state's ID grid and flag array under the animation resource, clearing each pointer.
    ~Asura_AnimTable()
    {
        if (m_uNoOfWeaponStates)
        {
            Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);
            for (unsigned int uWeaponState = 0; uWeaponState < m_uNoOfWeaponStates; ++uWeaponState)
            {
                if (m_appuAnimIDs[uWeaponState])
                {
                    for (unsigned int uPrimaryState = 0; uPrimaryState < m_uNoOfPrimaryStates; ++uPrimaryState)
                    {
                        unsigned int *&rpuAnimIDs = m_appuAnimIDs[uWeaponState][uPrimaryState];
                        if (rpuAnimIDs)
                        {
                            delete[] rpuAnimIDs;
                            rpuAnimIDs = 0;
                        }
                    }
                    if (m_appuAnimIDs[uWeaponState])
                    {
                        delete[] m_appuAnimIDs[uWeaponState];
                        m_appuAnimIDs[uWeaponState] = 0;
                    }
                }
                if (m_ppxAnimFlags)
                {
                    Asura_AnimTable_AnimFlags *&rpxAnimFlags = m_ppxAnimFlags[uWeaponState];
                    if (rpxAnimFlags)
                    {
                        delete[] rpxAnimFlags;
                        rpxAnimFlags = 0;
                    }
                }
            }
            if (m_ppxAnimFlags)
            {
                delete[] m_ppxAnimFlags;
                m_ppxAnimFlags = 0;
            }
            Asura_ResourceAllocator::PopResource();
        }
    }
    void SetNameAndStateCounts(unsigned int uNameHash, unsigned int uNoOfPrimaryStates, unsigned int uNoOfSecondaryStates)
    {
        m_uNameHash = uNameHash;
        m_uNoOfPrimaryStates = uNoOfPrimaryStates;
        m_uNoOfSecondaryStates = uNoOfSecondaryStates;
    }

    // Whether IDs have been allocated for this weapon state.
    bool IsWeaponStateAllocated(unsigned int uWeaponState) const
    {
        return uWeaponState < 2 && m_appuAnimIDs[uWeaponState] != 0;
    }
    // Returns the animation ID for the three states, or 3507 when any of them is out of range.
    unsigned int GetAnimID(unsigned int uWeaponState, unsigned int uPrimaryState, unsigned int uSecondaryState) const
    {
        if (uWeaponState >= m_uNoOfWeaponStates) return 3507;
        if (uPrimaryState >= m_uNoOfPrimaryStates) return 3507;
        if (uSecondaryState >= m_uNoOfSecondaryStates) return 3507;
        return m_appuAnimIDs[uWeaponState][uPrimaryState][uSecondaryState];
    }
    // Sets one entry; the weapon state's grid is allocated (and cleared) on first use.
    void SetAnimID(unsigned int uWeaponState, unsigned int uPrimaryState, unsigned int uSecondaryState, unsigned int uAnimID)
    {
        if (uWeaponState < 2)
        {
            if (!m_appuAnimIDs[uWeaponState])
            {
                m_uNoOfWeaponStates = (uWeaponState + 1 > m_uNoOfWeaponStates) ? uWeaponState + 1 : m_uNoOfWeaponStates;
                Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);
                m_appuAnimIDs[uWeaponState] = !m_uNoOfPrimaryStates ? 0 : new unsigned int *[m_uNoOfPrimaryStates];
                for (unsigned int uPrimary = 0; uPrimary < m_uNoOfPrimaryStates; uPrimary++)
                {
                    m_appuAnimIDs[uWeaponState][uPrimary] =
                        !m_uNoOfSecondaryStates ? 0 : new unsigned int[m_uNoOfSecondaryStates];
                    for (unsigned int uSecondary = 0; uSecondary < m_uNoOfSecondaryStates; uSecondary++)
                    {
                        m_appuAnimIDs[uWeaponState][uPrimary][uSecondary] = 0;
                    }
                }
                Asura_ResourceAllocator::PopResource();
            }
            if (uPrimaryState < m_uNoOfPrimaryStates && uSecondaryState < m_uNoOfSecondaryStates)
            {
                m_appuAnimIDs[uWeaponState][uPrimaryState][uSecondaryState] = uAnimID;
            }
        }
    }
    // Returns the entry's flags, or the shared default flags when there are none for it.
    const Asura_AnimTable_AnimFlags &GetAnimFlags(unsigned int uWeaponState, unsigned int uPrimaryState,
                                                  unsigned int uSecondaryState) const
    {
        if (m_ppxAnimFlags && uWeaponState < m_uNoOfWeaponStates && uPrimaryState < m_uNoOfPrimaryStates &&
            uSecondaryState < m_uNoOfSecondaryStates)
        {
            return m_ppxAnimFlags[uWeaponState][uPrimaryState * m_uNoOfSecondaryStates + uSecondaryState];
        }
        return s_xDefaultAnimFlags;
    }
    // Allocates the flag array of one weapon state (and the two-entry flag list on first use).
    void AllocateAnimFlags(unsigned int uWeaponState)
    {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);
        if (!m_ppxAnimFlags)
        {
            m_ppxAnimFlags = new Asura_AnimTable_AnimFlags *[2];
            m_ppxAnimFlags[0] = 0;
            m_ppxAnimFlags[1] = 0;
        }
        Asura_AnimTable_AnimFlags *&rpxAnimFlags = m_ppxAnimFlags[uWeaponState];
        if (!rpxAnimFlags)
        {
            if (!(m_uNoOfPrimaryStates * m_uNoOfSecondaryStates))
                rpxAnimFlags = 0;
            else
                rpxAnimFlags = new Asura_AnimTable_AnimFlags[m_uNoOfPrimaryStates * m_uNoOfSecondaryStates];
        }
        Asura_ResourceAllocator::PopResource();
    }
    // Allocates the flag arrays of every weapon state.
    void AllocateAllAnimFlags()
    {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);
        if (!m_uNoOfWeaponStates)
            m_ppxAnimFlags = 0;
        else
            m_ppxAnimFlags = new Asura_AnimTable_AnimFlags *[m_uNoOfWeaponStates];
        for (unsigned int uWeaponState = 0; uWeaponState < m_uNoOfWeaponStates; uWeaponState++)
        {
            Asura_AnimTable_AnimFlags *&rpxAnimFlags = m_ppxAnimFlags[uWeaponState];
            if (!(m_uNoOfPrimaryStates * m_uNoOfSecondaryStates))
                rpxAnimFlags = 0;
            else
                rpxAnimFlags = new Asura_AnimTable_AnimFlags[m_uNoOfPrimaryStates * m_uNoOfSecondaryStates];
        }
        Asura_ResourceAllocator::PopResource();
    }

    static Asura_AnimTable_AnimFlags s_xDefaultAnimFlags;

    unsigned int m_uNameHash;                           // 0x00
    unsigned int **m_appuAnimIDs[2];                    // 0x04 the ID grid of each weapon state
    Asura_AnimTable_AnimFlags **m_ppxAnimFlags;         // 0x0C the flag array of each weapon state
    unsigned int m_uNoOfWeaponStates;                   // 0x10
    unsigned int m_uNoOfPrimaryStates;                  // 0x14
    unsigned int m_uNoOfSecondaryStates;                // 0x18
};
// Layout checks
typedef char AsuraAnimTableSize[sizeof(Asura_AnimTable) == 28 ? 1 : -1];
#define ASURA_ANIMTABLE_OFFSET(field, offset) \
    typedef char AsuraAnimTable_##field[(unsigned)&((Asura_AnimTable *)0)->field == offset ? 1 : -1]
ASURA_ANIMTABLE_OFFSET(m_uNameHash, 0);
ASURA_ANIMTABLE_OFFSET(m_appuAnimIDs, 4);
ASURA_ANIMTABLE_OFFSET(m_ppxAnimFlags, 12);
ASURA_ANIMTABLE_OFFSET(m_uNoOfWeaponStates, 16);
ASURA_ANIMTABLE_OFFSET(m_uNoOfPrimaryStates, 20);
ASURA_ANIMTABLE_OFFSET(m_uNoOfSecondaryStates, 24);
#undef ASURA_ANIMTABLE_OFFSET

#endif
