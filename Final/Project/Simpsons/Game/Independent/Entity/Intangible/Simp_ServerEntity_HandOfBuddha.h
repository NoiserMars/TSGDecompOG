#ifndef SIMP_SERVERENTITY_HANDOFBUDDHA_H
#define SIMP_SERVERENTITY_HANDOFBUDDHA_H
#include "Asura_ServerEntity_ActivatableWithPosition.h"
class Simp_ServerEntity_HandOfBuddha_Hand;
class Simp_ServerEntity_PhysicsObject;

// Server half of Lisa's Hand of Buddha. Owns the hand and moves it over the level; picks up, holds and drops
// objects for the client; exits when Lisa stops using it.
class Simp_ServerEntity_HandOfBuddha : public Asura_ServerEntity_ActivatableWithPosition {
public:
    Simp_ServerEntity_HandOfBuddha(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Simp_ServerEntity_HandOfBuddha();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    virtual bool IsFilledFromChunkBuffer() const;
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void MakeClientUpdateMessage();
    virtual void OnTrigger();
    void Start();
    void StopHandOfBuddha();
    void DropObject();
    void PickupObject();
    void SetObjectPickupGuid();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    // True while any Hand of Buddha is active. Lisa's HUD reads it.
    static bool s_bAnyHoBActive;
    // The player who last used a Hand of Buddha port.
    static unsigned int s_uPlayerLastUsedAPortGuid;
    static Asura_Hashed_List<Simp_ServerEntity_HandOfBuddha> s_xList;
    // Finds a Hand of Buddha by GUID.
    static Simp_ServerEntity_HandOfBuddha *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    // Where the hand holds its object.
    Asura_Vector_3 *GetHeldObjectPosition() const;
    unsigned int GetDisplayHandGuid() const;
    void SetYRotation(float fYRotation);
    unsigned int GetObjectPickupGuid();
    void SetHandDirection(const Asura_Vector_3 &xDirection);
    void SetPosition(const Asura_Vector_3 &xPosition);
    void RequestExitHandOfBuddha();
    // Leaves the Hand of Buddha: stop client updates, clear the active flags, destroy the hand, drop whatever it's
    // holding.
    void ExitHandOfBuddha();
    void CheckIfObjectCanBePickedUp();
    void CheckIfObjectCanBeDropped();

    Simp_ServerEntity_HandOfBuddha_Hand *m_pxTheHand;       // 0x48
    float m_fMarkerYOffset;                                 // 0x4C
    float m_fHandHoverHeight;                               // 0x50 10 by default
    float m_fHandYPosition;                                 // 0x54
    float m_fHandMovementScale;                             // 0x58 10 by default
    float m_fStartTime;                               // 0x5C
    float m_fBoundaryEffectTimer;                               // 0x60
    unsigned int m_uLisaGuid;                               // 0x64
    unsigned int m_uHoldingObjectGuid;                      // 0x68 999 for none
    unsigned int m_uObjectToPickUpGuid;                     // 0x6C 999 for none
    Simp_ServerEntity_PhysicsObject *m_pxObjectHolding;     // 0x70
    unsigned int m_uCurrentAnimHash;                        // 0x74
    unsigned int m_uLastClientAnimPlayed;                   // 0x78
    Asura_Vector_3 m_xHandVelocity;                         // 0x7C
    mutable Asura_Vector_3 m_xHeldObjectPosition;                   // 0x88
    union {
        unsigned int m_uBuddhaFlags;                        // 0x94
        struct {
            unsigned int m_bHoBActive : 1;
            unsigned int m_bObjectDropEnabled : 1;
            unsigned int m_bDeactivating : 1;
            unsigned int m_bDropObject : 1;
            unsigned int m_bPickupObject : 1;
            unsigned int m_bStartPending : 1;         // SetPosition ignores the position while this is set
            unsigned int m_bObjectPickupEnabled : 1;
        };
    };
    union {
        unsigned int m_uSaveFlags;                          // 0x98
        struct {
            unsigned int m_bFixedCameraRotation : 1;
            unsigned int m_bNoObjectRotation : 1;
            unsigned int m_bNoHoverHeight : 1;             // Update skips the hand's height probe while this is set
            unsigned int m_uSpareFlags : 29;
        };
    };
};
// Layout checks
typedef char SimpServerHoBSize[sizeof(Simp_ServerEntity_HandOfBuddha) == 0x9c ? 1 : -1];
#define SIMP_SERVER_HOB_OFFSET(member, offset) \
    typedef char SimpServerHoB_##member##_offset[(unsigned)&((Simp_ServerEntity_HandOfBuddha *)0)->member == offset ? 1 : -1]
SIMP_SERVER_HOB_OFFSET(m_pxTheHand, 72);
SIMP_SERVER_HOB_OFFSET(m_fHandMovementScale, 88);
SIMP_SERVER_HOB_OFFSET(m_uLisaGuid, 100);
SIMP_SERVER_HOB_OFFSET(m_uObjectToPickUpGuid, 108);
SIMP_SERVER_HOB_OFFSET(m_uCurrentAnimHash, 116);
SIMP_SERVER_HOB_OFFSET(m_uLastClientAnimPlayed, 120);
SIMP_SERVER_HOB_OFFSET(m_xHandVelocity, 124);
SIMP_SERVER_HOB_OFFSET(m_uBuddhaFlags, 148);
SIMP_SERVER_HOB_OFFSET(m_uSaveFlags, 152);
#undef SIMP_SERVER_HOB_OFFSET

#endif
