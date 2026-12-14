// Wii environment renderer. Environment meshes are read from the level file into shared vertex arrays (positions and
// normals in MEM2); each strip gets a display list built from its compressed indices. Visible modules are drawn for
// every active camera with up to three local photons as hardware lights.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_StreamValueViews.h"
#include "Asura_GX_Environment.h"
#include "Asura_FileAccess.h"
#include "Asura_Wii_MEM2.h"
#include "Asura_Material.h"
#include "Asura_Render.h"
#include "Asura_RenderStates.h"
#include "Asura_Camera.h"
#include "Asura_Module.h"
#include "Asura_CollisionMesh.h"
#include "Asura_Photon.h"
#include "Asura_Maths.h"
#include "Asura_GX.h"
#include "Asura_TextureAnimation.h"
#include "RVL_GX.h"
#include "RVL_Mtx.h"
#include "RVL_OS.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void (*Asura_GX_Env_Tristrip::s_pfnRenderStripCB)(const Asura_GX_Env_Tristrip *pTriStrip);

unsigned int (*Asura_GX_Env_Mesh::s_pfnCalcDisplayListSizeCB)(Asura_GX_Env_Mesh *pMesh);
void *(*Asura_GX_Env_Mesh::s_pfnCalcDisplayListCB)(Asura_GX_Env_Mesh *pMesh, void *pMem);
void (*Asura_GX_Environment::s_pfnCreateDisplayList)();

unsigned int Asura_GX_Environment::s_uNumberOfMeshes;
Asura_Vector_3 *Asura_GX_Environment::s_pxAllPositions;
short *Asura_GX_Environment::s_psAllTexCoords;
char *Asura_GX_Environment::s_pcAllColours;
unsigned short *Asura_GX_Environment::s_pusAllCmpIndices;
unsigned short *Asura_GX_Environment::s_pusAllPosMaps;
unsigned char *Asura_GX_Environment::s_pucAllNormals;
Asura_GX_Env_Mesh *Asura_GX_Environment::s_pxMeshStorage;
bool Asura_GX_Environment::s_bInitialised;
unsigned int Asura_GX_Environment::s_uNormalTableEntries;
Asura_Vector_3 *Asura_GX_Environment::s_pxNormalTable;
int Asura_GX_Environment::s_iAttenuationMap = -1;
unsigned char *Asura_GX_Environment::s_pucNormalIndices;
unsigned short *Asura_GX_Environment::s_pusPositionMap;
Asura_Vector_3 Asura_GX_Environment::s_xMeshPos(0.0f, 0.0f, 0.0f);
unsigned int Asura_GX_Environment::s_uExportFlags;

void *Asura_GX_Environment::s_pDisplayListMem;
unsigned int Asura_GX_Environment::s_uDisplayListMaxSize;

bool dbg_bUseDisplayLists = true;

// Reads uCount elements into the shared array at its running offset; points the destination at them and advances
// the offset.
template <class T> static inline void ReadEnvironmentBlock(int xFileHandle, T *&rpxDest, T *pxBase, unsigned int &ruOffset,
                                                           unsigned int uCount)
{
    if (uCount) {
        rpxDest = &pxBase[ruOffset];
        Asura_FileAccess::ReadData(xFileHandle, rpxDest, uCount * sizeof(T), false);
        ruOffset += uCount;
    }
}

// Reads uCount elements of uElementSize bytes to pxSource and points the destination at them.
template <class T> static inline void ReadEnvironmentArray(int xFileHandle, T *&rpxDest, T *pxSource, unsigned int uCount,
                                                           unsigned int uElementSize)
{
    if (uCount) {
        rpxDest = pxSource;
        Asura_FileAccess::ReadData(xFileHandle, rpxDest, uElementSize * uCount, false);
    }
}

