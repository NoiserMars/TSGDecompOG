// Blueprint system. Blueprints come in typed groups on a list, newest first; after a group is read its blueprints
// link to their parents.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Blueprint_System.h"
#include "Asura_Blueprint.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_StringView.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Blueprint_System::BlueprintType *Asura_Blueprint_System::s_pxBlueprintTypes;

// Links each blueprint of the group with this type hash to its parent.
static inline void LinkBlueprintType(unsigned int uTypeHashID)
{
    for (Asura_Blueprint_System::BlueprintType *pxLinkType = Asura_Blueprint_System::s_pxBlueprintTypes; pxLinkType;
         pxLinkType = pxLinkType->m_pxNext) {
        if (pxLinkType->m_uTypeHashID == uTypeHashID) {
            for (int i = 0; i < pxLinkType->m_iNumBlueprints; i++)
                pxLinkType->m_ppxBlueprints[i]->EstablishLinkage(pxLinkType->m_uTypeHashID);
            return;
        }
    }
}

void Asura_Blueprint_System::Initialise()
{
    s_pxBlueprintTypes = 0;
}

// Frees every blueprint group.
void Asura_Blueprint_System::Shutdown()
{
    BlueprintType *pxBlueprintType = s_pxBlueprintTypes;
    while (pxBlueprintType) {
        BlueprintType *pxNext = pxBlueprintType->m_pxNext;
        delete pxBlueprintType;
        pxBlueprintType = pxNext;
    }
    s_pxBlueprintTypes = 0;
}

// Finds a blueprint by type and hash; false (no blueprint) if either is unknown.
bool Asura_Blueprint_System::GetBlueprint(const unsigned int uTypeHashID, const unsigned int uHashID,
                                          Asura_Blueprint *&rpxBlueprint)
{
    rpxBlueprint = 0;
    if (!uTypeHashID)
        return false;
    for (BlueprintType *pxBlueprintType = s_pxBlueprintTypes; pxBlueprintType; pxBlueprintType = pxBlueprintType->m_pxNext) {
        if (pxBlueprintType->m_uTypeHashID == uTypeHashID) {
            for (int i = 0; i < pxBlueprintType->m_iNumBlueprints; i++) {
                if (pxBlueprintType->m_ppxBlueprints[i]->m_uHashID == uHashID) {
                    rpxBlueprint = pxBlueprintType->m_ppxBlueprints[i];
                    return true;
                }
            }
            break;
        }
    }
    return false;
}

// Reads blueprint groups (version 0): type hash, count and name (unused) per group, then its blueprints.
void Asura_Blueprint_System::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion == 0) {
        int iNumBlueprintTypes;
        xStream >> iNumBlueprintTypes;
        for (int iListIndex = 0; iListIndex < iNumBlueprintTypes; iListIndex++) {
            BlueprintType *pxBlueprintType = new BlueprintType;
            if (!pxBlueprintType)
                return;
            xStream >> pxBlueprintType->m_uTypeHashID;
            xStream >> pxBlueprintType->m_iNumBlueprints;
            {
                Asura_String xDummyString;
                xStream.ReadString(&xDummyString);
            }
            pxBlueprintType->m_ppxBlueprints = new Asura_Blueprint *[pxBlueprintType->m_iNumBlueprints];
            if (!pxBlueprintType->m_ppxBlueprints)
                return;
            for (int iBlueprint = 0; iBlueprint < pxBlueprintType->m_iNumBlueprints; iBlueprint++) {
                pxBlueprintType->m_ppxBlueprints[iBlueprint] = new Asura_Blueprint;
                if (!pxBlueprintType->m_ppxBlueprints[iBlueprint])
                    return;
                pxBlueprintType->m_ppxBlueprints[iBlueprint]->ReadFromChunkStream(xStream);
            }
            pxBlueprintType->m_pxNext = s_pxBlueprintTypes;
            s_pxBlueprintTypes = pxBlueprintType;
            LinkBlueprintType(pxBlueprintType->m_uTypeHashID);
        }
    }
}
