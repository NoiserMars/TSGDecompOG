#ifndef SIMP_SERVERENTITY_SEESAW_H
#define SIMP_SERVERENTITY_SEESAW_H
// Server-side see-saw. Physical object tipping about a pivot under its own weight plus the physics bodies
// resting on it. Springs back towards level; sound while it moves.
#include "Axon_PickupViews.h"
#include "Asura_HashedList.h"
#include "Asura_StreamValueViews.h"

class Asura_Message;
class Asura_Chunk_Stream;

// Per update: tipping torques about the pivot (own centre of mass + every resting body) turn it about x and z.
// Springs pull it back, drag slows it, angles are clamped with a bounce off the limits. A body touching it
// without resting on it blocks that direction. Every see-saw kept in s_xList.
class Simp_ServerEntity_SeeSaw : public virtual Simp_ServerEntity_PhysicalObject {
public:
    Simp_ServerEntity_SeeSaw(unsigned int uGUID);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual bool IsChunkBufferServerOnly() const;
    virtual void Update();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual ~Simp_ServerEntity_SeeSaw();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    void SetActive(const bool bActive);

    union {
        unsigned int m_uSeeSawFlags;                     // 0x08
        struct {
            unsigned int m_bActive : 1;                  // bit 31
            unsigned int m_uSeeSawSpareFlags : 32;       // 0x0C
        };
    };
    Asura_Vector_3 m_xPivot;                             // 0x10 the pivot, relative to the see-saw
    Asura_Vector_3 m_xPivotWorld;                        // 0x1C the pivot in the world
    Asura_Euler_3 m_xOrient;                             // 0x28 the resting orientation
    Asura_Vector_3 m_xCentreOfMass;                      // 0x34 relative to the see-saw
    float m_fMass;                                       // 0x40 (10.0 at construction)
    float m_fMinX, m_fMaxX, m_fMinZ, m_fMaxZ;            // 0x44 the angle limits (-10 / 10 degrees)
    float m_fXSpeed, m_fZSpeed;                          // 0x54 the turning speeds
    float m_fXSpring, m_fZSpring;                        // 0x5C (5.0)
    float m_fXDrag, m_fZDrag;                            // 0x64 (5.0)
    float m_fXDragThreshold, m_fZDragThreshold;          // 0x6C below these speeds no drag applies (0: always)
    float m_fGScale;                                     // 0x74 (1.0)
    float m_fXInertia, m_fZInertia;                      // 0x78 (1.0)
    float m_fXElasticity, m_fZElasticity;                // 0x80 the bounce off the limits
    Asura_Euler_3 m_xRelativeOrient;                     // 0x88 the current tilt
    float m_fOrientScale;                                // 0x94 how much of the tilt is applied (1.0)
    float m_fOrientScaleRate;                            // 0x98 the rate the scale changes at
    float m_fMovingSoundSpeed;                           // 0x9C the speed above which it counts as moving
    unsigned int m_uStartMovingSoundHash;                // 0xA0 the sound event played when it starts moving
    unsigned int m_uStopMovingSoundHash;                 // 0xA4 the sound event played when it stops
    bool m_bMoving;                                      // 0xA8

    static Asura_Hashed_List<Simp_ServerEntity_SeeSaw> s_xList;
};
typedef char SimpServerSeeSawPivotOffset[(unsigned)&((Simp_ServerEntity_SeeSaw *)0)->m_xPivot == 16 ? 1 : -1];
typedef char SimpServerSeeSawMovingOffset[(unsigned)&((Simp_ServerEntity_SeeSaw *)0)->m_bMoving == 168 ? 1 : -1];
typedef char SimpServerSeeSawSize[sizeof(Simp_ServerEntity_SeeSaw) == 320 ? 1 : -1];

#endif