// Reads the exported environment. Order: mesh count and export flags, shared vertex arrays, then per mesh its counts,
// bounding box and arrays, and per strip its flags, material and compressed indices (or display list).
// No exported display lists -> one is built per strip: a triangle-strip command, then each vertex's position,
// normal, colour and texture-coordinate indices, padded to 32 bytes.
void Asura_GX_Environment::ReadNewEnvironmentFormat(int xFileHandle)
{
    unsigned int uTotalPositions;
    unsigned int uTotalVertices;
    unsigned int uTotalCmpIndices;

    Asura_FileAccess::ReadData(xFileHandle, &s_uNumberOfMeshes, sizeof(s_uNumberOfMeshes), false);
    s_pxMeshStorage = new Asura_GX_Env_Mesh[s_uNumberOfMeshes];

    Asura_FileAccess::ReadData(xFileHandle, &s_uExportFlags, sizeof(s_uExportFlags), false);

    if (s_uExportFlags & 4) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGB565, 0);
    } else {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGB8, 0);
    }

    Asura_FileAccess::ReadData(xFileHandle, &uTotalPositions, sizeof(uTotalPositions), false);
    s_pxAllPositions = uTotalPositions ? (Asura_Vector_3 *)Asura_Wii_MEM2::Allocate(uTotalPositions * sizeof(Asura_Vector_3), true) : 0;

    Asura_FileAccess::ReadData(xFileHandle, &uTotalVertices, sizeof(uTotalVertices), false);

    if (s_uExportFlags & 2) {
        Asura_FileAccess::ReadData(xFileHandle, &s_uNormalTableEntries, sizeof(s_uNormalTableEntries), false);
    }

    if (!(s_uExportFlags & 1)) {
        Asura_FileAccess::ReadData(xFileHandle, &uTotalCmpIndices, sizeof(uTotalCmpIndices), false);
    }
    if (s_uExportFlags & 1) {
        Asura_FileAccess::ReadData(xFileHandle, &s_uDisplayListMaxSize, sizeof(s_uDisplayListMaxSize), false);
        s_pDisplayListMem = Asura_Wii_MEM2::Allocate(s_uDisplayListMaxSize, true);
    }

    s_psAllTexCoords = (short *)Asura_Wii_MEM2::Allocate(uTotalVertices * 2 * sizeof(short), true);
    s_pcAllColours = (char *)Asura_Wii_MEM2::Allocate(uTotalVertices * ((s_uExportFlags & 4) ? 2 : 3), true);

    if (!(s_uExportFlags & 1)) {
        s_pusAllPosMaps = new unsigned short[uTotalVertices];
        s_pusAllCmpIndices = new unsigned short[uTotalCmpIndices];
        if (s_uExportFlags & 2) {
            s_pucAllNormals = new unsigned char[uTotalVertices];
        }
    }

    if (s_uExportFlags & 2) {
        s_pxNormalTable = (Asura_Vector_3 *)Asura_Wii_MEM2::Allocate(s_uNormalTableEntries * sizeof(Asura_Vector_3), true);
        Asura_FileAccess::ReadData(xFileHandle, s_pxNormalTable, s_uNormalTableEntries * sizeof(Asura_Vector_3), false);
    }

    unsigned int uCurrentPosition = 0;
    unsigned int uCurrentVertex = 0;
    unsigned int uCurrentCmpIndex = 0;
    unsigned int uDisplayListMemory = 0;
    for (unsigned int uModule = 0; uModule < s_uNumberOfMeshes; uModule++) {
        Asura_GX_Env_Mesh *pxMesh = &s_pxMeshStorage[uModule];

        pxMesh->m_bUsesCollisionMesh = 0;

        Asura_FileAccess::ReadData(xFileHandle, &pxMesh->m_uNumberOfPositions, sizeof(pxMesh->m_uNumberOfPositions), false);
        Asura_FileAccess::ReadData(xFileHandle, &pxMesh->m_uNumberOfVertices, sizeof(pxMesh->m_uNumberOfVertices), false);
        Asura_FileAccess::ReadData(xFileHandle, &pxMesh->m_uNumberOfStrips, sizeof(pxMesh->m_uNumberOfStrips), false);
        Asura_FileAccess::ReadData(xFileHandle, &pxMesh->m_xBB, sizeof(pxMesh->m_xBB), false);

        ReadEnvironmentBlock(xFileHandle, pxMesh->m_pxPositions, s_pxAllPositions, uCurrentPosition, pxMesh->m_uNumberOfPositions);

        ReadEnvironmentArray(xFileHandle, pxMesh->m_psTexCoords, &s_psAllTexCoords[uCurrentVertex * 2], pxMesh->m_uNumberOfVertices, 2 * sizeof(short));

        ReadEnvironmentArray(xFileHandle, pxMesh->m_pcColours, &s_pcAllColours[uCurrentVertex * ((s_uExportFlags & 4) ? 2 : 3)], pxMesh->m_uNumberOfVertices, (s_uExportFlags & 4) ? 2 : 3);

        if (!(s_uExportFlags & 1)) {
            ReadEnvironmentArray(xFileHandle, pxMesh->m_pusIndexMap, &s_pusAllPosMaps[uCurrentVertex], pxMesh->m_uNumberOfVertices, sizeof(unsigned short));

            if (s_uExportFlags & 2) {
                ReadEnvironmentArray(xFileHandle, pxMesh->m_pucNormalIndices, &s_pucAllNormals[uCurrentVertex], pxMesh->m_uNumberOfVertices, sizeof(unsigned char));
            }
        }

        uCurrentVertex += pxMesh->m_uNumberOfVertices;

        pxMesh->m_pxStrips = new Asura_GX_Env_Tristrip[pxMesh->m_uNumberOfStrips];
        for (unsigned int uStrip = 0; uStrip < pxMesh->m_uNumberOfStrips; uStrip++) {
            Asura_GX_Env_Tristrip *pxStrip = &pxMesh->m_pxStrips[uStrip];

            Asura_FileAccess::ReadData(xFileHandle, &pxStrip->m_uStripFlags, sizeof(pxStrip->m_uStripFlags), false);
            Asura_FileAccess::ReadData(xFileHandle, &pxStrip->m_iMaterialID, sizeof(pxStrip->m_iMaterialID), false);
            pxStrip->m_iMaterialID = Asura_Material_System::ConvertIndex(pxStrip->m_iMaterialID);
            Asura_FileAccess::ReadData(xFileHandle, &pxStrip->m_uNumberOfIndices, sizeof(pxStrip->m_uNumberOfIndices), false);
            if (s_uExportFlags & 1) {
                Asura_FileAccess::ReadData(xFileHandle, &pxStrip->m_uDisplayListSize, sizeof(pxStrip->m_uDisplayListSize), false);
                ReadEnvironmentBlock(xFileHandle, pxStrip->m_pDisplayList, (unsigned char *)s_pDisplayListMem, uDisplayListMemory, pxStrip->m_uDisplayListSize);
            }
            if (!(s_uExportFlags & 1)) {
                Asura_FileAccess::ReadData(xFileHandle, &pxStrip->m_uCompressedIndices, sizeof(pxStrip->m_uCompressedIndices), false);
                ReadEnvironmentBlock(xFileHandle, pxStrip->m_pusVtxIndices, s_pusAllCmpIndices, uCurrentCmpIndex, pxStrip->m_uCompressedIndices);
            }

            if (!Asura_GX_Env_Mesh::s_pfnCalcDisplayListSizeCB && !(s_uExportFlags & 1)) {
                // A command byte and a 16-bit vertex count, then 6 bytes per vertex (7 with a normal index),
                // padded up to the next 32 bytes.
                unsigned int uSize = pxStrip->m_uNumberOfIndices * (((s_uExportFlags & 2) ? 1 : 0) + 6) + 3;
                uSize += 32 - (uSize & 31);
                s_uDisplayListMaxSize += uSize;
                pxStrip->m_uDisplayListSize = uSize;
            }

            pxMesh->m_ucMeshHasTransparentStrips |= (Asura_Material_System::GetMaterialFlags(pxStrip->m_iMaterialID) & 2) ? 1 : 0;
        }

        if (Asura_GX_Env_Mesh::s_pfnCalcDisplayListSizeCB && !(s_uExportFlags & 1)) {
            s_uDisplayListMaxSize += Asura_GX_Env_Mesh::s_pfnCalcDisplayListSizeCB(pxMesh);
        }
    }

    if (s_pfnCreateDisplayList && !(s_uExportFlags & 1)) {
        s_pfnCreateDisplayList();
    } else if (s_uDisplayListMaxSize && !(s_uExportFlags & 1)) {
        s_pDisplayListMem = Asura_Wii_MEM2::Allocate(s_uDisplayListMaxSize, true);
        unsigned char *pucDisplayList = (unsigned char *)s_pDisplayListMem;

        for (unsigned int uModule = 0; uModule < s_uNumberOfMeshes; uModule++) {
            Asura_GX_Env_Mesh *pxMesh = &s_pxMeshStorage[uModule];
            if (Asura_GX_Env_Mesh::s_pfnCalcDisplayListCB) {
                pucDisplayList = (unsigned char *)Asura_GX_Env_Mesh::s_pfnCalcDisplayListCB(pxMesh, pucDisplayList);
            } else {
                unsigned short *pusPosMap = pxMesh->m_pusIndexMap;
                unsigned char *pucNormalMap = pxMesh->m_pucNormalIndices;
                for (unsigned int uStrip = 0; uStrip < pxMesh->m_uNumberOfStrips; uStrip++) {
                    Asura_GX_Env_Tristrip *pxStrip = &pxMesh->m_pxStrips[uStrip];
                    pxStrip->m_pDisplayList = pucDisplayList;

                    *pucDisplayList = 0x98;
                    *(unsigned short *)(pucDisplayList + 1) = pxStrip->m_uNumberOfIndices; pucDisplayList += 3;

                    unsigned short *pusCompIndex = pxStrip->m_pusVtxIndices;
                    for (unsigned int uIndex = 0; uIndex < pxStrip->m_uNumberOfIndices;) {
                        if (*pusCompIndex & 0x8000) {
                            // A run of consecutive vertices; with the end's top bit set the end vertex is followed
                            // by the next one written three times (a degenerate join).
                            unsigned short usVertexIndex = *pusCompIndex & 0x7FFF;
                            unsigned short usEndIndex = pusCompIndex[1] & 0x7FFF;
                            while (usVertexIndex <= usEndIndex) {
                                *(unsigned short *)pucDisplayList = pusPosMap[usVertexIndex]; pucDisplayList += 2;
                                if (s_uExportFlags & 2) {
                                    *pucDisplayList = pucNormalMap[usVertexIndex]; pucDisplayList += 1;
                                }
                                *(unsigned short *)pucDisplayList = usVertexIndex;
                                *(unsigned short *)(pucDisplayList + 2) = usVertexIndex; pucDisplayList += 4;
                                uIndex++; usVertexIndex++;
                            }
                            if (pusCompIndex[1] & 0x8000) {
                                *(unsigned short *)pucDisplayList = pusPosMap[usEndIndex]; pucDisplayList += 2;
                                if (s_uExportFlags & 2) {
                                    *pucDisplayList = pucNormalMap[usEndIndex]; pucDisplayList += 1;
                                }
                                *(unsigned short *)pucDisplayList = usEndIndex;
                                *(unsigned short *)(pucDisplayList + 2) = usEndIndex;

                                usEndIndex++;

                                *(unsigned short *)(pucDisplayList + 4) = pusPosMap[usEndIndex]; pucDisplayList += 6;
                                if (s_uExportFlags & 2) {
                                    *pucDisplayList = pucNormalMap[usEndIndex]; pucDisplayList += 1;
                                }
                                *(unsigned short *)pucDisplayList = usEndIndex;
                                *(unsigned short *)(pucDisplayList + 2) = usEndIndex;

                                *(unsigned short *)(pucDisplayList + 4) = pusPosMap[usEndIndex]; pucDisplayList += 6;
                                if (s_uExportFlags & 2) {
                                    *pucDisplayList = pucNormalMap[usEndIndex]; pucDisplayList += 1;
                                }
                                *(unsigned short *)pucDisplayList = usEndIndex;
                                *(unsigned short *)(pucDisplayList + 2) = usEndIndex; pucDisplayList += 4;

                                uIndex += 3;
                            }
                            pusCompIndex += 2;
                        } else {
                            unsigned short usVertexIndex = *pusCompIndex++;

                            *(unsigned short *)pucDisplayList = pusPosMap[usVertexIndex]; pucDisplayList += 2;
                            if (s_uExportFlags & 2) {
                                *pucDisplayList = pucNormalMap[usVertexIndex]; pucDisplayList += 1;
                            }
                            *(unsigned short *)pucDisplayList = usVertexIndex;
                            *(unsigned short *)(pucDisplayList + 2) = usVertexIndex; pucDisplayList += 4;

                            uIndex++;
                        }
                    }

                    if ((unsigned int)pucDisplayList & 31) {
                        while ((unsigned int)pucDisplayList & 31) {
                            *pucDisplayList++ = 0;
                        }
                    } else {
                        for (int i = 0; i < 32; i++) {
                            *pucDisplayList++ = 0;
                        }
                    }
                }
            }
        }
    }

    s_uDisplayListMaxSize = uDisplayListMemory; DCFlushRange(s_pDisplayListMem, uDisplayListMemory);
}

