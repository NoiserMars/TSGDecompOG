#ifndef ASURA_COLLISION_OBJECT_H
#define ASURA_COLLISION_OBJECT_H

// Base of every collision shape. Holds the bounding box and radius plus the overall flags, material and material
// response.
#include "Asura_Bounding_Box.h"

class Asura_Vector_3;
class Asura_Matrix_3x3;
class Asura_Collision_Poly;
class Asura_CollisionMesh;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;

//-----------------------------------------------------------------------------
// Purpose: Base collision shape.
//-----------------------------------------------------------------------------
// Default line-of-sight test is against the rotated bounding box; no polygons, no mesh.
class Asura_Collision_Object {
public:
    Asura_Collision_Object();
    virtual int FillPolyArray(int iMaxNumber, Asura_Collision_Poly *&pxPolyPtr, const Asura_Vector_3 &xPosition,
                              const Asura_Matrix_3x3 *pxOrient) const;
    virtual bool LOSTest(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                         const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput) const
    {
        return LOSTestRotatedBB(xPosition, xOrientation, pxInput, pxOutput);
    }
    virtual Asura_CollisionMesh *GetMesh() const { return 0; }
protected:
    virtual ~Asura_Collision_Object() {}

    void ResetBB();
public:
    bool LOSTestRotatedBB(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                          const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput) const;
    bool LOSTestSphere(const Asura_Vector_3 &xPosition, const Asura_LOS_InputData *pxInput,
                       Asura_LOS_OutputData *pxOutput) const;
    const Asura_Bounding_Box &GetBoundingBox() const { return m_xBoundingBox; }

    Asura_Bounding_Box m_xBoundingBox;            // 0x04
    float m_fBoundingRadius;                      // 0x1C
    unsigned short m_usOverallFlags;              // 0x20
    short m_sOverallMaterial;                     // 0x22
protected:
    unsigned int m_uOverallMaterialResponse;      // 0x24
};
typedef char AsuraCollisionObjectSize[sizeof(Asura_Collision_Object) == 40 ? 1 : -1];

#endif
