#ifndef ASURA_PHYSICS_RESTFRAME_H
#define ASURA_PHYSICS_RESTFRAME_H

// Asura_Physics_RestFrame.h (October 25, 2026, batch as204). Header name from the prototype file table of CU
// 0xc3d81. Layout = prototype class DIE 0xb3113, 108 bytes; retail Create allocates 108, and UpdateAll / Create /
// Destroy / Link / Unlink / TransformPosition / TransformOrientation touch +0..+104 at the DIE offsets.
// Interface from the AvP PDB (Xbox 360 Asura, same class): static Initialise / Reset / Shutdown / UpdateAll / Create /
// Destroy, Link, Unlink, SetParent, IsValid, IsUsed, TransformPosition, TransformOrientation, static s_pxHeadOfList,
// private ctor / dtor / Update (retail GLOBAL s_pxHeadOfList__23Asura_Physics_RestFrame, .sbss 0x8062c15c).
// Inline bodies, all inlined, no prototype / Darts / retail copy of any:
//   ctor and dtor empty. Create's double `cmpwi r3,0` after malloc is new's null test around an empty ctor; Reset's
//   `beq` over free is delete's null test around an empty dtor.
//   Update = prototype UpdateAll line 59 (one line for the whole refresh, so an inlined helper): previous pos, new pos
//   from the parent's centre of mass, transposed previous orientation, new orientation.
//   IsValid tests the parent (UpdateAll line 57), IsUsed the reference count (line 64).
// RECOVERY DEBT: IsValid / IsUsed bodies inferred from the single tests at lines 57 / 64 (`!= 0` forms; AvP only has
// the signatures). SetParent's body (unused here; in the drafted source Create line 95 and Destroy line 109 store the
// pointer directly). Parameter names of Create (pxParent is the prototype's), Destroy, TransformPosition and
// TransformOrientation: the prototype records none for these leaf DIEs, so they're reconstruction names.
#include "Asura_AVector3.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_Physics_RigidBody.h"

class Asura_Physics_RestFrame {                                         // DIE 0xb3113
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void UpdateAll();
    static Asura_Physics_RestFrame *Create(const Asura_Physics_RigidBodyInstance *pxParent);
    static void Destroy(Asura_Physics_RestFrame *pxRestFrame);

    void Link();
    void Unlink();
    bool IsValid() const { return m_pxParentObject != 0; }
    bool IsUsed() const { return m_uReferenceCount != 0; }

    void TransformPosition(Asura_AVector3 &xPosition) const;
    void TransformOrientation(Asura_AMatrix3x3 &xOrientation) const;

    static Asura_Physics_RestFrame *s_pxHeadOfList;

private:
    Asura_Physics_RestFrame() {}
    ~Asura_Physics_RestFrame() {}

    void Update()
    {
        m_xLastPosition = m_xPosition;
        m_xPosition = m_pxParentObject->GetCentreOfMass();
        m_xLastOrientationTransposed = m_xOrientation;
        m_xLastOrientationTransposed.Transpose();
        m_xOrientation = m_pxParentObject->GetOrientation();
    }

    Asura_AMatrix3x3 m_xLastOrientationTransposed;                      // +0
    Asura_AMatrix3x3 m_xOrientation;                                    // +36
    Asura_AVector3 m_xPosition;                                         // +72
    Asura_AVector3 m_xLastPosition;                                     // +84
    const Asura_Physics_RigidBodyInstance *m_pxParentObject;            // +96
    unsigned int m_uReferenceCount;                                     // +100
    Asura_Physics_RestFrame *m_pxNext;                                  // +104
};
typedef char AsuraPhysicsRestFrameSize[sizeof(Asura_Physics_RestFrame) == 108 ? 1 : -1];

#endif