// Reads the level's environment. Version 1 = new format. Version 0 holds the colour size, always carries normal
// indices and compressed strips, and gets its display lists built here.
bool Asura_GX_Environment::Initialise(int xFileHandle)
{
    if (s_bInitialised) {
        Shutdown();
    }

    unsigned int uTotalPositions;
    unsigned int uTotalVertices;
    unsigned int uVersionNumber;
    unsigned int uTotalCmpIndices;

    Asura_FileAccess::ReadData(xFileHandle, &uVersionNumber, sizeof(uVersionNumber), false);

    switch (uVersionNumber) {
    case 1:
        ReadNewEnvironmentFormat(xFileHandle);
        break;
    case 0: {
        Asura_FileAccess::ReadData(xFileHandle, &s_uNumberOfMeshes, sizeof(s_uNumberOfMeshes), false);
        s_pxMeshStorage = new Asura_GX_Env_Mesh[s_uNumberOfMeshes];

        Asura_FileAccess::ReadData(xFileHandle, &s_uNormalTableEntries, sizeof(s_uNormalTableEntries), false);
        Asura_FileAccess::ReadData(xFileHandle, &uTotalPositions, sizeof(uTotalPositions), false);
        s_pxAllPositions = uTotalPositions ? (Asura_Vector_3 *)Asura_Wii_MEM2::Allocate(uTotalPositions * sizeof(Asura_Vector_3), true) : 0;

        Asura_FileAccess::ReadData(xFileHandle, &uTotalVertices, sizeof(uTotalVertices), false);
        Asura_FileAccess::ReadData(xFileHandle, &uTotalCmpIndices, sizeof(uTotalCmpIndices), false);
        unsigned int uBytesPerColour;
        Asura_FileAccess::ReadData(xFileHandle, &uBytesPerColour, sizeof(uBytesPerColour), false);

        switch (uBytesPerColour) {
        case 2:
            s_uExportFlags = 6;
            GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGB565, 0);
            break;
        case 3:
            s_uExportFlags = 2;
            GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGB8, 0);
            break;
        }

        s_psAllTexCoords = (short *)Asura_Wii_MEM2::Allocate(uTotalVertices * 2 * sizeof(short), true);
        s_pcAllColours = (char *)Asura_Wii_MEM2::Allocate(uTotalVertices * uBytesPerColour, true);
        s_pucAllNormals = new unsigned char[uTotalVertices];
        s_pusAllPosMaps = new unsigned short[uTotalVertices];
        s_pusAllCmpIndices = new unsigned short[uTotalCmpIndices];
        s_pxNormalTable = (Asura_Vector_3 *)Asura_Wii_MEM2::Allocate(s_uNormalTableEntries * sizeof(Asura_Vector_3), true);
        Asura_FileAccess::ReadData(xFileHandle, s_pxNormalTable, s_uNormalTableEntries * sizeof(Asura_Vector_3), false);

        unsigned int uCurrentPosition = 0;
        unsigned int uCurrentVertex = 0;
        unsigned int uCurrentCmpIndex = 0;
        unsigned int uDisplayListMemory = 0;
        for (unsigned int uModule = 0; uModule < s_uNumberOfMeshes; uModule++) {
            Asura_GX_Env_Mesh *pxMesh = &s_pxMeshStorage[uModule];

            if (uVersionNumber) {
                unsigned char ucUsesCollisionMesh;
                Asura_FileAccess::ReadData(xFileHandle, &ucUsesCollisionMesh, sizeof(ucUsesCollisionMesh), false);
                pxMesh->m_bUsesCollisionMesh = ucUsesCollisionMesh;
            } else {
                pxMesh->m_bUsesCollisionMesh = 0;
            }

            Asura_FileAccess::ReadData(xFileHandle, &pxMesh->m_uNumberOfPositions, sizeof(pxMesh->m_uNumberOfPositions), false);
            Asura_FileAccess::ReadData(xFileHandle, &pxMesh->m_uNumberOfVertices, sizeof(pxMesh->m_uNumberOfVertices), false);
            Asura_FileAccess::ReadData(xFileHandle, &pxMesh->m_uNumberOfStrips, sizeof(pxMesh->m_uNumberOfStrips), false);
            Asura_FileAccess::ReadData(xFileHandle, &pxMesh->m_xBB, sizeof(pxMesh->m_xBB), false);

            if (!pxMesh->m_bUsesCollisionMesh) {
                pxMesh->m_pxPositions = &s_pxAllPositions[uCurrentPosition];
                uCurrentPosition += pxMesh->m_uNumberOfPositions;
                if (pxMesh->m_uNumberOfPositions) {
                    Asura_FileAccess::ReadData(xFileHandle, pxMesh->m_pxPositions, pxMesh->m_uNumberOfPositions * sizeof(Asura_Vector_3), false);
                }
            } else {
                pxMesh->m_pxPositions = 0;
            }

            pxMesh->m_psTexCoords = &s_psAllTexCoords[uCurrentVertex * 2];
            pxMesh->m_pcColours = &s_pcAllColours[uCurrentVertex * uBytesPerColour];
            pxMesh->m_pucNormalIndices = &s_pucAllNormals[uCurrentVertex];
            pxMesh->m_pusIndexMap = &s_pusAllPosMaps[uCurrentVertex];
            uCurrentVertex += pxMesh->m_uNumberOfVertices;
            if (pxMesh->m_uNumberOfVertices) {
                Asura_FileAccess::ReadData(xFileHandle, pxMesh->m_pusIndexMap, pxMesh->m_uNumberOfVertices * sizeof(unsigned short), false);
                Asura_FileAccess::ReadData(xFileHandle, pxMesh->m_psTexCoords, pxMesh->m_uNumberOfVertices * 2 * sizeof(short), false);
                Asura_FileAccess::ReadData(xFileHandle, pxMesh->m_pcColours, uBytesPerColour * pxMesh->m_uNumberOfVertices, false);
                Asura_FileAccess::ReadData(xFileHandle, pxMesh->m_pucNormalIndices, pxMesh->m_uNumberOfVertices, false);
            }

            pxMesh->m_pxStrips = new Asura_GX_Env_Tristrip[pxMesh->m_uNumberOfStrips];
            for (unsigned int uStrip = 0; uStrip < pxMesh->m_uNumberOfStrips; uStrip++) {
                Asura_GX_Env_Tristrip *pxStrip = &pxMesh->m_pxStrips[uStrip];
                Asura_FileAccess::ReadData(xFileHandle, &pxStrip->m_uNumberOfIndices, sizeof(pxStrip->m_uNumberOfIndices), false);
                Asura_FileAccess::ReadData(xFileHandle, &pxStrip->m_uCompressedIndices, sizeof(pxStrip->m_uCompressedIndices), false);
                Asura_FileAccess::ReadData(xFileHandle, &pxStrip->m_iMaterialID, sizeof(pxStrip->m_iMaterialID), false);
                pxStrip->m_uStripFlags = pxStrip->m_uNumberOfIndices >> 24;
                pxStrip->m_uNumberOfIndices &= 0x00FFFFFF;
                pxStrip->m_iMaterialID = Asura_Material_System::ConvertIndex(pxStrip->m_iMaterialID);
                pxStrip->m_pusVtxIndices = &s_pusAllCmpIndices[uCurrentCmpIndex];
                uCurrentCmpIndex += pxStrip->m_uCompressedIndices;
                Asura_FileAccess::ReadData(xFileHandle, pxStrip->m_pusVtxIndices, pxStrip->m_uCompressedIndices * sizeof(unsigned short), false);

                if (!Asura_GX_Env_Mesh::s_pfnCalcDisplayListSizeCB) {
                    // A command byte and a 16-bit vertex count, then 7 bytes per vertex, padded up to the next
                    // 32 bytes.
                    unsigned int uSize = pxStrip->m_uNumberOfIndices * 7 + 3;
                    uSize += 32 - (uSize & 31);
                    uDisplayListMemory += uSize;
                    pxStrip->m_uDisplayListSize = uSize;
                }

                pxMesh->m_ucMeshHasTransparentStrips |= (Asura_Material_System::GetMaterialFlags(pxStrip->m_iMaterialID) & 2) ? 1 : 0;
            }

            if (Asura_GX_Env_Mesh::s_pfnCalcDisplayListSizeCB) {
                uDisplayListMemory += Asura_GX_Env_Mesh::s_pfnCalcDisplayListSizeCB(pxMesh);
            }
        }

        if (s_pfnCreateDisplayList) {
            s_pfnCreateDisplayList();
        } else if (uDisplayListMemory) {
            s_pDisplayListMem = Asura_Wii_MEM2::Allocate(uDisplayListMemory, true);
            unsigned char *pucDisplayList = (unsigned char *)s_pDisplayListMem;

            for (unsigned int uModule = 0; uModule < s_uNumberOfMeshes; uModule++) {
                Asura_GX_Env_Mesh *pxMesh = &s_pxMeshStorage[uModule];
                if (Asura_GX_Env_Mesh::s_pfnCalcDisplayListCB) {
                    pucDisplayList = (unsigned char *)Asura_GX_Env_Mesh::s_pfnCalcDisplayListCB(pxMesh, pucDisplayList);
                } else {
                    unsigned short *pusPosMap = pxMesh->m_pusIndexMap;
                    unsigned char *pucNormalMap = pxMesh->m_pucNormalIndices;
                    for (unsigned int uStrip = 0; uStrip < pxMesh->m_uNumberOfStrips; uStrip++) {
                        Asura_GX_Env_Tristrip *pxStrip = &pxMesh->m_pxStrips[uStrip];
                        pxStrip->m_pDisplayList = pucDisplayList;

                        *pucDisplayList = 0x98;
                        *(unsigned short *)(pucDisplayList + 1) = pxStrip->m_uNumberOfIndices; pucDisplayList += 3;

                        unsigned short *pusCompIndex = pxStrip->m_pusVtxIndices;
                        for (unsigned int uIndex = 0; uIndex < pxStrip->m_uNumberOfIndices;) {
                            if (*pusCompIndex & 0x8000) {
                                unsigned short usVertexIndex = *pusCompIndex & 0x7FFF;
                                unsigned short usEndIndex = pusCompIndex[1] & 0x7FFF;
                                while (usVertexIndex <= usEndIndex) {
                                    *(unsigned short *)pucDisplayList = pusPosMap[usVertexIndex];
                                    *(pucDisplayList + 2) = pucNormalMap[usVertexIndex];
                                    *(unsigned short *)(pucDisplayList + 3) = usVertexIndex;
                                    *(unsigned short *)(pucDisplayList + 5) = usVertexIndex++; pucDisplayList += 7;
                                    uIndex++;
                                }
                                if (pusCompIndex[1] & 0x8000) {
                                    *(unsigned short *)pucDisplayList = pusPosMap[usEndIndex];
                                    *(pucDisplayList + 2) = pucNormalMap[usEndIndex];
                                    *(unsigned short *)(pucDisplayList + 3) = usEndIndex;
                                    *(unsigned short *)(pucDisplayList + 5) = usEndIndex;

                                    usEndIndex++;

                                    *(unsigned short *)(pucDisplayList + 7) = pusPosMap[usEndIndex];
                                    *(pucDisplayList + 9) = pucNormalMap[usEndIndex];
                                    *(unsigned short *)(pucDisplayList + 10) = usEndIndex;
                                    *(unsigned short *)(pucDisplayList + 12) = usEndIndex;

                                    *(unsigned short *)(pucDisplayList + 14) = pusPosMap[usEndIndex];
                                    *(pucDisplayList + 16) = pucNormalMap[usEndIndex];
                                    *(unsigned short *)(pucDisplayList + 17) = usEndIndex;
                                    *(unsigned short *)(pucDisplayList + 19) = usEndIndex; pucDisplayList += 21;

                                    uIndex += 3;
                                }
                                pusCompIndex += 2;
                            } else {
                                unsigned short usVertexIndex = *pusCompIndex++;

                                *(unsigned short *)pucDisplayList = pusPosMap[usVertexIndex];
                                *(pucDisplayList + 2) = pucNormalMap[usVertexIndex];
                                *(unsigned short *)(pucDisplayList + 3) = usVertexIndex;
                                *(unsigned short *)(pucDisplayList + 5) = usVertexIndex; pucDisplayList += 7;

                                uIndex++;
                            }
                        }

                        if ((unsigned int)pucDisplayList & 31) {
                            while ((unsigned int)pucDisplayList & 31) {
                                *pucDisplayList++ = 0;
                            }
                        } else {
                            for (int i = 0; i < 32; i++) {
                                *pucDisplayList++ = 0;
                            }
                        }
                    }
                }
            }
        }

        s_uDisplayListMaxSize = uDisplayListMemory; DCFlushRange(s_pDisplayListMem, uDisplayListMemory);
        break;
    }
    }

    s_bInitialised = true;

    return true;
}

