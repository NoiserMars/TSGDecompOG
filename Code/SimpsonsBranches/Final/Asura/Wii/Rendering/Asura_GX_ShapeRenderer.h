#ifndef ASURA_GX_SHAPERENDERER_H
#define ASURA_GX_SHAPERENDERER_H

#include "Asura_Vector_3.h"

class Asura_HashTree;

// Shape vertex: position, normal, texture coords.
class Asura_GX_Shape_Vertex {
public:
    Asura_Vector_3 m_xPosition;                 // 0x0
    Asura_Vector_3 m_xNormal;                   // 0xC
    float m_fU;                                 // 0x18
    float m_fV;                                 // 0x1C
};
typedef char AsuraGXShapeVertexSize[sizeof(Asura_GX_Shape_Vertex) == 32 ? 1 : -1];

// Loaded shape, an indexed vertex list drawn with one material.
class Asura_GX_Shape {
public:
    ~Asura_GX_Shape()
    {
        delete[] m_pusIndices;
        delete[] m_pxVertices;
    }
    void Render(unsigned int uCamVisFlags, float fAlpha);

    unsigned int m_iMaterialID;                 // 0x0
    unsigned int m_uNumberOfIndices;            // 0x4
    unsigned int m_uNumberOfVertices;           // 0x8
    Asura_GX_Shape_Vertex *m_pxVertices;        // 0xC
    unsigned short *m_pusIndices;               // 0x10
};
typedef char AsuraGXShapeSize[sizeof(Asura_GX_Shape) == 20 ? 1 : -1];

// Wii shape renderer (static). Stores loaded shapes, finds them by name hash, renders them.
class Asura_GX_ShapeRenderer {
public:
    static void Reset();
    static bool AddShape(int fileHandle);
    static void RenderShape(unsigned int uHashID, unsigned int uCamVisFlags, float fAlpha);
    static int GetShapeMaterial(unsigned int uHashID);

    static Asura_HashTree *s_pxHashTree;
    static bool s_bInitialised;
    static Asura_GX_Shape **s_ppxShapeStorage;
    static unsigned int s_uNumberOfShapes;
};

#endif
