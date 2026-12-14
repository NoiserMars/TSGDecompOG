#ifndef ASURA_SHAPE_SYSTEM_H
#define ASURA_SHAPE_SYSTEM_H

// Shape system and shape-sound system, one handler each.
#include "Asura_TemplateHashTree.h"
#include "Asura_Sound_System.h"

class Asura_Shape;
class Asura_Chunk_Stream;
class Asura_Bounding_Box;
class Asura_Vector_3;
// Shape's hit and destroyed sounds.
class Asura_ShapeSounds {
public:
    unsigned int m_uShapeHash;      // 0x00
    int m_iHitSound;                // 0x04
    int m_iDestroyedSound;          // 0x08
};
// All loaded shapes, in a hash tree keyed by shape hash.
class Asura_Shape_Handler {
public:
    void Reset();
    void SetShapeData(unsigned int uHashID, unsigned int uFlags, Asura_Bounding_Box *pxBB);
    Asura_Shape *NewShape(unsigned int uHash, Asura_Chunk_Stream &xStream);
    Asura_Shape *GetShape(unsigned int uHash);

    Asura_TemplateHashTree<Asura_Shape> m_xShapeTree;   // 0x00
};

// Shape sounds in a hash tree keyed by shape hash; also plays a shape's destroyed sound.
class Asura_ShapeSound_Handler {
public:
    // Nodes and pending deletions are freed by the tree's own dtor.
    ~Asura_ShapeSound_Handler() {}
    void Reset();
    Asura_Sound_ID GetDestroyedSound(unsigned int uShapeHash);
    void AddShapeSounds(const Asura_ShapeSounds &xShapeSounds);
    void PlayDestroyedSound(unsigned int uShapeHash, const Asura_Vector_3 &xPosition);
private:
    static void PlaySound(Asura_Sound_ID eSound, const Asura_Vector_3 &xPosition);
    const Asura_ShapeSounds *GetShapeSounds(unsigned int uShapeHash);

public:
    Asura_TemplateHashTree<Asura_ShapeSounds> m_xShapeSoundTree;   // 0x00
};
//-----------------------------------------------------------------------------
// Purpose: Shape system and its one handler.
//-----------------------------------------------------------------------------
class Asura_Shape_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static Asura_Shape_Handler &GetCurrentHandler() { return s_xHandler; }
    static Asura_Shape_Handler s_xHandler;
};
// Shape-sound system, likewise one handler.
class Asura_ShapeSound_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static Asura_ShapeSound_Handler s_xHandler;
};
// Layout checks
typedef char AsuraShapeSoundsSize[sizeof(Asura_ShapeSounds) == 12 ? 1 : -1];
typedef char AsuraShapeHandlerSize[sizeof(Asura_Shape_Handler) == 24 ? 1 : -1];
typedef char AsuraShapeSoundHandlerSize[sizeof(Asura_ShapeSound_Handler) == 24 ? 1 : -1];

#endif