void Asura_GX_Environment::Update()
{
}

void Asura_GX_Environment::Reset()
{
    if (s_bInitialised) {
        Shutdown();
    }
}

// Frees the vertex arrays, the normal table, the meshes and the display lists.
void Asura_GX_Environment::Shutdown()
{
    if (s_bInitialised) {
        if (s_pxNormalTable) {
            Asura_Wii_MEM2::Free(s_pxNormalTable);
            s_pxNormalTable = 0;
        }
        if (s_pxAllPositions) {
            Asura_Wii_MEM2::Free(s_pxAllPositions);
            s_pxAllPositions = 0;
        }
        if (s_psAllTexCoords) {
            Asura_Wii_MEM2::Free(s_psAllTexCoords);
            s_psAllTexCoords = 0;
        }
        if (s_pcAllColours) {
            Asura_Wii_MEM2::Free(s_pcAllColours);
            s_pcAllColours = 0;
        }
        if (s_pusAllPosMaps) {
            delete[] s_pusAllPosMaps;
            s_pusAllPosMaps = 0;
        }
        if (s_pucAllNormals) {
            delete[] s_pucAllNormals;
            s_pucAllNormals = 0;
        }
        if (s_pusAllCmpIndices) {
            delete[] s_pusAllCmpIndices;
            s_pusAllCmpIndices = 0;
        }
        if (s_pxMeshStorage) {
            delete[] s_pxMeshStorage;
            s_pxMeshStorage = 0;
        }
        if (s_pDisplayListMem) {
            Asura_Wii_MEM2::Free(s_pDisplayListMem);
            s_pDisplayListMem = 0;
        }

        s_uNumberOfMeshes = 0;
        s_bInitialised = false;
    }
}

