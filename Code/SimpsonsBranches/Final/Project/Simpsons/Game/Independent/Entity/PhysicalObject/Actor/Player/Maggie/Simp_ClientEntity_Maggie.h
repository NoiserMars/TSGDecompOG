#ifndef SIMP_CLIENTENTITY_MAGGIE_H
#define SIMP_CLIENTENTITY_MAGGIE_H

// Client Maggie. Crawls with a stick-steered physics body; head turns with the look controls, first-person
// camera at her head marker.
#include "Simp_ClientEntity_Player.h"
#include "Asura_Vector_2.h"

class Asura_Message;

//-----------------------------------------------------------------------------
// Purpose: Client-side Maggie, as a player character.
//-----------------------------------------------------------------------------
class Simp_ClientEntity_Maggie : public Simp_ClientEntity_Player {
public:
    Simp_ClientEntity_Maggie();
    virtual void UseExternalControlObject(bool bExtControl);
    virtual ~Simp_ClientEntity_Maggie();
    static void Create(const Asura_Message *pxMsg);
    virtual void UpdateCamera();
    virtual bool GetHeadEuler(Asura_Euler_3 &xEuler) const;
    virtual void Update();
    virtual void Render();
    void UpdateMaggieDynamics();
    virtual void UpdateRenderingPosition();
    virtual void UpdateMotionAnims();
    virtual bool GetThoughtBubbleSourceScreenPosition(Asura_Vector_2 &xOutPosition, float &fDistanceFromCamera);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void UpdateCommandData();
    virtual const Asura_Vector_3 *GetRenderPosition() const;
    virtual const Asura_Matrix_3x3 *GetRenderOrientation() const;
    virtual void MakeCommandMessageForServer();
    virtual void UpdateJumpRequest(const Simp_Player_ControlData *pxControlData);
    virtual bool CanSwitch() const;
    virtual bool CanCurrentlyUseMoves() const;
    virtual float GetHeight() const { return 0.5f; }
    virtual bool IsMeleeing() const { return false; }
    virtual void UpdateShadowPFX() {}
    virtual void AddActivePlayerCommands(unsigned int uPlayerGuid) {}
    virtual void RemoveActivePlayerCommands() {}

    static Asura_Hashed_List<Simp_ClientEntity_Maggie> s_xList;

    float m_fHeadTwist;                             // 0x2CC
    float m_fHeadPitch;                             // 0x2D0
    bool m_bDoneAnimSetup;                          // 0x2D4
    Asura_Vector_2 m_xMaggieControlDirection;       // 0x2D8
    Asura_Euler_3 m_xLastEuler;                     // 0x2E0
    Asura_Vector_3 m_xRestoreSpeed;                 // 0x2EC
    unsigned int m_uXRestoreStamp;                  // 0x2F8
    unsigned int m_uZRestoreStamp;                  // 0x2FC
};
typedef char SimpClientEntityMaggieHeadTwist[(unsigned)&((Simp_ClientEntity_Maggie *)0)->m_fHeadTwist == 716 ? 1 : -1];
typedef char SimpClientEntityMaggieSize[sizeof(Simp_ClientEntity_Maggie) == 1060 ? 1 : -1];

#endif
