#ifndef SIMP_HANDOFBUDDHA_MESSAGE_H
#define SIMP_HANDOFBUDDHA_MESSAGE_H

// Hand of Buddha network messages, one each way.
#include "Asura_Vector_3.h"
class Simp_ServerEntity_HandOfBuddha;
class Simp_ClientEntity_HandOfBuddha;

// Server -> client Hand of Buddha update: hand shown, its anim, object to pick up, hand movement scale, and
// drop / pick-up flags for the client.
class Simp_HandOfBuddha_ServerToClient_Message {
public:
    void FillIn_Buddha(Simp_ServerEntity_HandOfBuddha *pxHoB);
    void Extract_Buddha(Simp_ClientEntity_HandOfBuddha *pxHoB, float) const;

    unsigned int m_uDisplayHandGuid;                            // 0x00
    unsigned int m_uCurrentAnim;                                // 0x04
    unsigned int m_uObjectToPickupGuid;                         // 0x08
    float m_fHandMovementScale;                                 // 0x0C
    union {
        unsigned int m_uBuddhaMessageFlags;                     // 0x10
        struct {
            unsigned int m_bDeactivating : 1;
            unsigned int m_bCameraRotationEnabled : 1;
            unsigned int m_bDropObject : 1;
            unsigned int m_bPickupObject : 1;
        };
    };
};
typedef char SimpHoBServerToClientSize[sizeof(Simp_HandOfBuddha_ServerToClient_Message) == 0x14 ? 1 : -1];

// Client input for the Hand of Buddha. Last finished animation, hand direction, camera target, rotation, and the
// drop, pick-up and exit requests.
class Simp_HandOfBuddha_ClientToServer_Message {
public:
    void FillIn_Buddha(const Simp_ClientEntity_HandOfBuddha *pxHoB);
    void Extract_Buddha(Simp_ServerEntity_HandOfBuddha *pxHoB, float) const;

    unsigned int m_uLastAnimToFinish;                           // 0x00
    Asura_Vector_3 m_xHandDirection;                            // 0x04
    Asura_Vector_3 m_xCamTargetPosition;                        // 0x10
    float m_fYRotation;                                         // 0x1C
    union {
        unsigned int m_uBuddhaMessageFlags;                     // 0x20
        struct {
            unsigned int m_bActive : 1;
            unsigned int m_bCheckObjectDrop : 1;
            unsigned int m_bCheckObjectPickup : 1;
            unsigned int m_bRequestExit : 1;
        };
    };
};
typedef char SimpHoBClientToServerSize[sizeof(Simp_HandOfBuddha_ClientToServer_Message) == 0x24 ? 1 : -1];

#endif