// Two colour channels (0 lit by one white light, 1 by the three photon lights with a grey ambient), render states,
// vertex description.
void Asura_GX_Environment::RenderSetup()
{
    GXColor xWhite = { 255, 255, 255, 255 };
    GXColor xGrey = { 64, 64, 64, 64 };
    const GXColor xBlack = { 0, 0, 0, 0 };
    GXLightObj xBlackLight;

    GXInitLightPos(&xBlackLight, 0.0f, 0.0f, 0.0f);
    GXInitLightColor(&xBlackLight, xBlack);
    GXInitLightDir(&xBlackLight, 1.0f, 0.0f, 0.0f);
    GXInitLightDistAttn(&xBlackLight, 1.0f, 0.05f, GX_DA_OFF);
    GXLoadLightObjImm(&xBlackLight, GX_LIGHT0);

    GXSetChanCtrl(GX_COLOR0, GX_TRUE, GX_SRC_VTX, GX_SRC_REG, 1, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1, GX_TRUE, GX_SRC_REG, GX_SRC_REG, 14, GX_DF_SIGN, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, 0, GX_DF_NONE, GX_AF_NONE);

    GXSetChanAmbColor(GX_COLOR0A0, xBlack);
    GXSetChanMatColor(GX_COLOR0A0, xWhite);
    GXSetChanAmbColor(GX_COLOR1A1, xGrey);
    GXSetChanMatColor(GX_COLOR1A1, xWhite);
    GXSetNumChans(2);

    Asura_Render::CurrentStates.RequestCullMode(ASURA_CULLMODE_CCW);
    Asura_Render::CurrentStates.RequestZBufferEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);

    if (Asura_GX::s_bWireFrame) {
        Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL);

        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
        GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);

        GXSetNumChans(1);
        GXSetNumTexGens(0);
        GXSetNumTevStages(1);
        GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    } else {
        Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);

        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_INDEX16);
        if (s_uExportFlags & 2) {
            GXSetVtxDesc(GX_VA_NRM, GX_INDEX8);
        }
        GXSetVtxDesc(GX_VA_CLR0, GX_INDEX16);
        GXSetVtxDesc(GX_VA_TEX0, GX_INDEX16);
        GXSetNumTexGens(1);
    }
}

