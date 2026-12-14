#ifndef ASURA_BLUEPRINT_SYSTEM_H
#define ASURA_BLUEPRINT_SYSTEM_H

// The blueprint system: every blueprint loaded for the level, grouped by type.
#include "Asura_Blueprint.h"

class Asura_Chunk_Stream;

//-----------------------------------------------------------------------------
// Purpose: Static blueprint service.
//-----------------------------------------------------------------------------
// Blueprints sit in a list of types, each type with its own array; lookup by type hash and blueprint hash.
class Asura_Blueprint_System {
public:
    // A blueprint type and its blueprints; the dtor deletes every blueprint, then the array.
    class BlueprintType {
    public:
        BlueprintType() : m_uTypeHashID(0), m_ppxBlueprints(0), m_iNumBlueprints(0), m_pxNext(0) {}
        ~BlueprintType()
        {
            for (int i = 0; i < m_iNumBlueprints; i++)
                delete m_ppxBlueprints[i];
            delete[] m_ppxBlueprints;
        }
        unsigned int m_uTypeHashID;             // 0x00
        Asura_Blueprint **m_ppxBlueprints;      // 0x04
        int m_iNumBlueprints;                   // 0x08
        BlueprintType *m_pxNext;                // 0x0C
    };

    static void Initialise();
    static void Shutdown();
    static bool GetBlueprint(const unsigned int uTypeHashID, const unsigned int uHashID, Asura_Blueprint *&rpxBlueprint);
    static void ReadFromChunkStream(Asura_Chunk_Stream &xStream);

    static BlueprintType *s_pxBlueprintTypes;
};

#endif
