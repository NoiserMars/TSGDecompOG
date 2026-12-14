// Animation table chunks: the per-character table (each weapon state's primary and secondary anim IDs and flags) and
// the exported table. A slave table takes the master table's animation wherever it holds 48.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_AnimationTable.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_FileAccess.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Mem.h"
#include "Asura_AnimTable_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

typedef char ChunkAnimationTableSize[sizeof(Asura_Chunk_AnimationTable) == 24 ? 1 : -1];

// Adds a new table for an exported chunk.
static inline Asura_AnimTable *AddExportedTable(unsigned int uNameHash, unsigned int uNumPrimary, unsigned int uNumSecondary)
{
    return Asura_AnimTable_System::s_xHandler.AddNewTable(uNameHash, uNumPrimary, uNumSecondary);
}

bool Asura_Chunk_AnimationTable::Process(int fileHandle)
{
    // Header and counts only: nothing to load.
    if (Size == sizeof(Asura_Chunk_AnimationTable))
    {
        return true;
    }

    unsigned int uID;
    unsigned int uMasterID = 0;

    if (!Asura_FileAccess::ReadData(fileHandle, &uID, sizeof(uID), false))
    {
        return false;
    }

    Asura_AnimTable *pTable = Asura_AnimTable_System::s_xHandler.m_xLoadedTables.GetDataByHash(uID, true);
    if (!pTable)
    {
        pTable = Asura_AnimTable_System::s_xHandler.AddNewTable(uID, NumberOfPrimaryStates, NumberOfSecondaryStates);
        if (!pTable)
        {
            return false;
        }
    }

    bool bSlave = false;
    if (!Asura_FileAccess::ReadData(fileHandle, &uID, sizeof(uID), false))
    {
        return false;
    }

    // The hash of "slave".
    if (uID == 0x068721d7) bSlave = true;    // "Slave"

    const Asura_AnimTable *pMasterTable = 0;
    if (bSlave)
    {
        if (!Asura_FileAccess::ReadData(fileHandle, &uMasterID, sizeof(uMasterID), false))
        {
            return false;
        }
        pMasterTable = Asura_AnimTable_System::s_xHandler.m_xLoadedTables.GetDataByHash(uMasterID, true);
    }

    int state;
    if (!Asura_FileAccess::ReadData(fileHandle, &uID, sizeof(uID), false))
    {
        return false;
    }
    state = Asura_AnimTable_System::ConvertHashToAnimState(uID);

    // States already holding animations aren't loaded twice.
    const Asura_AnimTable *pxConstTable = pTable;
    if (state < (int)pxConstTable->m_uNoOfWeaponStates && pxConstTable->IsWeaponStateAllocated(state) && pxConstTable->GetAnimID(state, 0, 0))
    {
        return false;
    }

    for (unsigned int primary = 0; primary < pTable->m_uNoOfPrimaryStates; primary++)
    {
        for (unsigned int secondary = 0; secondary < pTable->m_uNoOfSecondaryStates; secondary++)
        {
            if (Asura_FileAccess::ReadData(fileHandle, &uID, sizeof(uID), false))
            {
                pTable->SetAnimID(state, primary, secondary, uID);
            }
        }
    }

    Asura_AnimTable_AnimFlags *pxAnimFlags = 0;
    if (Version >= 5 && (Flags & 1))
    {
        pTable->AllocateAnimFlags(state);
        pxAnimFlags = pTable->m_ppxAnimFlags[(unsigned int)state];
        int iDataSize = NumberOfPrimaryStates * NumberOfSecondaryStates;
        Asura_FileAccess::ReadData(fileHandle, pxAnimFlags, iDataSize, false);
        int iOffset = iDataSize & 3;
        if (iOffset)
        {
            Asura_FileAccess::SkipData(fileHandle, 4 - iOffset);
        }
    }

    if (bSlave && pMasterTable)
    {
        if (pTable->m_uNoOfPrimaryStates < pMasterTable->m_uNoOfPrimaryStates ||
            pTable->m_uNoOfSecondaryStates < pMasterTable->m_uNoOfSecondaryStates)
        {
            return false;
        }

        if (state < pMasterTable->m_uNoOfWeaponStates)
        {
            if (!pxAnimFlags && pMasterTable->m_ppxAnimFlags)
            {
                pTable->AllocateAnimFlags(state);
                pxAnimFlags = pTable->m_ppxAnimFlags[(unsigned int)state];
                memset(pxAnimFlags, 0, NumberOfPrimaryStates * NumberOfSecondaryStates);
            }

            // Slave entry of 48 -> master table's animation (and flags).
            for (unsigned int primary = 0; primary < pMasterTable->m_uNoOfPrimaryStates; primary++)
            {
                for (unsigned int secondary = 0; secondary < pMasterTable->m_uNoOfSecondaryStates; secondary++)
                {
                    if (pTable->GetAnimID(state, primary, secondary) == 48)
                    {
                        pTable->SetAnimID(state, primary, secondary, pMasterTable->GetAnimID(state, primary, secondary));
                        if (pxAnimFlags)
                        {
                            pxAnimFlags[primary * NumberOfSecondaryStates + secondary] =
                                pMasterTable->GetAnimFlags(state, primary, secondary);
                        }
                    }
                }
            }
        }
    }

    return true;
}

bool Asura_Chunk_ExportedAnimationTable::Process(Asura_Chunk_Stream &xStream) const
{
    unsigned int uNameHash;
    unsigned int uNumWeapons;
    unsigned int uNumPrimary;
    unsigned int uNumSecondary;

    xStream >> uNameHash;
    xStream >> uNumWeapons;
    xStream >> uNumPrimary;
    xStream >> uNumSecondary;

    if (Asura_AnimTable_System::s_xHandler.m_xLoadedTables.GetDataByHash(uNameHash, true))
    {
        return false;
    }

    Asura_AnimTable *pTable = AddExportedTable(uNameHash, uNumPrimary, uNumSecondary);

    if (!uNumWeapons || !uNumPrimary || !uNumSecondary)
    {
        return false;
    }

    // Writing the last state's last entry allocates its arrays and sets the count.
    pTable->SetAnimID(uNumWeapons - 1, uNumPrimary - 1, uNumSecondary - 1, 0);

    for (unsigned int i = 0; i < uNumWeapons; i++)
    {
        for (unsigned int j = 0; j < uNumPrimary; j++)
        {
            for (unsigned int k = 0; k < uNumSecondary; k++)
            {
                unsigned int uAnimHash;
                xStream >> uAnimHash;
                pTable->SetAnimID(i, j, k, uAnimHash);
            }
        }
    }

    if (Version >= 1 && (Flags & 1) && uNumWeapons)
    {
        pTable->AllocateAllAnimFlags();
        for (unsigned int uWeapon = 0; uWeapon < uNumWeapons; uWeapon++)
        {
            pTable->AllocateAnimFlags(uWeapon);
            xStream.Read(uNumPrimary * uNumSecondary, pTable->m_ppxAnimFlags[uWeapon]);
        }
        xStream.SkipPadding((4 - xStream.GetChunkSize()) & 3);
    }

    return true;
}

bool Asura_Chunk_ExportedAnimationTable::Process(int fileHandle) const
{
    Asura_Chunk_File_Stream xStream(fileHandle);
    return Process(xStream);
}