// Lights and draws the mesh's strips with their materials' textures and TEV stages.
inline void Asura_GX_Env_Mesh::Render(unsigned int uModule) const
{
    SetupLighting();
    SetupArrays(uModule);
    unsigned int uTevStage = Asura_Photon_System::NumberOfLocalPhotons * 3;
    unsigned int uTevMode = Asura_Photon_System::NumberOfLocalPhotons * 2;
    for (unsigned int uStrip = 0; uStrip < m_uNumberOfStrips; uStrip++) {
        const Asura_GX_Env_Tristrip *pxStrip = &m_pxStrips[uStrip];
        unsigned int uMaterialFlags = Asura_Material_System::GetMaterialFlags(pxStrip->m_iMaterialID);
        Asura_Render::CurrentStates.RequestTextureIndex(0, Asura_Material_System::GetTextureID(pxStrip->m_iMaterialID, 0));
        Asura_TextureAnimationOutput xAnimation;
        if (Asura_Material_System::GetTextureAnimationState(pxStrip->m_iMaterialID, 0, &xAnimation)) {
            Asura_GX::InitialiseTevStages(uMaterialFlags, uTevStage, uTevMode, &xAnimation);
        } else {
            Asura_GX::InitialiseTevStages(uMaterialFlags, uTevStage, uTevMode, 0);
        }
        m_pxStrips[uStrip].Render(true);
    }
}

// Draws the visible modules' meshes for every active camera.
void Asura_GX_Environment::Render()
{
    RenderSetup();
    for (int i = 0; i < Asura_Camera::GetNumberOfCameras(); i++) {
        if (Asura_Camera::IsCameraActive(i)) {
            Asura_Camera::SetCameraIndex(i);
            Asura_Render::ApplyCameraSettings();

            unsigned int uNumModules = Asura_Module_System::s_xHandler.GetNumberOfModules();
            for (unsigned int uModule = 0; uModule < uNumModules; uModule++) {
                if (Asura_Module_System::s_xHandler.IsModuleVisible(uModule, Asura_Camera::s_ucCameraIndexBitFlag)) {
                    s_pxMeshStorage[uModule].Render(uModule);
                }
            }
        }
    }
}

