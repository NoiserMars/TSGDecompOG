#ifndef ASURA_GX_ENVIRONMENT_H
#define ASURA_GX_ENVIRONMENT_H

#include "Asura_Bounding_Box.h"
class Asura_Vector_3;

// Environment mesh triangle strip (vertex indices, material, display list).
class Asura_GX_Env_Tristrip {
public:
    Asura_GX_Env_Tristrip()
    {
        m_uNumberOfIndices = 0;
        m_iMaterialID = 0;
        m_pusVtxIndices = 0;
        m_uStripFlags = 0;

        m_pDisplayList = 0;

    }
    void Render(bool bAddToStats) const;

    unsigned int m_uNumberOfIndices, m_uCompressedIndices;
    int m_iMaterialID;
    unsigned short *m_pusVtxIndices;   // 0xC
    unsigned int m_uStripFlags;        // 0x10
    unsigned char *m_pDisplayList;
    unsigned int m_uDisplayListSize;

    // Draws a strip instead of the immediate-mode path when set.
    static void (*s_pfnRenderStripCB)(const Asura_GX_Env_Tristrip *pTriStrip);
};

// Environment mesh. Bounding box, vertex arrays (positions, texture coords, colours, normal indices), strips.
class Asura_GX_Env_Mesh {
public:
    Asura_GX_Env_Mesh() : m_uNumberOfStrips(0), m_pxStrips(0) { m_xBB.Reset(); m_ucMeshHasTransparentStrips = 0; }
    ~Asura_GX_Env_Mesh() { if (m_pxStrips) delete[] m_pxStrips; }
    void SetupLighting() const;
    void SetupArrays(unsigned int uModule) const;
    inline void Render(unsigned int uModule) const;

    unsigned int m_uNumberOfPositions, m_uNumberOfVertices, m_uNumberOfStrips;
    Asura_Bounding_Box m_xBB;                   // 0xC
    Asura_Vector_3 *m_pxPositions;              // 0x24
    short *m_psTexCoords;                       // 0x28
    char *m_pcColours;                          // 0x2C
    unsigned char *m_pucNormalIndices;          // 0x30
    unsigned short *m_pusIndexMap;              // 0x34
    Asura_GX_Env_Tristrip *m_pxStrips;          // 0x38
    union {
        struct { unsigned char m_ucMeshHasTransparentStrips:1; unsigned char m_bUsesCollisionMesh:1; };
        unsigned char m_ucFlags;
    };                                          // 0x3C

    // Project hooks: the display-list size and the display list of a mesh.
    static unsigned int (*s_pfnCalcDisplayListSizeCB)(Asura_GX_Env_Mesh *pMesh);
    static void *(*s_pfnCalcDisplayListCB)(Asura_GX_Env_Mesh *pMesh, void *pMem);
};

//-----------------------------------------------------------------------------
// Purpose: Wii environment renderer; reads the level's environment meshes and renders them.
//-----------------------------------------------------------------------------
class Asura_GX_Environment {
public:
    static bool Initialise(int xFileHandle);
    static void ReadNewEnvironmentFormat(int xFileHandle);
    static void Update();
    static void Reset();
    static void Shutdown();
    static void RenderSetup();
    static void Render();

    static void (*s_pfnCreateDisplayList)();
    static unsigned int s_uNumberOfMeshes;
    static Asura_Vector_3 *s_pxAllPositions;
    static short *s_psAllTexCoords;
    static char *s_pcAllColours;
    static unsigned short *s_pusAllCmpIndices;
    static unsigned short *s_pusAllPosMaps;
    static unsigned char *s_pucAllNormals;
    static Asura_GX_Env_Mesh *s_pxMeshStorage;
    static bool s_bInitialised;
    static unsigned int s_uNormalTableEntries;
    static Asura_Vector_3 *s_pxNormalTable;
    static int s_iAttenuationMap;
    static unsigned char *s_pucNormalIndices;
    static unsigned short *s_pusPositionMap;
    static Asura_Vector_3 s_xMeshPos;
    static unsigned int s_uExportFlags;
    static void *s_pDisplayListMem;
    static unsigned int s_uDisplayListMaxSize;
};
typedef char WiiEnvironmentMeshStride[sizeof(Asura_GX_Env_Mesh)==64?1:-1];
typedef char WiiEnvironmentStripStride[sizeof(Asura_GX_Env_Tristrip)==28?1:-1];
typedef char WiiEnvironmentMeshStrips[(unsigned int)&((Asura_GX_Env_Mesh*)0)->m_pxStrips==56?1:-1];

extern bool dbg_bUseDisplayLists;

#endif
