#ifndef ASURA_GX_HIERARCHY_H
#define ASURA_GX_HIERARCHY_H

// A hierarchy (rigid, bone-per-strip) mesh in Wii form.
#include "Asura_GX_DisplayList.h"

// Hierarchy mesh strip. Material, index just past its last index, triangle count, plus a display list when the mesh
// carries them.
class Asura_GX_Hierarchy_Strip {
public:
    Asura_GX_Hierarchy_Strip() : m_uDisplayListSize(0), m_pDisplayList(0) {}
    ~Asura_GX_Hierarchy_Strip() {}
    void SetDisplayList(void *pDisplayList, unsigned int uSize)
    {
        m_uDisplayListSize = uSize;
        m_pDisplayList = pDisplayList;
    }

    int m_iMaterialID;                                       // 0x00
    unsigned int m_uHighestStripIndex;                       // 0x04
    unsigned int m_uTriangleCount;                           // 0x08
    unsigned int m_uDisplayListSize;                         // 0x0C
    void *m_pDisplayList;                                    // 0x10
};

// Hierarchy mesh. Export flags: bit 0 normals, bit 1 colours, bit 2 UVs, bit 3 display lists. Also holds the strips,
// vertices, indices, vertex format and the block its display lists live in.
class Asura_GX_Hierarchy {
public:
    Asura_GX_Hierarchy()
        : m_uNumberOfStrips(0), m_pxStrips(0), m_uTotalIndices(0), m_uNumberOfVertices(0), m_pxVertices(0),
          m_pusIndices(0)
    {
    }
    // Defined in Asura_GX_Hierarchy.cpp.
    ~Asura_GX_Hierarchy();

    void LoadFromChunk(int fileHandle, int iChunkVersion);
    void BeginRender() const;
    void Render(unsigned int uCamVisFlags) const;
    unsigned int GetNumStrips() const { return m_uNumberOfStrips; }
    int GetMaterialID(unsigned int uStrip) const { return m_pxStrips[uStrip].m_iMaterialID; }

    unsigned int m_uHierarchyExportFlags;                    // 0x00
    unsigned int m_uNumberOfStrips;                          // 0x04
    Asura_GX_Hierarchy_Strip *m_pxStrips;                    // 0x08
    unsigned int m_uTotalIndices;                            // 0x0C
    unsigned int m_uNumberOfVertices;                        // 0x10
    void *m_pxVertices;                                      // 0x14
    unsigned short *m_pusIndices;                            // 0x18
    int m_iVertexSize;                                       // 0x1C
    int m_iNormalOffset;                                     // 0x20
    int m_iColourOffset;                                     // 0x24
    int m_iUVOffset;                                         // 0x28
    Asura_GX_DisplayListBlock m_xDisplayListBlock;           // 0x2C
};

// Layout checks
typedef char AsuraGXHierarchyStripSize[sizeof(Asura_GX_Hierarchy_Strip) == 20 ? 1 : -1];
typedef char AsuraGXHierarchySize[sizeof(Asura_GX_Hierarchy) == 52 ? 1 : -1];

#endif