// Up to three local photons as lights 1..3 (colours also into the TEV constant colours). Per photon, a pair of
// texture matrices projecting the attenuation map around it in x / z and in y.
void Asura_GX_Env_Mesh::SetupLighting() const
{
    Asura_Photon_System::MakePhotonListForBoundingBox(m_xBB, m_xBB.CalculateCentre(), false, true, 3, true);

    GXLightObj axLights[3];
    _GXLightID axLightEnums[3] = { GX_LIGHT1, GX_LIGHT2, GX_LIGHT3 };

    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE);
    _GXTevKColorID axKColours[3] = { GX_KCOLOR1, GX_KCOLOR2, GX_KCOLOR3 };
    GXColor axRGB[3] = { { 128, 0, 0, 0 }, { 0, 128, 0, 0 }, { 0, 0, 128, 0 } };

    unsigned int u;
    for (u = 0; u < Asura_Photon_System::NumberOfLocalPhotons; u++) {
        Asura_Vector_3 xLightPos = Asura_Photon_System::LocalPhotons[u].GetPosition();
        GXColor xLightColour;
        xLightColour.r = (unsigned char)(255.0f * Asura_Maths::ClampToRange(Asura_Photon_System::LocalPhotons[u].GetRedComponent(), 0.0f, 1.0f));
        xLightColour.g = (unsigned char)(255.0f * Asura_Maths::ClampToRange(Asura_Photon_System::LocalPhotons[u].GetGreenComponent(), 0.0f, 1.0f));
        xLightColour.b = (unsigned char)(255.0f * Asura_Maths::ClampToRange(Asura_Photon_System::LocalPhotons[u].GetBlueComponent(), 0.0f, 1.0f));
        xLightColour.a = 255;

        PSMTXMultVec(Asura_GX::s_xViewMatrix, (const Vec *)&xLightPos, (Vec *)&xLightPos);
        GXInitLightColor(&axLights[u], axRGB[u]);
        GXInitLightPos(&axLights[u], xLightPos.x, xLightPos.y, xLightPos.z);
        GXInitLightDir(&axLights[u], 1.0f, 0.0f, 0.0f);
        GXInitLightAttnA(&axLights[u], 1.0f, 0.0f, 0.0f);
        GXInitLightDistAttn(&axLights[u], 1.0f, 0.0f, GX_DA_OFF);
        GXLoadLightObjImm(&axLights[u], axLightEnums[u]);
        GXSetTevKColor(axKColours[u], xLightColour);
    }
    GXColor xBlack = { 0, 0, 0, 0 };
    for (; u < 3; u++) {
        GXInitLightPos(&axLights[u], 0.0f, 0.0f, 0.0f);
        GXInitLightColor(&axLights[u], xBlack);
        GXInitLightDir(&axLights[u], 1.0f, 0.0f, 0.0f);
        GXInitLightDistAttn(&axLights[u], 1.0f, 0.05f, GX_DA_OFF);
        GXLoadLightObjImm(&axLights[u], axLightEnums[u]);
        GXSetTevKColor(axKColours[u], xBlack);
    }

    Asura_Render::CurrentStates.RequestTextureIndex(3, Asura_GX_Environment::s_iAttenuationMap);
    if (Asura_Photon_System::NumberOfLocalPhotons) {
        Asura_Vector_3 xLightPos;
        PSVECSubtract((const Vec *)&Asura_Photon_System::LocalPhotons[0].GetPosition(), (const Vec *)&Asura_GX_Environment::s_xMeshPos, (Vec *)&xLightPos);

        float fRange = Asura_Photon_System::LocalPhotons[0].GetRange();
        float fTemp = 1.0f / (2.0f * fRange);
        float afTexMatrixXZ[2][4] = { { fTemp, 0.0f, 0.0f, 0.5f - xLightPos.x * fTemp },
                                      { 0.0f, 0.0f, fTemp, 0.5f - xLightPos.z * fTemp } };
        float afTexMatrixY[2][4] = { { 0.0f, fTemp, 0.0f, 0.5f - xLightPos.y * fTemp },
                                     { 0.0f, 0.0f, 0.0f, 0.5f } };

        GXLoadTexMtxImm(afTexMatrixXZ, 33, GX_MTX2x4);
        GXLoadTexMtxImm(afTexMatrixY, 36, GX_MTX2x4);

        GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_POS, 33, GX_FALSE, 125);
        GXSetTexCoordGen2(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_POS, 36, GX_FALSE, 125);

        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD1, GX_TEXMAP3, GX_COLOR1A1);
        GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD2, GX_TEXMAP3, GX_COLOR_NULL);
        GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);

        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP1, GX_TEV_SWAP0);
        GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);

        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);


        GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_TEXC, GX_CC_CPREV, GX_CC_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

        GXSetTevKColorSel(GX_TEVSTAGE2, GX_TEV_KCSEL_K1);
        GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_KONST, GX_CC_CPREV, GX_CC_RASC);
        GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);


        if (Asura_Photon_System::NumberOfLocalPhotons > 1) {

            xLightPos = Asura_Photon_System::LocalPhotons[1].GetPosition();
            PSVECSubtract((const Vec *)&xLightPos, (const Vec *)&Asura_GX_Environment::s_xMeshPos, (Vec *)&xLightPos);
            fRange = Asura_Photon_System::LocalPhotons[1].GetRange();
            fTemp = 1.0f / (2.0f * fRange);
            afTexMatrixXZ[0][0] = fTemp;
            afTexMatrixXZ[0][3] = 0.5f - xLightPos.x * fTemp;
            afTexMatrixXZ[1][2] = fTemp;
            afTexMatrixXZ[1][3] = 0.5f - xLightPos.z * fTemp;
            afTexMatrixY[0][1] = fTemp;
            afTexMatrixY[0][3] = 0.5f - xLightPos.y * fTemp;
            GXLoadTexMtxImm(afTexMatrixXZ, 39, GX_MTX2x4);
            GXLoadTexMtxImm(afTexMatrixY, 42, GX_MTX2x4);
            GXSetTexCoordGen2(GX_TEXCOORD3, GX_TG_MTX2x4, GX_TG_POS, 39, GX_FALSE, 125);
            GXSetTexCoordGen2(GX_TEXCOORD4, GX_TG_MTX2x4, GX_TG_POS, 42, GX_FALSE, 125);

            GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD3, GX_TEXMAP3, GX_COLOR1A1);
            GXSetTevOrder(GX_TEVSTAGE4, GX_TEXCOORD4, GX_TEXMAP3, GX_COLOR_NULL);
            GXSetTevOrder(GX_TEVSTAGE5, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);

            GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP2, GX_TEV_SWAP0);
            GXSetTevSwapMode(GX_TEVSTAGE4, GX_TEV_SWAP0, GX_TEV_SWAP0);
            GXSetTevSwapMode(GX_TEVSTAGE5, GX_TEV_SWAP0, GX_TEV_SWAP0);

            GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
            GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVREG0);

            GXSetTevColorIn(GX_TEVSTAGE4, GX_CC_ZERO, GX_CC_TEXC, GX_CC_C0, GX_CC_ZERO);
            GXSetTevColorOp(GX_TEVSTAGE4, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);

            GXSetTevKColorSel(GX_TEVSTAGE5, GX_TEV_KCSEL_K2);
            GXSetTevColorIn(GX_TEVSTAGE5, GX_CC_ZERO, GX_CC_KONST, GX_CC_C0, GX_CC_CPREV);
            GXSetTevColorOp(GX_TEVSTAGE5, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

            if (Asura_Photon_System::NumberOfLocalPhotons > 2) {

                xLightPos = Asura_Photon_System::LocalPhotons[2].GetPosition();
                PSVECSubtract((const Vec *)&xLightPos, (const Vec *)&Asura_GX_Environment::s_xMeshPos, (Vec *)&xLightPos);
                fRange = Asura_Photon_System::LocalPhotons[2].GetRange();
                fTemp = 1.0f / (2.0f * fRange);
                afTexMatrixXZ[0][0] = fTemp;
                afTexMatrixXZ[0][3] = 0.5f - xLightPos.x * fTemp;
                afTexMatrixXZ[1][2] = fTemp;
                afTexMatrixXZ[1][3] = 0.5f - xLightPos.z * fTemp;
                afTexMatrixY[0][1] = fTemp;
                afTexMatrixY[0][3] = 0.5f - xLightPos.y * fTemp;
                GXLoadTexMtxImm(afTexMatrixXZ, 45, GX_MTX2x4);
                GXLoadTexMtxImm(afTexMatrixY, 48, GX_MTX2x4);
                GXSetTexCoordGen2(GX_TEXCOORD5, GX_TG_MTX2x4, GX_TG_POS, 45, GX_FALSE, 125);
                GXSetTexCoordGen2(GX_TEXCOORD6, GX_TG_MTX2x4, GX_TG_POS, 48, GX_FALSE, 125);

                GXSetTevOrder(GX_TEVSTAGE6, GX_TEXCOORD5, GX_TEXMAP3, GX_COLOR1A1);
                GXSetTevOrder(GX_TEVSTAGE7, GX_TEXCOORD6, GX_TEXMAP3, GX_COLOR_NULL);
                GXSetTevOrder(GX_TEVSTAGE8, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);

                GXSetTevSwapMode(GX_TEVSTAGE6, GX_TEV_SWAP3, GX_TEV_SWAP0);
                GXSetTevSwapMode(GX_TEVSTAGE7, GX_TEV_SWAP0, GX_TEV_SWAP0);
                GXSetTevSwapMode(GX_TEVSTAGE8, GX_TEV_SWAP0, GX_TEV_SWAP0);

                GXSetTevColorIn(GX_TEVSTAGE6, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
                GXSetTevColorOp(GX_TEVSTAGE6, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVREG0);

                GXSetTevColorIn(GX_TEVSTAGE7, GX_CC_ZERO, GX_CC_TEXC, GX_CC_C0, GX_CC_ZERO);
                GXSetTevColorOp(GX_TEVSTAGE7, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);

                GXSetTevKColorSel(GX_TEVSTAGE8, GX_TEV_KCSEL_K3);
                GXSetTevColorIn(GX_TEVSTAGE8, GX_CC_ZERO, GX_CC_KONST, GX_CC_C0, GX_CC_CPREV);
                GXSetTevColorOp(GX_TEVSTAGE8, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            }
        }
    }
}

