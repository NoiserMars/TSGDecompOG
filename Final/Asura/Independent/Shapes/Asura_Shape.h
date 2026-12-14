#ifndef ASURA_SHAPE_H
#define ASURA_SHAPE_H

// Shapes (meshes the game renders and collides with) plus render data.
#include "Asura_Collision_Box.h"
#include "Asura_CollisionMesh.h"
class Asura_Shape_RenderData;
class Asura_Shape_Instance;
class Asura_Chunk_Stream;
class Asura_Bounding_Box;
// Shape render data base.
class Asura_Mesh;
class Asura_Shape_RenderData {
public:
    virtual ~Asura_Shape_RenderData() {}
    virtual int GetChunkBufferSize() = 0;
    virtual void FillInChunkBuffer(char *&pcChunkBuffer) = 0;
    virtual void Load(unsigned int uHandle) = 0;
    virtual void GetFragmentHashFromMesh(unsigned int &uHash) const = 0;
};
// Wii render data: the mesh.
class Asura_Platform_Shape_RenderData : public Asura_Shape_RenderData {
public:
    Asura_Platform_Shape_RenderData(const char *&pcChunkBuffer);
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void Load(unsigned int uHandle);
    virtual void GetFragmentHashFromMesh(unsigned int &uHash) const;

    Asura_Mesh *m_pxTheMesh;   // 0x04
};

//-----------------------------------------------------------------------------
// Purpose: Shape. Flags, hash IDs, line-of-sight + dynamics collision data, render data.
//-----------------------------------------------------------------------------
class Asura_Shape {
public:
    Asura_Shape(unsigned int uHash, Asura_Chunk_Stream &xStream);
    virtual ~Asura_Shape();
    void SetShapeData(unsigned int uFlags, Asura_Bounding_Box *pxBB);
private:
    friend class Asura_SortedRender;
    unsigned int Platform_GetMaterialIdx() const;
    bool Platform_IsOpaque() const;
    void Platform_Render(const Asura_Shape_Instance *pxShapeInst, unsigned int uFlags, unsigned int uCamVisFlags) const;
public:
    void Project_Render(const Asura_Shape_Instance *instance, unsigned int cameraVisibilityFlags, unsigned int renderFlags) const;
    // Dynamics collision mesh if any; else the dynamics box if flag bit 0 is set; else the line-of-sight mesh.
    const Asura_Collision_Object *GetDynamicsCollisionData() const
    {
        if (m_pxDynamicsCollisionMesh)
            return m_pxDynamicsCollisionMesh;
        if (m_uFlags & 1)
            return m_pxDynamicsCollisionData;
        return m_pxLOSCollisionData;
    }

    unsigned int m_uFlags;                                  // 0x04 bit 0: dynamics uses the box
    unsigned int m_uHashID;                                 // 0x08
    unsigned int m_uFragmentHashID;                         // 0x0C
    Asura_CollisionMesh *m_pxLOSCollisionData;              // 0x10
    Asura_CollisionMesh *m_pxDynamicsCollisionMesh;         // 0x14
    Asura_Collision_Box *m_pxDynamicsCollisionData;         // 0x18
private:
    Asura_Shape_RenderData *m_pxRenderData;                 // 0x1C
};
typedef char AsuraShapeSize[sizeof(Asura_Shape) == 32 ? 1 : -1];

#endif
