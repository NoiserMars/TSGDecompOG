#ifndef SIMP_SERVERENTITY_PICKUPOBJECT_H
#define SIMP_SERVERENTITY_PICKUPOBJECT_H

// Server pickup object (collectibles, power-ups etc.) and its client update message.
#include "Simp_ServerEntity_UsableObject.h"
#include "Simp_Pickups.h"
#include "Asura_LinkList.h"

// Client update for a pickup: the usable object's update plus the use and bounce sounds and the pickup type.
class Simp_MsgData_PickupObject_ClientUpdate : public Simp_MsgData_UsableObject_ClientUpdate {
public:
    unsigned int m_uSoundUseHash;                       // 0x54
    Asura_Vector_3 m_xSoundUsePosition;                 // 0x58
    unsigned int m_uSoundBounceHash;                    // 0x64
    SIMP_PICKUPS m_eType;                               // 0x68
};
typedef char SimpMsgDataPickupObjectSize[sizeof(Simp_MsgData_PickupObject_ClientUpdate) == 108 ? 1 : -1];

// Pickup. Can fly from its spawn point to an end point, respawn after a delay, play use and bounce sounds. Every
// pickup kept in s_xList.
class Simp_ServerEntity_PickupObject : public Simp_ServerEntity_UsableObject {
public:
    // Using the pickup gives its reward to the user. CanUse says whether the user can take it (and which Simpson
    // it needs), IsInUseArea whether the user is close enough.
    virtual void Use(Simp_ServerEntity_Actor *pxUser);
    static void AddConsoleCommands();
    virtual bool CanUse(const Simp_ServerEntity_Actor *pxUser, unsigned int *puSimpsonNeeded) const;
    virtual bool IsInUseArea(const Simp_ServerEntity_Actor *pxUser) const;
    Simp_ServerEntity_PickupObject(unsigned int uGuid);
    virtual ~Simp_ServerEntity_PickupObject();
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeClientUpdateMessage();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    float m_fPickupRadius;   // 0x68
    Asura_Vector_3 m_xSpawnPoint, m_xEndPoint;   // 0x6C / 0x78
    float m_fFlightHeight, m_fFlightSpeed, m_fFlight, m_fFlightLength;   // 0x84..0x90
    float m_fRespawnDelay, m_fRespawnTimer;   // 0x94 / 0x98
    // Counted down before an inactive pickup respawns or is deactivated.
    float m_fInactiveDelay;   // 0x9C
    union {
        unsigned int m_uPickupFlags;   // 0xA0
        struct { unsigned int m_bFlight:1, m_bAutoRespawn:1,
                              m_bUseSoundShouldPlay:1, m_bBounceSoundShouldPlay:1,
                              // Set for a pickup created at runtime (Create). It isn't saved, and a power pickup of this kind counts
                              // towards the s_xLimitedPickups limit.
                              m_bCreatedInGame:1, m_uPickupObjectSpareFlags:27; };
    };
    SIMP_PICKUPS m_eType;   // 0xA4
    int m_iValue;   // 0xA8
    unsigned int m_uSoundUseHash;   // 0xAC
    Asura_Vector_3 m_xSoundUsePosition;   // 0xB0
    unsigned int m_uSoundBounceHash;   // 0xBC
    Asura_Vector_3 m_xPos;   // 0xC0
    Asura_Matrix_3x3 m_xOri;   // 0xCC
    static Asura_Hashed_List<Simp_ServerEntity_PickupObject> s_xList;
    virtual Asura_Vector_3 *GetPosition() const { return (Asura_Vector_3 *)&m_xPos; }
    void InstantRespawn();
    // Creates a pickup, and the position / orientation accessors and teleport.
    static Simp_ServerEntity_PickupObject *Create();
    virtual void SetPosition(const Asura_Vector_3 &xPosition) { m_xPos = xPosition; }
    virtual Asura_Matrix_3x3 *GetOrientation() const { return (Asura_Matrix_3x3 *)&m_xOri; }
    virtual void SetOrientation(const Asura_Matrix_3x3 &xOrientation) { m_xOri = xOrientation; }
    virtual void TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation, bool bInformClients);
    // Changes the type. A pickup created in game keeps s_xLimitedPickups up to date for the power types.
    void SetType(SIMP_PICKUPS eType);
    // A pickup created in game is not saved.
    virtual bool CanBeSavedToChunk() const { return !m_bCreatedInGame; }
    // True if the pickup is one of the two power types.
    static bool IsPowerPickup(SIMP_PICKUPS eType) { return eType == SIMP_PU_POWER_SMALL || eType == SIMP_PU_POWER_LARGE; }
    // Console variables: the range in which other food stops the food dialogue, and the power the two power
    // pickups give.
    static float s_fDialogueFoodPickupRange;
    static float s_fSmallPowerPickup;
    static float s_fLargePowerPickup;
    // The guids of the power pickups created in game, oldest first.
    static Asura_LinkList<unsigned int> s_xLimitedPickups;
    // Finds a live pickup by guid. Skips deleted entries and objects flagged for removal. 999 is no pickup.
    static Simp_ServerEntity_PickupObject *Find(unsigned int guid) {
        if (guid == 999) return 0;
        for (Asura_Hashed_Node<Simp_ServerEntity_PickupObject> *node =
                 s_xList.m_ppxHeadOfList[guid & (s_xList.m_uHashSize-1)];
             node; node = node->m_pxNext) {
            if (guid == node->m_pxObject->Guid &&
                !((node->m_pxObject->m_uClassificationAndFlags >> 15) & 1) && !node->m_bDeleted)
                return node->m_pxObject;
        }
        return 0;
    }
};
// Layout checks
#define SIMP_SERVER_PICKUP_OFFSET(type, member, offset) \
    typedef char type##_##member##_pickup_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_fPickupRadius, 104);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_xSpawnPoint, 108);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_xEndPoint, 120);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_fFlightHeight, 132);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_fFlightSpeed, 136);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_fFlight, 140);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_fFlightLength, 144);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_fRespawnDelay, 148);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_fRespawnTimer, 152);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_fInactiveDelay, 156);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_uPickupFlags, 160);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_eType, 164);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_iValue, 168);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_uSoundUseHash, 172);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_xSoundUsePosition, 176);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_uSoundBounceHash, 188);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_xPos, 192);
SIMP_SERVER_PICKUP_OFFSET(Simp_ServerEntity_PickupObject, m_xOri, 204);
#undef SIMP_SERVER_PICKUP_OFFSET

#endif