// Loads the vertex arrays, plus the module's model matrix for a mesh that uses its module's collision mesh. Keeps the
// mesh position and the index maps the strips read.
void Asura_GX_Env_Mesh::SetupArrays(unsigned int uModule) const
{
    if (m_bUsesCollisionMesh) {
        const Asura_Module *pxModule = Asura_Module_System::s_xHandler.GetModuleData(uModule);
        Asura_CollisionMesh *pxCMesh = pxModule->m_pxCollisionMesh;

        Mtx xViewMatrix;
        Mtx xInvTransViewMatrix;
        PSMTXTrans(xViewMatrix, pxModule->Position.x, pxModule->Position.y, pxModule->Position.z);
        PSMTXConcat(Asura_GX::s_xViewMatrix, xViewMatrix, xViewMatrix);
        PSMTXInverse(Asura_GX::s_xViewMatrix, xInvTransViewMatrix);
        PSMTXTranspose(xInvTransViewMatrix, xInvTransViewMatrix);

        GXLoadPosMtxImm(Asura_GX::s_xViewMatrix, 0);
        GXLoadNrmMtxImm(xInvTransViewMatrix, 0);
        GXSetArray(GX_VA_POS, pxCMesh->m_pxVertices, sizeof(Asura_Vector_3));
        Asura_GX_Environment::s_xMeshPos = pxModule->Position;
    } else {

        GXSetArray(GX_VA_POS, m_pxPositions, sizeof(Asura_Vector_3));
        Asura_GX_Environment::s_xMeshPos.Zero();
    }

    if (!Asura_GX::s_bWireFrame) {
        if (Asura_GX_Environment::s_uExportFlags & 2) {
            GXSetArray(GX_VA_NRM, Asura_GX_Environment::s_pxNormalTable, sizeof(Asura_Vector_3));
        }
        GXSetArray(GX_VA_TEX0, m_psTexCoords, 2 * sizeof(short));
        GXSetArray(GX_VA_CLR0, m_pcColours, 3);
    }

    Asura_GX_Environment::s_pucNormalIndices = m_pucNormalIndices;
    Asura_GX_Environment::s_pusPositionMap = m_pusIndexMap;
}

// Draws the strip: display list if it has one; else the project's strip callback if set; else each vertex's
// position, normal, colour and texture-coordinate indices straight to the GX FIFO.
void Asura_GX_Env_Tristrip::Render(bool bAddToStats) const
{
    if (m_pDisplayList && dbg_bUseDisplayLists) {
        GXCallDisplayList(m_pDisplayList, m_uDisplayListSize);
    } else if (s_pfnRenderStripCB) {
        s_pfnRenderStripCB(this);
    } else {
        unsigned short *pusPosMap = Asura_GX_Environment::s_pusPositionMap;
        unsigned char *pucNormalMap = Asura_GX_Environment::s_pucNormalIndices;


        unsigned short *pusCompIndex = m_pusVtxIndices;
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, (unsigned short)m_uNumberOfIndices);
        for (unsigned int u = 0; u < m_uNumberOfIndices;) {
            unsigned short usVertexIndex = *pusCompIndex;
            if (usVertexIndex & 0x8000) {
                unsigned short usEndIndex = pusCompIndex[1] & 0x7FFF;
                for (usVertexIndex = *pusCompIndex & 0x7FFF; usVertexIndex <= usEndIndex; usVertexIndex++) {
                    GXPosition1x16(pusPosMap[usVertexIndex]);
                    GXNormal1x8(pucNormalMap[usVertexIndex]);
                    GXColor1x16(usVertexIndex);
                    GXTexCoord1x16(usVertexIndex);
                    u++;
                }
                if (pusCompIndex[1] & 0x8000) {
                    GXPosition1x16(pusPosMap[usEndIndex]);
                    GXNormal1x8(pucNormalMap[usEndIndex]);
                    GXColor1x16(usEndIndex);
                    GXTexCoord1x16(usEndIndex);
                    usEndIndex++;
                    GXPosition1x16(pusPosMap[usEndIndex]);
                    GXNormal1x8(pucNormalMap[usEndIndex]);
                    GXColor1x16(usEndIndex);
                    GXTexCoord1x16(usEndIndex);
                    GXPosition1x16(pusPosMap[usEndIndex]);
                    GXNormal1x8(pucNormalMap[usEndIndex]);
                    GXColor1x16(usEndIndex);
                    GXTexCoord1x16(usEndIndex);
                    u += 3;
                }
                pusCompIndex += 2;
            } else {
                GXPosition1x16(pusPosMap[usVertexIndex]);
                GXNormal1x8(pucNormalMap[usVertexIndex]);
                GXColor1x16(usVertexIndex);
                GXTexCoord1x16(usVertexIndex);
                pusCompIndex++;
                u++;
            }
        }
        GXEnd();
    }

    if (bAddToStats) {
        Asura_Render::AddToTrianglesRendered(m_uNumberOfIndices - 2, 0);
    }
}
