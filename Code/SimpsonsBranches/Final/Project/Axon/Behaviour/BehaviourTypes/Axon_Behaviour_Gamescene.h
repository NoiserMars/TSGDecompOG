#ifndef AXON_BEHAVIOUR_GAMESCENE_H
#define AXON_BEHAVIOUR_GAMESCENE_H
#include "Axon_Behaviour.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"

class Axon_Brain;
class Asura_Message;
class Asura_Chunk_Stream;
class Asura_ServerEntity_PhysicalObject;
class Asura_ServerEntity_Node;
class Asura_Gamescene_Node_Base;
class Asura_ServerNode_GamesceneNode;
class Asura_ServerNode_GamesceneSpline;
class Axon_Gamescene_AnimTemplate;
class Axon_Gamescene_AnimSequenceData;
class Asura_Quat;
class Asura_Euler_3;

//-----------------------------------------------------------------------------
// Purpose: Moves an actor through a gamescene: attracted to a node, waiting at it, travelling its links (with
//          transitions between links), recovering a valid position, playing the nodes' anim sequences, using
//          cover. The game supplies how the owner is moved, turned and sensed.
//-----------------------------------------------------------------------------
class Axon_Behaviour_Gamescene : public Axon_Behaviour {
public:
    friend class Axon_Project_Brain;
    enum AXON_GAMESCENE_STATE {
        AXON_GAMESCENE_STATE_UNSET,
        AXON_GAMESCENE_STATE_ATTRACTED_TO_NODE,
        AXON_GAMESCENE_STATE_AT_NODE,
        AXON_GAMESCENE_STATE_ON_LINK,
        AXON_GAMESCENE_STATE_LINK_TO_LINK_TRANSITION,
        AXON_GAMESCENE_STATE_RECOVER_POSITION,
        AXON_GAMESCENE_STATE_FINISHED,
        NUM_AXON_GAMESCENE_STATE
    };
    enum AXON_ORIENTATION_MODES {
        AXON_ORIENTATION_MODE_NONE_SPECIFIED,
        AXON_ORIENTATION_MODE_USE_ORIENT_Y,
        AXON_ORIENTATION_MODE_USE_FULL_ORIENTATION,
        AXON_ORIENTATION_MODE_USE_ANIM_TEMPLATE,
        AXON_ORIENTATION_MODE_USE_MANUAL_OVERRIDE,
        AXON_ORIENTATION_MODE_IGNORE
    };
    enum AXON_ANIM_SEQUENCE_STATE {
        AXON_ANIM_SEQUENCE_STATE_NONE,
        AXON_ANIM_SEQUENCE_STATE_ONLINE_PAUSE,
        AXON_ANIM_SEQUENCE_STATE_PLAYING,
        AXON_ANIM_SEQUENCE_STATE_PLAYING_RIGID_LINK,
        AXON_ANIM_SEQUENCE_STATE_FINISHED,
        AXON_ANIM_SEQUENCE_STATE_FINISHED_RIGID_LINK,
        NUM_AXON_ANIM_SEQUENCE_STATES
    };
    enum AXON_COVER_STATE {
        AXON_COVER_STATE_NONE,
        AXON_COVER_STATE_OUT,
        AXON_COVER_STATE_REST,
        AXON_COVER_STATE_IN,
        AXON_COVER_STATE_HIDE,
        NUM_AXON_COVER_STATES
    };
    enum AXON_COVER_EMERGE_TYPE {
        AXON_COVER_EMERGE_LEFT,
        AXON_COVER_EMERGE_RIGHT,
        AXON_COVER_EMERGE_UP,
        AXON_COVER_EMERGE_TYPES
    };
    enum AXON_COVER_ANIMATION {
        AXON_COVER_ANIM_NORMAL,
        AXON_COVER_ANIM_LEFT_OUT,
        AXON_COVER_ANIM_RIGHT_OUT,
        AXON_COVER_ANIM_UP_OUT,
        AXON_COVER_ANIM_LEFT_IN,
        AXON_COVER_ANIM_RIGHT_IN,
        AXON_COVER_ANIM_UP_IN
    };
    // Get-to target: nothing, a node, or a node by way of a link.
    class GetToBehaviourParams {
    public:
        enum Contents { NONE, NODE_ONLY, NODE_AND_LINK };
        Contents m_eContents;                                   // 0x00
        Asura_ServerNode_GamesceneNode *m_pxNode;               // 0x04
        Asura_ServerNode_GamesceneSpline *m_pxLink;             // 0x08
        float m_fSpeed;                                         // 0x0C
    };

