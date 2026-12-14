#ifndef ASURA_GX_SMOOTHSKIN_H
#define ASURA_GX_SMOOTHSKIN_H

// Wii smooth (skinned) mesh. Packed vertices, texture coords, bone weights and colours, the display list that draws
// it, and the ring of transformed vertices the CPU fills for the GPU each frame.
#include "Asura_Vector_3.h"
#include "Asura_GX_DisplayList.h"

// Packed skin vertex: position in signed 16-bit fixed point, normal in signed bytes.
class Asura_GX_SmoothSkin_Vertex {
public:
    short m_sX, m_sY, m_sZ;                     // 0x00
    signed char m_cNX, m_cNY, m_cNZ, m_cNPad;   // 0x06
};

// Packed texture coordinate.
class Asura_GX_SmoothSkin_TexInfo {
public:
    short m_sU, m_sV;                           // 0x00
};

// One bone's influence on a vertex. A vertex's influences run on until their weights add up to 255.
class Asura_GX_SmoothSkin_BoneInfo {
public:
    unsigned char m_ucBoneIndex;                // 0x00
    unsigned char m_ucBoneWeight;               // 0x01
};

// Run of indices drawn with one element.
class Asura_GX_SmoothSkin_Element {
public:
    unsigned int m_uMaxIndex;                   // 0x00
    int m_iElementID;                           // 0x04
};

// Transformed vertex, as the GPU reads it.
class Asura_GX_SmoothSkin_Output_Vertex {
public:
    Asura_GX_SmoothSkin_Output_Vertex() {}

    Asura_Vector_3 m_xPosition;                 // 0x00
    Asura_Vector_3 m_xNormal;                   // 0x0C
};

// Smooth skin in Wii form. Each frame its bones move the vertices into the render buffer; the skin's display list
// then draws it once per camera.
class Asura_GX_SmoothSkin {
public:
    Asura_GX_SmoothSkin()
        : m_uNumberOfIndices(0), m_uNumberOfVertices(0), m_uNumberOfBoneInfos(0), m_pxVertices(0), m_pxTexInfo(0),
          m_pxBoneInfo(0), m_pusIndices(0)
    {
    }
    ~Asura_GX_SmoothSkin()
    {
        delete[] m_pusIndices;
        delete[] m_pxVertices;
        delete[] m_pxTexInfo;
        delete[] m_pxBoneInfo;
        delete[] m_pxElements;
        delete[] m_pucColours;
    }
    void LoadFromChunk(int fileHandle, unsigned int uChunkVersion, unsigned int uChunkFlags);
    void CalculateBoneOffsets() const;
    void CalculateAndConvertVertexPositions(const bool bRenderSimple) const;
    void BeginRender(int iTexIDOverride) const;
    bool ShouldRenderSimple(unsigned int uCamVisFlags) const;
    void SetupArrays() const;
    void Render(unsigned int uCamVisFlags) const;
    int GetMaterialID() const { return m_iMaterialID; }
    bool GetIncludeNormals() const { return m_bIncludeNormals; }

    int m_iMaterialID;                                  // 0x00
    unsigned int m_uNumberOfIndices;                    // 0x04
    unsigned int m_uNumberOfVertices;                   // 0x08
    unsigned int m_uNumberOfBoneInfos;                  // 0x0C
    unsigned int m_uNumberOfElements;                   // 0x10
    unsigned int m_uColourDepth;                        // 0x14
    Asura_GX_SmoothSkin_Vertex *m_pxVertices;           // 0x18
    Asura_GX_SmoothSkin_TexInfo *m_pxTexInfo;           // 0x1C
    Asura_GX_SmoothSkin_BoneInfo *m_pxBoneInfo;         // 0x20
    unsigned short *m_pusIndices;                       // 0x24
    Asura_GX_SmoothSkin_Element *m_pxElements;          // 0x28
    unsigned char *m_pucColours;                        // 0x2C
    bool m_bIncludeNormals;                             // 0x30
    Asura_GX_DisplayListBlock m_xDisplayListBlock;      // 0x34
};
typedef char AsuraGXSmoothSkinSize[sizeof(Asura_GX_SmoothSkin) == 60 ? 1 : -1];

// Ring of transformed skin vertices shared by every smooth skin. Each frame the CPU takes the next run of the
// buffer. The GPU index follows the CPU index as draws complete; the CPU waits instead of overwriting vertices the
// GPU still has to read.
class Asura_GX_SmoothSkin_RenderBuffer {
public:
    static void IncrementGPUPtr();
    static void PostRenderVerts();
    static void AllocateRenderVertices(unsigned int uNumberOfVertices);

    static Asura_GX_SmoothSkin_Output_Vertex s_axRenderVertices[40000];
    static unsigned int s_auRenderVertexPtr[128];
    static volatile unsigned int s_pxRenderVertexGPUIndex;
    static unsigned int s_pxRenderVertexCPUIndex;
};

#endif
