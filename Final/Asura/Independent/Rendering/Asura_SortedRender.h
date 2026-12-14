#ifndef ASURA_SORTEDRENDER_H
#define ASURA_SORTEDRENDER_H

// Sorted-render queue. Items sit in a sort-key tree and get drawn in order.

#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"

class Asura_Animation;
class Asura_ClientEntity_Glass;
class Asura_Shape_Instance;

enum Asura_SortedRenderItem_Type {
    ASURA_SORTEDRENDERITEM_TYPE_SHAPE,
    ASURA_SORTEDRENDERITEM_TYPE_ANIMATION_SMOOTH_SKIN,
    ASURA_SORTEDRENDERITEM_TYPE_ANIMATION_HIERARCHICAL,
    ASURA_SORTEDRENDERITEM_TYPE_GLASS,
    ASURA_SORTEDRENDERITEM_TYPE_TOOLSMESH,
    ASURA_SORTEDRENDERITEM_TYPE_TOOLSCUBOID,
    ASURA_SORTEDRENDERITEM_NUM_TYPES
};

// Queue item, linked into the tree by sort key.
struct Asura_SortedRenderItem {
    void RenderRecursive() const;
    // Opaque item key: texture in the low bits, platform bias above. Translucent items sort after all opaque ones.
    void SetupSortKey(int iSortKey, bool bTranslucent)
    {
        iSortKey |= Platform_GetSortBias() << 16;
        if (bTranslucent)
            iSortKey |= 0x80000000;
        m_uSortKey = iSortKey;
    }
    inline void SetupAlphaSortKey(int iCamera, const Asura_Vector_3 &xPosition);
    unsigned int Platform_GetSortBias() const;

    Asura_SortedRenderItem_Type m_eType;          // 0x00
    unsigned int m_uSortKey;                      // 0x04
    Asura_SortedRenderItem *m_pxLower;            // 0x08
    Asura_SortedRenderItem *m_pxHigher;           // 0x0C
};

// Queued shape instance.
struct Asura_SortedRenderItem_Shape : public Asura_SortedRenderItem {
    // Fills in a new item.
    void Set(Asura_Shape_Instance *pxSI)
    {
        m_pxLower = 0;
        m_pxHigher = 0;
        m_eType = ASURA_SORTEDRENDERITEM_TYPE_SHAPE;
        m_pxSI = pxSI;
    }
    inline void Render() const;

    Asura_Shape_Instance *m_pxSI;                 // 0x10
    unsigned int m_uCamVisFlags;                  // 0x14
};

// Queued animation, with draw transform and bounding sphere.
struct Asura_SortedRenderItem_Animation : public Asura_SortedRenderItem {
    // Fills in a new item.
    void Set(Asura_SortedRenderItem_Type eType, Asura_Animation *pxAnimation, const Asura_Vector_3 &xPosition,
             const Asura_Matrix_3x3 &xOrient, unsigned int uCamVisFlags, unsigned int uRenderFlags,
             const Asura_Vector_3 &xBSCentre)
    {
        m_pxLower = 0;
        m_pxHigher = 0;
        m_eType = eType;
        m_pxAnimation = pxAnimation;
        m_xPosition = xPosition;
        m_xOrient = xOrient;
        m_uCamVisFlags = uCamVisFlags;
        m_uRenderFlags = uRenderFlags;
        m_xBSCentre = xBSCentre;
    }
    void Render() const;

    Asura_Animation *m_pxAnimation;               // 0x10
    Asura_Vector_3 m_xPosition;                   // 0x14
    Asura_Matrix_3x3 m_xOrient;                   // 0x20
    unsigned int m_uCamVisFlags;                  // 0x44
    unsigned int m_uRenderFlags;                  // 0x48
    Asura_Vector_3 m_xBSCentre;                   // 0x4C
    float m_fBSRadius;                            // 0x58
};

// Queued glass pane.
struct Asura_SortedRenderItem_Glass : public Asura_SortedRenderItem {
    inline void Render() const;

    Asura_ClientEntity_Glass *m_pxGlass;          // 0x10
    unsigned int m_uCamVisFlags;                  // 0x14
};

//-----------------------------------------------------------------------------
// Purpose: Sorted-render queue, max 300 items, built in a fixed storage block between Start and End.
//-----------------------------------------------------------------------------
class Asura_SortedRender {
public:
    static void Start();
    static void End();
    static void AddShape(Asura_Shape_Instance *pxSI, unsigned int uCamVisFlags);
    static void AddAnimation(Asura_Animation *pxAnimation, const Asura_Vector_3 &_xPosition, const Asura_Matrix_3x3 &_xOrient,
                             unsigned int uCamVisFlags, unsigned int uRenderFlags, const Asura_Vector_3 &_xBSCentre,
                             float fBSRadius);
    static bool m_bActive;
    static int s_iQueueSize;
    static Asura_SortedRenderItem *s_apxRenderQueue[300];

protected:
    // Space for one item. If the queue or store is full, draw it and restart the queue first.
    static void *AllocateSpace(unsigned int uSize)
    {
        if (s_uStorageUsed + uSize > sizeof(s_acRenderItemStorage) || s_iQueueSize >= 300) {
            End();
            Start();
        }
        void *pSpace = &s_acRenderItemStorage[s_uStorageUsed];
        s_uStorageUsed += uSize;
        return pSpace;
    }

    static unsigned int s_uStorageUsed;
    static char s_acRenderItemStorage[16384];
};

#endif
