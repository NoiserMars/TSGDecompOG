#ifndef SIMP_SERVERENTITY_INTERACTIVE_H
#define SIMP_SERVERENTITY_INTERACTIVE_H
// Server-side interactive object (a usable object the player operates, with its own animations, sounds and use
// area), plus the client update message it sends.
#include "Axon_PickupViews.h"
#include "Simp_ServerEntity_UsableObject.h"

// Usable object the player operates. Player anims + its own, use area and angle check, use/done sounds. Every
// interactive kept in s_xList.
class Simp_ServerEntity_Interactive : public Simp_ServerEntity_UsableObject {
public:
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    static Simp_ServerEntity_Interactive *Create();

    virtual void Use(Simp_ServerEntity_Actor *pxUser);
    virtual bool CanUse(const Simp_ServerEntity_Actor *pxUser, unsigned int *puSimpsonNeeded) const;
    virtual bool IsInUseArea(const Simp_ServerEntity_Actor *pxUser) const;
    Simp_ServerEntity_Interactive(unsigned int uGuid);
    virtual ~Simp_ServerEntity_Interactive();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void OnTrigger();
    virtual void OnFinished();                                                                 // called when the interaction has finished
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeClientUpdateMessage();
    // Looks up an interactive object by its guid.
    static Simp_ServerEntity_Interactive *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    unsigned int GetUser() const { return m_uUser; }
    static Asura_Hashed_List<Simp_ServerEntity_Interactive> s_xList;

    unsigned int m_uSimpsons;                       // 0x68 which Simpsons may use it
    unsigned int m_auPlayerAnimHashes[5];           // 0x6C
    unsigned int m_auObjectAnimHashes[5];           // 0x80
    unsigned int m_uResetAnimHash;                  // 0x94
    unsigned int m_uUser;                           // 0x98 the guid of the current user (999: none)
    union {
        unsigned int m_uInteractiveFlags;           // 0x9C
        struct {
            unsigned int m_bDontMoveUser : 1;
            unsigned int m_bUseSoundShouldPlay : 1;
            unsigned int m_bDoneSoundShouldPlay : 1;
            unsigned int m_bOnlyIfUserOnGround : 1;
            unsigned int m_bSkipApproachTest : 1;
            unsigned int m_uInteractiveUnusedFlags : 27;
        };
    };
    Asura_Vector_3 m_xOriginOffset;                 // 0xA0
    float m_fOriginAngle;                           // 0xAC
    float m_fUseRadius;                             // 0xB0
    float m_fUseAngleTolerance;                     // 0xB4
    unsigned int m_uSoundUseHash;                   // 0xB8 the sound event played on use
    unsigned int m_uSoundDoneHash;                  // 0xBC the sound event played when done
};
// Layout checks
#define SIMP_SERVER_INTERACTIVE_OFFSET(member, offset) \
    typedef char SimpServerInteractive_##member##_offset[(unsigned)&((Simp_ServerEntity_Interactive *)0)->member == offset ? 1 : -1]
SIMP_SERVER_INTERACTIVE_OFFSET(m_uSimpsons, 104);
SIMP_SERVER_INTERACTIVE_OFFSET(m_auObjectAnimHashes, 128);
SIMP_SERVER_INTERACTIVE_OFFSET(m_uUser, 152);
SIMP_SERVER_INTERACTIVE_OFFSET(m_uInteractiveFlags, 156);
SIMP_SERVER_INTERACTIVE_OFFSET(m_xOriginOffset, 160);
SIMP_SERVER_INTERACTIVE_OFFSET(m_fUseRadius, 176);
SIMP_SERVER_INTERACTIVE_OFFSET(m_uSoundDoneHash, 188);
#undef SIMP_SERVER_INTERACTIVE_OFFSET

// Client update for the interactive object: the usable object's update plus the sounds, player animations and
// origin.
class Simp_MsgData_Interactive_ClientUpdate : public Simp_MsgData_UsableObject_ClientUpdate {
public:
    void FillInteractive(const Simp_ServerEntity_Interactive *pxInteractive);
    unsigned int m_uSoundUseHash;                       // 0x54
    unsigned int m_uSoundDoneHash;                      // 0x58
    unsigned int m_auPlayerAnimHashes[5];               // 0x5C
    Asura_Vector_3 m_xOriginPos;                        // 0x70
    float m_fOriginHeading;                             // 0x7C
};
typedef char SimpMsgDataInteractiveSize[sizeof(Simp_MsgData_Interactive_ClientUpdate) == 128 ? 1 : -1];
typedef char SimpMsgDataInteractiveOrigin[(unsigned)&((Simp_MsgData_Interactive_ClientUpdate *)0)->m_xOriginPos == 112 ? 1 : -1];

#endif
