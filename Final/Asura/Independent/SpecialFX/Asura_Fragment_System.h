#ifndef ASURA_FRAGMENT_SYSTEM_H
#define ASURA_FRAGMENT_SYSTEM_H

// Fragment types loaded for the level. Each is a list of shapes thrown out when an object is destroyed.
#include "Asura_Vector_3.h"
#include "Asura_HashTree.h"
#include "Asura_ResourceAllocator.h"

class Asura_Matrix_3x3;
class Asura_Bounding_Box;

// Fragment of a fragment type: shape, pos, flags (2: the destroyed shape), quantity.
class Asura_Fragment {
public:
    Asura_Fragment();
    unsigned int m_uShapeHash;                  // 0x00
    Asura_Vector_3 m_xPosition;                 // 0x04
    unsigned int m_uFlags;                      // 0x10
    int m_iQuantity;                            // 0x14
};
typedef char AsuraFragmentSize[sizeof(Asura_Fragment) == 24 ? 1 : -1];

// Fragment type: hash, fragments, animated flag. The fragment array belongs to the fragment resource.
class Asura_FragmentType {
public:
    Asura_FragmentType(unsigned int uHash)
        : m_uFragmentHash(uHash), m_iNumberOfFragments(0), m_pxFragments(0), m_bAnimatedFragment(false)
    {
    }
    ~Asura_FragmentType()
    {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_FRAGMENT);
        if (m_pxFragments)
        {
            delete[] m_pxFragments;
            m_pxFragments = 0;
        }
        Asura_ResourceAllocator::PopResource();
    }
    void GenerateFragments(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                           const Asura_Bounding_Box *pxBoundingBox, const Asura_Vector_3 *pxVelocity, float fEnergy);
    // Shape of the first fragment flagged as the destroyed shape, or 0.
    unsigned int GetDestroyedShapeHash()
    {
        for (int i = 0; i < m_iNumberOfFragments; i++) {
            if (m_pxFragments[i].m_uFlags & 2)
                return m_pxFragments[i].m_uShapeHash;
        }
        return 0;
    }
    unsigned int m_uFragmentHash;               // 0x00
    int m_iNumberOfFragments;                   // 0x04
    Asura_Fragment *m_pxFragments;              // 0x08
    bool m_bAnimatedFragment;                   // 0x0C
};
typedef char AsuraFragmentTypeSize[sizeof(Asura_FragmentType) == 16 ? 1 : -1];

class Asura_Shape_Instance;

// Static fragment service. Up to 100 fragment types, also kept in a hash tree.
class Asura_Fragment_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static bool NewFragmentType(unsigned int uHash, Asura_FragmentType *&pxFragmentType);
    static Asura_FragmentType *GetFragmentType(unsigned int uHash);
    static unsigned int GetDestroyedShapeHash(unsigned int uFragmentHash);
    static void GenerateFragments(const Asura_Shape_Instance *pxShapeInstance, const Asura_Vector_3 *pxVelocity, float fEnergy);

private:
    static Asura_HashTree *s_pxFragmentTree;
    static int s_iNumberOfFragmentTypes;
    static Asura_FragmentType *s_apxFragmentTypes[100];
};

#endif
