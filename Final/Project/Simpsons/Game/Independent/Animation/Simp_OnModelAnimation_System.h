#ifndef SIMP_ONMODELANIMATION_SYSTEM_H
#define SIMP_ONMODELANIMATION_SYSTEM_H

class Asura_Animation;
class Asura_Euler_3;
class Simp_ClientEntity_Actor;

// Character on-model animations: animated parts linked to a character's model (face anims, eyelashes, eyelids,
// hair, the Maggie Marge carries). Setup, head anims turned to face each camera, forced eye attachment swaps.
class Simp_OnModelAnimation_System {
public:
    static bool InitOnModelAnim(Asura_Animation *pxAnimation, unsigned int uAnimHash, unsigned int uFlags,
                                unsigned int uParentGuid, Asura_Animation **ppxPosableAnimation);
    static void UpdateOnModelAnim(Asura_Animation *pxAnimation, unsigned int uHeadAnimHash,
                                  Asura_Animation *pxCameraAnimation, int iHairAttachID,
                                  const Simp_ClientEntity_Actor *pxActor);
    static void SafeguardPFX(Asura_Animation *pxAnimation);
    static bool AttachEyelids(Asura_Animation *pxAnimation, unsigned int uLeftEyeHashID, unsigned int uRightEyeHashID,
                              unsigned int uLeftEyeAttachID, unsigned int uRightEyeAttachID);
    static void CloseEyes(Asura_Animation *pxAnimation);
    static void OpenEyes(Asura_Animation *pxAnimation);
    static bool UpdateForcedEyeAttachments(Asura_Animation *pxAnimation, unsigned int &uCurrentLeftEyeAttachID,
                                           unsigned int &uCurrentRightEyeAttachID, bool bHasEyelids, bool bEyesClosed,
                                           unsigned int uFlags, unsigned int uBlueprintHashID);
    static bool InitLisaOnModelAnim(Asura_Animation *pxAnimation, unsigned int uParentGuid,
                                    Asura_Animation **ppxCameraAnimation);
    // Creates the animation for the Maggie Marge carries. 0 if there isn't one.
    static Asura_Animation *MargeAttachMaggie(Asura_Animation *pxAnimation);
    static void AttachMaggieHair(Asura_Animation *pxAnimation);
    static void SetOnModelAnimPositionWithHair(const Asura_Euler_3 &xCameraEulerInActorSpace,
                                               Asura_Animation *pxAnimation, int iHairAttachID);
    static void CalculateHairProportions(const Asura_Euler_3 &xCameraEulerInActorSpace, float &fAnimPos,
                                         float &fBlendFront, float &fBlendSide, float &fBlendUp, float &fBlendDown,
                                         float &fBlendLeft, float &fBlendRight);
    static void AttachEyelashes(Asura_Animation *pxAnimation, unsigned int uEyelashHashID, unsigned int uAttachID);
};

#endif
