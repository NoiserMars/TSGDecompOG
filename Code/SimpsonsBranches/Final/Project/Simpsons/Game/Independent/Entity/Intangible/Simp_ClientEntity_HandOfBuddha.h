#ifndef SIMP_CLIENTENTITY_HANDOFBUDDHA_H
#define SIMP_CLIENTENTITY_HANDOFBUDDHA_H

#include "Asura_Entity_Renderable.h"
class Asura_Message;
class Asura_Vector_3;
class Asura_Animation;
template <class T> class Asura_Hashed_List;
class Simp_Player;
class Simp_ClientEntity_CameraVolume;
class Asura_AnimationController_Group;
class Asura_AnimationController_Animation;
class Asura_AnimationBlend;

// Lisa's Hand of Buddha, client side. Cursor-driven hand: picks up/drops objects, smashes, shoots
// lightning. Own movement and action anims, plus bracelet, down-light and cursor effects.
class Simp_ClientEntity_HandOfBuddha : public Asura_Entity_Renderable {
public:
    Simp_ClientEntity_HandOfBuddha(unsigned int);
    static void AddConsoleCommands();
    static void Create(const Asura_Message *pxMsg);
    virtual ~Simp_ClientEntity_HandOfBuddha();
    virtual Asura_Vector_3 *GetCurrentPosition() const;
    virtual void Render();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
    void ExitHandOfBuddha();
    void PickupObject();
    void DropObject();
    void SetObjectToPickupGuid(unsigned int uGuid);
    void Activate();
    void UpdateSoundCentre();
    void UpdatePosition(const Asura_Vector_3 &xHandPos);
    void UpdateInput(float fGameTimeSlice, Asura_Animation *pxHandAnim);
    void UpdateFlick();
    void UpdateLightning();
    inline void UnhighlightObject();
    inline bool CanPlayAnim(unsigned int uAnimHash);
    inline bool IsNextAnimIdle();
    inline bool IsNextAnimLooped();
    void PlayActionAnim(Asura_Animation *pxHandAnim, unsigned int uAnimHash, bool bLooped);

    // Tuning values, exposed as console variables.
    static float s_fScreenScrollRate;
    static float s_fFlickRange;
    static float s_fFlickDamage;
    static float s_fLightningRange;
    static float s_fLightningDamage;
    static float s_fMovementAnimBlendSpeed;
    static float s_fRotationAcceleration;
    static float s_fActivationDelay;                                // delay after activation before the hand responds
    static bool s_bRenderTargetSquare;
    static Asura_Hashed_List<Simp_ClientEntity_HandOfBuddha> s_xList;

    unsigned int m_uLOSIgnoreGuid;                                  // 0x58 999 by default
    Asura_Vector_2 m_xHandScreenPosition;                           // 0x5C
    Asura_Vector_3 m_xHandDirection;                                // 0x64
    Asura_Vector_3 m_xCursorPosition;                               // 0x70
    float m_fHandMovementScale;                                     // 0x7C
    float m_fMovementAnimBlendWeight;                               // 0x80
    float m_fRotationSpeed;                                         // 0x84
    float m_fActivationTime;                                        // 0x88 when the hand was activated
    Simp_Player *m_pxOwnerPlayer;                                   // 0x8C
    Simp_ClientEntity_CameraVolume *m_pxCamVolume;                  // 0x90
    unsigned int m_uCursorColour;                                   // 0x94 0xffff0000 by default
    unsigned int m_uObjectHoldingGuid;                              // 0x98 held object, 999 for none
    Asura_AnimationController_Group *m_pxMovementAnimGroup;         // 0x9C
    Asura_AnimationController_Group *m_pxActionAnimGroup;           // 0xA0
    Asura_AnimationController_Animation *m_pxCurrentAnimController;                // 0xA4
    Asura_AnimationController_Animation *m_pxMovementForwardBackAnimController;    // 0xA8
    Asura_AnimationController_Animation *m_pxMovementLeftRightAnimController;      // 0xAC
    Asura_AnimationBlend *m_pxCurrentAnimBlend;                     // 0xB0
    Asura_AnimationBlend *m_pxMovementForwardBackAnimBlend;         // 0xB4
    Asura_AnimationBlend *m_pxMovementLeftRightAnimBlend;           // 0xB8
    unsigned int m_uNextAnimToPlayHash;                             // 0xBC
    unsigned int m_uLastAnimToPlayHash;                             // 0xC0
    unsigned int m_uObjectToPickupGuid;                             // 0xC4
    unsigned int m_uHighlightedObjectGuid;                                // 0xC8
    int m_iHOBBraceletPFXID;                                        // 0xCC
    int m_iHOBDownLightPFXID;                                       // 0xD0
    int m_iHOBCursorPFXID;                                          // 0xD4
    union {
        unsigned int m_uBuddhaFlags;                                // 0xD8
        struct {
            unsigned int m_bActive : 1;
            unsigned int m_bObjectDropEnabled : 1;
            unsigned int m_bFlicked : 1;
            unsigned int m_bLightningShot : 1;
            unsigned int m_bAnimsSetup : 1;
            unsigned int m_bPickingUpOrDropping : 1;
            unsigned int m_bCameraRotationEnabled : 1;
            unsigned int m_bActivationPending : 1;                 // activation pending
            unsigned int m_bRequestObjectDrop : 1;
            unsigned int m_bRequestObjectPickup : 1;
            unsigned int m_bRequestExit : 1;
            unsigned int m_bObjectPickupEnabled : 1;
            unsigned int m_bActivationSoundPending : 1;                // activation sound still to play
        };
    };
};
// Layout checks
#define SIMP_CLIENT_HOB_OFFSET(member, offset) \
    typedef char SimpClientHoB_##member##_offset[(unsigned)&((Simp_ClientEntity_HandOfBuddha *)0)->member == offset ? 1 : -1]
SIMP_CLIENT_HOB_OFFSET(m_uLOSIgnoreGuid, 88);
SIMP_CLIENT_HOB_OFFSET(m_xHandDirection, 100);
SIMP_CLIENT_HOB_OFFSET(m_fHandMovementScale, 124);
SIMP_CLIENT_HOB_OFFSET(m_fActivationTime, 136);
SIMP_CLIENT_HOB_OFFSET(m_uObjectHoldingGuid, 152);
SIMP_CLIENT_HOB_OFFSET(m_uNextAnimToPlayHash, 188);
SIMP_CLIENT_HOB_OFFSET(m_uLastAnimToPlayHash, 192);
SIMP_CLIENT_HOB_OFFSET(m_uObjectToPickupGuid, 196);
SIMP_CLIENT_HOB_OFFSET(m_iHOBBraceletPFXID, 204);
SIMP_CLIENT_HOB_OFFSET(m_uBuddhaFlags, 216);
#undef SIMP_CLIENT_HOB_OFFSET

#endif