    Axon_Behaviour_Gamescene(Axon_Brain *pxBrain);
    virtual ~Axon_Behaviour_Gamescene();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
protected:
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Unpause();
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice) {}

    virtual void SetOwnerPhysicsForGamescene();
    virtual void ResetOwnerPhysicsAfterGamescene();
    virtual bool CanUpdateMovement() const { return true; }
    virtual Axon_Behaviour *CreateGetToBehaviour(const GetToBehaviourParams &xParams) { return 0; }
    virtual void DestroyGetToBehaviour(Axon_Behaviour *pxBehaviour) = 0;
    virtual bool HasBeenAlerted() const { return false; }
    virtual bool HasSpottedEnemy() const { return false; }
    virtual bool HasSpottedAlly() const { return false; }
    virtual bool HasSpottedSpecificGuid(unsigned int uGuid) const { return false; }
    virtual bool ShouldFlee() const { return false; }
    virtual bool ShouldKeepWithinRange() const { return false; }
    virtual float GetKeepWithinRangeLinkMovementMultiplier() const { return 1.0f; }
    virtual bool ShouldReEnterCover() const { return false; }
    virtual void GetOwnerPosition(Asura_Vector_3 &xPosition) const;
    virtual bool SetOwnerPosition(const Asura_Vector_3 &xPosition, bool bShouldTestForCollisions);
    virtual void GetOwnerOrientation(Asura_Matrix_3x3 &xOrientation) const;
    virtual void SetOwnerOrientation(const Asura_Matrix_3x3 &xOrientation, const unsigned int uFlags);
    virtual void CalculateDesiredOrientation() {}
    virtual void GetOwnerAnimationVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void SetCrouched(bool bCrouched) = 0;
    virtual void SetCoverAnimState(AXON_COVER_ANIMATION eAnimation) = 0;
    virtual void MakeFootStepSoundForAI() = 0;
    virtual bool GetEnemyPosition(Asura_Vector_3 &xPosition) const = 0;
    virtual float GetDistanceToActor(const unsigned int uGuid);
    virtual void DisableNPCCollisions(const bool bDisable) = 0;
    virtual void ResetNPCCollisionsAfterGamescene() = 0;
    virtual void UpdateExitConditions();
    virtual void UpdateSpecialActions();
    virtual void TeleportToNode(Asura_ServerNode_GamesceneNode *pxNode);
    virtual bool CalculateCustomLinkMovement(const Asura_ServerNode_GamesceneSpline *pxLink, float fTime,
                                             Asura_Vector_3 &xMovement)
    {
        return false;
    }

    void UpdateState_AttractedToNode();
    void UpdateState_AtNode();
    void UpdateState_OnLink();
    void EnterState_AttractedToNode(Asura_ServerNode_GamesceneNode *pxNode, Asura_ServerNode_GamesceneSpline *pxLink,
                                    float fSpeed);
    void EnterState_AtNode(Asura_ServerNode_GamesceneNode *pxNode);
    void ExitCurrentState();
    void ExitState_AttractedToNode();
    Asura_ServerNode_GamesceneSpline *ChooseLink();
    void UpdatePauseStatus();
    bool IsStopped() const;
    void HandleNavWidgetEntry(Asura_ServerEntity_Node *pxNavWidget);
    void UpdateMovement();
    void UpdateLinkMovement(float &fProportionOfMovementRemaining);
    void UpdateTransitionMovement(float &fProportionOfMovementRemaining);
    bool TeleportToValidDynamicsPosition();
    void UpdateAnimState_Playing();
    void InformActorOfSequenceStart() const;
    void InformActorOfSequenceEnd();
    void UpdateCover(const Asura_Vector_3 &xRootPosition);
    bool StopUsingCover();
    void ChooseNewCoverEmerge();
    void EnterCoverState(AXON_COVER_STATE eState);
    static bool FollowGroundTest(const Asura_Vector_3 &xOwnerPos, float &fDistanceToIntersection, const Axon_Brain *pxBrain);
    inline void UnlockCurrentNode();
    inline void UnlockPendingNode();
    inline void LockPendingNode(Asura_ServerNode_GamesceneNode *pxNode);
    inline void LockCurrentNode(Asura_ServerNode_GamesceneNode *pxNode);
    inline void EnterState_Finished();
    inline void EnterState_RecoverPosition();
    inline void UpdateState_LinkToLinkTransition();
    inline void UpdateState_RecoverPosition();
    inline void EnterState_OnLink(Asura_ServerNode_GamesceneSpline *pxLink);
    inline void EnterState_LinkToLinkTransition(Asura_ServerNode_GamesceneSpline *pxOldLink,
                                                Asura_ServerNode_GamesceneSpline *pxNewLink);
    inline void ExitState_AtNode();
    inline void ExitState_OnLink();
    inline void ExitState_LinkToLinkTransition();
    inline void ExitState_RecoverPosition();
    inline void LinkChosen(Asura_ServerNode_GamesceneSpline *pxLink);
    inline bool IsLinkAcceptable(const Asura_ServerNode_GamesceneSpline *pxLink) const;
    inline bool NeedToExitNode(Asura_ServerNode_GamesceneSpline *&pxLink);
    inline bool NeedToExitLink(Asura_ServerNode_GamesceneSpline *&pxNewLink);
    inline bool NoLinksAvailable();
    inline void HandleFollowGround();
    float GetLinkMovementMultiplier();
    inline void UpdateRecoveryMovement(float &fProportionOfMovementRemaining);
    inline void UpdateFootStepSoundsForAI();
    void UpdateOrientation(const Asura_Vector_3 &xDirection);
    inline void SetLookOrientation(const Asura_Matrix_3x3 &xOrientation);
    inline void SetFullOrientation(const Asura_Quat &xQuat);
    inline void SetFullOrientation(const Asura_Euler_3 &xEuler);
    inline void SetAnimTemplateOrientation(const Asura_Matrix_3x3 &xOrientation);
    inline void UpdateAnimSequences();
    inline void EnterAnimState_None();
    inline void EnterAnimState_OnlinePause(Axon_Gamescene_AnimTemplate *pxTemplate);
    inline void EnterAnimState_Playing(Axon_Gamescene_AnimTemplate *pxTemplate);
    inline void EnterAnimState_Finished();
    inline void SendAnimationSequenceData(const Axon_Gamescene_AnimSequenceData &xSequenceData) const;
    inline bool ShouldGotoHide();

    Axon_Brain *m_pxBrain;                                      // 0x18
    Asura_ServerEntity_PhysicalObject *m_pxOwnerPhyObj;         // 0x1C
    AXON_GAMESCENE_STATE m_eGamesceneState;                     // 0x20
    float m_fUpdateTimeSlice;                                   // 0x24
    Asura_ServerEntity_Node *m_pxCurrentNavWidget;              // 0x28
    Asura_Gamescene_Node_Base *m_pxCurrentGamesceneBaseData;    // 0x2C
    union {
        unsigned int m_uGamesceneBehaviourFlags;                // 0x30
        struct {
            unsigned int m_bExitConditionsSatisfied : 1;
            unsigned int m_bNodeDeparturePending : 1;
            unsigned int m_bIsStopped : 1;
            unsigned int m_bLeaveNodeDueToMessage : 1;
            unsigned int m_bFollowGround : 1;
            unsigned int m_bAlreadyGotGroundHeightForThisNode : 1;
            unsigned int m_bPausedOnLink : 1;
            unsigned int m_bPerformedSpecialAction : 1;
            unsigned int m_bNeedToEnterGamesceneRecovery : 1;
            unsigned int m_bIsInConvoy : 1;
            unsigned int m_bIsReadyForFreeAI : 1;
            unsigned int m_bAlwaysStopAtNodes : 1;
            unsigned int m_bUpdated : 1;
            unsigned int SpareBits_Gamescene : 19;
        };
    };
    float m_fTimer;                                             // 0x34
    float m_fProportionAlongTransitionLink;                     // 0x38
    float m_fTimeOnLink;                                        // 0x3C
    float m_fDistanceAlongLink;                                 // 0x40
    float m_fTimeOnThisNavWidget;                               // 0x44
    float m_fTransitionSectionLength;                           // 0x48
    float m_fLastYPosition;                                     // 0x4C
    Asura_Vector_3 m_axTransitionPoints[4];                     // 0x50
    Asura_Vector_3 m_xOldPosition;                              // 0x80
    unsigned int m_uLinkToTake;                                 // 0x8C
    unsigned int m_uCurrentLockedNode;                          // 0x90
    unsigned int m_uPendingLockedNode;                          // 0x94
    unsigned int m_uMyShareEndLinkGuid;                         // 0x98
    unsigned int m_uCurrentPathfindTarget;                      // 0x9C
    AXON_ANIM_SEQUENCE_STATE m_eAnimSequenceState;              // 0xA0
    Axon_Gamescene_AnimTemplate *m_pxCurrentAnimationTemplate;  // 0xA4
    float m_fAnimSequenceStartTime;                             // 0xA8
    unsigned int m_uSpecificDeathAnimation;                     // 0xAC
    AXON_COVER_STATE m_eCoverState;                             // 0xB0
    AXON_COVER_EMERGE_TYPE m_eEmergeType;                       // 0xB4
    float m_fCoverEmergeInterpolator;                           // 0xB8
    float m_fCoverStateTimer;                                   // 0xBC
    float m_fFootStepSoundForAITimer;                           // 0xC0
    unsigned int m_eRecoveryState;                              // 0xC4
    Asura_Vector_3 m_xRecoveryPosition;                         // 0xC8
    AXON_ORIENTATION_MODES m_eOrientationMode;                  // 0xD4
    Asura_Matrix_3x3 m_xDesiredOrientation;                     // 0xD8
};
typedef char AxonBehaviourGamesceneSize[sizeof(Axon_Behaviour_Gamescene) == 0xfc ? 1 : -1];

#endif
