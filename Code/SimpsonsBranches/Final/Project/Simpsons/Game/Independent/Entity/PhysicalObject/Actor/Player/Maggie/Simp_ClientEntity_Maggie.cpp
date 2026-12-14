// Client Maggie (crawls). Movement stick turns and drives a physics body directly; body kept upright at the end of
// every update. Look controls turn her head; player camera sits at the head marker of her first-person skin. No
// switching, melee or moves; touching a usable object asks the server to trigger it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_Maggie.h"
#include "Simp_Player.h"
#include "Simp_Moves.h"
#include "Simp_GameCamera.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_Camera.h"
#include "Asura_Viewport.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Trig.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Physics_Object.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Hash.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// One per engine file; makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Maggie list uses a specialised ctor/dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ClientEntity_Maggie>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Maggie> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Maggie>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every client Maggie.
Asura_Hashed_List<Simp_ClientEntity_Maggie> Simp_ClientEntity_Maggie::s_xList;

Simp_ClientEntity_Maggie::Simp_ClientEntity_Maggie()
    : m_fHeadTwist(0.0f), m_fHeadPitch(0.0f), m_bDoneAnimSetup(false),
      m_xMaggieControlDirection(Asura_Maths::ZeroVector2), m_xLastEuler(0.0f, 0.0f, 0.0f),
      m_xRestoreSpeed(0.0f, 0.0f, 0.0f), m_uXRestoreStamp(0), m_uZRestoreStamp(0)
{
    SetSkin(0x7bd141d9);   // maggie_FP
    Classification = SIMP_ENTITYCLASS_MAGGIE;
    m_pxMovementSystem = new Simp_Movement_System(this);
    SetupDefaultMoves();
    s_xList.AddToList(this);
}

// Under external control Maggie's body is the player's usual one. Otherwise it's a sphere moved as a vehicle,
// constrained to stay upright, with no friction.
void Simp_ClientEntity_Maggie::UseExternalControlObject(bool bExtControl)
{
    SetBBType(SIMP_BB_TYPE(4));
    if (!bExtControl) {
        Simp_ClientEntity_Player::UseExternalControlObject(bExtControl);
        m_pxDynamicObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_OBB);
        m_pxDynamicObject->SetActorMoveAsVehicle(true);
        SetPhysicsObjectAxisConstraint(3);
        m_pxDynamicObject->SetFriction(0.0f);
    } else {
        Simp_ClientEntity_Player::UseExternalControlObject(bExtControl);
    }
}

Simp_ClientEntity_Maggie::~Simp_ClientEntity_Maggie()
{
    s_xList.RemoveFromList(this);
}

void Simp_ClientEntity_Maggie::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientEntity_Maggie)->InitialiseFromUpdateMsg(pxMsg);
}

// The player camera, then (for an owned Maggie) the camera at her head marker, raised a little and tilted down.
void Simp_ClientEntity_Maggie::UpdateCamera()
{
    Simp_ClientEntity_Player::UpdateCamera();
    if (m_uOwnerGUID == ASURA_GUID_UNREGISTERED)
        return;
    Asura_Animation *pxMarkerAnimation;
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (!pxAnimation)
        return;
    pxAnimation->Update(*GetCurrentPosition(), *GetCurrentOrientation(), -1.0f, 0x3000000);

    Asura_Vector_3 xPos;
    Asura_Matrix_3x3 xOri;
    pxMarkerAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxMarkerAnimation->GetMarkerLocationFromHash(Asura_GetHashID("maggie_fp_cam"), &xPos, &xOri, true,
                                                                   -1)) {
        if (m_pxGameCamera)
            Asura_Camera::SetCameraIndex(m_pxGameCamera->GetCameraIndex());
        xPos.y += 0.05f;
        Asura_Camera::SetPosition(xPos);

        Asura_Euler_3 xHeadOri;
        xHeadOri.Zero();
        xHeadOri.x = -0.15f;
        Asura_Matrix_3x3 xHeadMatrix;
        xHeadOri.ToMatrix(xHeadMatrix);
        xOri = xOri * xHeadMatrix;
        Asura_Camera::SetOrientation(xOri);
    }
}

// The head turn: pitch, then twist.
bool Simp_ClientEntity_Maggie::GetHeadEuler(Asura_Euler_3 &xEuler) const
{
    xEuler.x = m_fHeadPitch;
    xEuler.y = m_fHeadTwist;
    return true;
}

void Simp_ClientEntity_Maggie::Update()
{
    if (m_bIsInDDRMode) {
        UpdateDDRCommandData();
        return;
    }
    UpdateCommandData();
    if (m_pxMovementSystem)
        m_pxMovementSystem->Update();
    UpdateMotionAnims();
    UpdateAnimFlagEvents();
    UpdateMaggieDynamics();
    MakeCommandMessageForServer();
    UpdateMetrics();
    UpdateThoughtBubble();
    UpdatePosing();
    if (m_bHasEyelids)
        UpdateEyelids();
    if (m_uDialogueAnimHash)
        UpdateDialogue();
}

// Renders only for her own camera when she has one.
void Simp_ClientEntity_Maggie::Render()
{
    if (!m_pxGameCamera) {
        Simp_ClientEntity_Player::Render();
    } else {
        Asura_Hierarchy_System::s_bJustRenderForCurCam = true;
        Asura_Camera::SetCameraIndex(m_pxGameCamera->GetCameraIndex());
        Simp_ClientEntity_Player::Render();
        Asura_Hierarchy_System::s_bJustRenderForCurCam = false;
    }
}

// Drives the body from the stick: stick dir relative to the head twist sets forward speed and turn. Body turned and
// kept upright, smoothed control dir follows; jump on the floor = small push down.
void Simp_ClientEntity_Maggie::UpdateMaggieDynamics()
{
    float fStickSpeed = m_xMovementStickDirection.Magnitude();
    float fStickAngle = 0.0f;
    if (fStickSpeed)
        fStickAngle = Asura_Maths::ArcTangent(m_xMovementStickDirection.x, m_xMovementStickDirection.y);
    fStickAngle += m_fHeadTwist;

    Asura_Vector_2 xControlDirection;
    xControlDirection.Zero();
    xControlDirection.x = Asura_Maths::Sine(fStickAngle);
    xControlDirection.y = Asura_Maths::Cosine(fStickAngle);
    xControlDirection.x *= fStickSpeed;
    xControlDirection.y *= fStickSpeed;

    Asura_Vector_3 xMaggieVelocity;
    xMaggieVelocity.Zero();
    xMaggieVelocity.z = 4.0f * xControlDirection.y;
    xMaggieVelocity = xMaggieVelocity * *m_pxDynamicObject->GetOrientation();
    m_pxDynamicObject->SetLinVelocity(xMaggieVelocity);

    {
        Asura_Euler_3 xOriEuler;
        xOriEuler.FromMatrix(*m_pxDynamicObject->GetOrientation());
        float fTurnSpeed = xControlDirection.x * Asura_Timers::GetGameTimeSlice();
        xOriEuler.y += 2.0f * fTurnSpeed;
        m_xLastEuler = xOriEuler;
        Asura_Matrix_3x3 xOri;
        xOriEuler.ToMatrix(xOri);
        m_pxDynamicObject->SetOrientation(xOri);
    }

    m_xMaggieControlDirection.x += (xControlDirection.x - m_xMaggieControlDirection.x) *
                                   Asura_Maths::Min(1.0f, 10.0f * Asura_Timers::GetGameTimeSlice());
    m_xMaggieControlDirection.y += (xControlDirection.y - m_xMaggieControlDirection.y) *
                                   Asura_Maths::Min(1.0f, 10.0f * Asura_Timers::GetGameTimeSlice());

    m_fOrientY = m_pxDynamicObject->GetOrientation()->Heading();

    if (m_pxDynamicObject->IsInContactWithFloor() && m_bJumpRequested)
        m_pxDynamicObject->ApplyImpulse(Asura_Vector_3(0.0f, -3.0f, 0.0f), true);
}

// Moves the rendered entity and the shape to the body.
void Simp_ClientEntity_Maggie::UpdateRenderingPosition()
{
    const Asura_Vector_3 *xPosition = m_pxDynamicObject->GetPosition();
    const Asura_Matrix_3x3 *xOrientation = m_pxDynamicObject->GetOrientation();
    Asura_Quat xQuat;
    xQuat.FromMatrix(*xOrientation);
    ProcessNewPositionAndOrientationData(*xPosition, xQuat, Asura_Timers::GetServerAbsoluteTime());
    m_xShapeInstance.SetNewPosAndOri(*xPosition, *xOrientation);
}

// Sets up the idle, walk and turn animations once. Then weights and paces walk and the two turns by the smoothed
// control direction, and plays the use animation while she has a use target.
void Simp_ClientEntity_Maggie::UpdateMotionAnims()
{
    if (m_xShapeInstance.m_pxAnimation) {
        if (!m_bDoneAnimSetup) {
            m_bDoneAnimSetup = true;
            PlayAnim(0xcc896d23, 0x410000, 0.0f, true, 16, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);   // maggie_idle
            PlayAnim(0xcc8fbf18, 0x410000, 0.0f, true, 16, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);   // maggie_walk
            PlayAnim(0xd07f366d, 0x410000, 0.0f, true, 16, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);   // maggie_idle_turn_left
            PlayAnim(0x3fbdf876, 0x410000, 0.0f, true, 16, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);   // maggie_idle_turn_right
        }

        Asura_AnimationController_Animation *pxController =
            m_xShapeInstance.m_pxAnimation->GetControllerAnimationFromHash(0xcc8fbf18);    // "maggie_walk"
        if (pxController) {
            if (pxController->GetBlendToPreviousController())
                pxController->GetBlendToPreviousController()->SetWeight(Asura_Maths::Abs(m_xMaggieControlDirection.y));
            pxController->SetReversed(m_xMaggieControlDirection.y < 0.0f);
            float fDuration = pxController->GetAnimation()->Duration;
            fDuration /= Asura_Maths::Max(1e-05f, Asura_Maths::Abs(m_xMaggieControlDirection.y));
            pxController->SetDuration(fDuration);
        }

        pxController = m_xShapeInstance.m_pxAnimation->GetControllerAnimationFromHash(0xd07f366d);    // "maggie_idle_turn_left"
        if (pxController) {
            if (pxController->GetBlendToPreviousController())
                pxController->GetBlendToPreviousController()->SetWeight(
                    Asura_Maths::Max(-m_xMaggieControlDirection.x, 0.0f));
            pxController->SetDuration(pxController->m_pxAnimation->Duration /
                                      Asura_Maths::Max(1e-05f, -m_xMaggieControlDirection.x));
        }

        pxController = m_xShapeInstance.m_pxAnimation->GetControllerAnimationFromHash(0x3fbdf876);    // "maggie_idle_turn_right"
        if (pxController) {
            if (pxController->GetBlendToPreviousController())
                pxController->GetBlendToPreviousController()->SetWeight(
                    Asura_Maths::Max(m_xMaggieControlDirection.x, 0.0f));
            pxController->SetDuration(pxController->m_pxAnimation->Duration /
                                      Asura_Maths::Max(1e-05f, m_xMaggieControlDirection.x));
        }
    }

    if (m_uUseTargetGuid != ASURA_GUID_UNREGISTERED)
        PlayAnim(0xfe573258, 0, 0.2f, true, 1, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);   // maggie_use
}

// Thought bubble sits mid-screen, a third of the way down, 3 units from the camera.
bool Simp_ClientEntity_Maggie::GetThoughtBubbleSourceScreenPosition(Asura_Vector_2 &xOutPosition,
                                                                    float &fDistanceFromCamera)
{
    xOutPosition.x = 0.5f * (float)Asura_Viewport::Width;
    xOutPosition.y = 0.3f * (float)Asura_Viewport::Height;
    fDistanceFromCamera = 3.0f;
    return true;
}

// Starting the use move asks the server to trigger the object she uses.
bool Simp_ClientEntity_Maggie::HandleMessage(const Asura_Message *pxMsg)
{
    if ((int)pxMsg->m_usMsgID == SIMP_MSGID_MOVE_START) {
        const Simp_Msg_Move_Usable_Start *pxMessage = (const Simp_Msg_Move_Usable_Start *)pxMsg->m_pData;
        if (pxMessage && pxMessage->m_uID == 0x916b6b1f) {    // "Simp_Move_Use"
            Asura_Message *pxTrigger = Asura_Network::CreateMessage(ASURA_MSG_TRIGGER, 0, 0, 0);
            if (pxTrigger) {
                pxTrigger->To = pxMessage->m_uUsableGuid;
                pxTrigger->From = GetGuid();
                pxTrigger->m_bGuaranteed = true;
                Asura_Network::Send(pxTrigger, true, true);
            }
            return true;
        }
    }
    return Simp_ClientEntity_Player::HandleMessage(pxMsg);
}

// For an owned Maggie: the player's commands, and the head turned towards the look controls.
void Simp_ClientEntity_Maggie::UpdateCommandData()
{
    if (m_uOwnerGUID == ASURA_GUID_UNREGISTERED)
        return;
    Simp_Player *pxPlayer = Simp_Player::FindEntity(m_uOwnerGUID);
    if (pxPlayer && pxPlayer->GetControlData()) {
        UpdatePlayerCommandData(false);
        float fTargetTwist = 1.5707964f * m_fControlLookHorizontal / 4.0f;
        float fTargetPitch = 1.5707964f * m_fControlLookVertical / 2.0f;
        m_fHeadTwist += 2.0f * ((fTargetTwist - m_fHeadTwist) * Asura_Timers::GetGameTimeSlice());
        m_fHeadPitch += 2.0f * ((fTargetPitch - m_fHeadPitch) * Asura_Timers::GetGameTimeSlice());
    }
}

const Asura_Vector_3 *Simp_ClientEntity_Maggie::GetRenderPosition() const
{
    return Simp_ClientEntity_Actor::GetCurrentPosition();
}

const Asura_Matrix_3x3 *Simp_ClientEntity_Maggie::GetRenderOrientation() const
{
    return Simp_ClientEntity_Actor::GetCurrentOrientation();
}

void Simp_ClientEntity_Maggie::MakeCommandMessageForServer()
{
    Simp_ClientEntity_Player::MakeCommandMessageForServer();
}

// Only the jump button; there are no in-air jumps.
void Simp_ClientEntity_Maggie::UpdateJumpRequest(const Simp_Player_ControlData *pxControlData)
{
    m_bJumpRequested = false;
    m_bInAirJumpRequested = false;
    if (pxControlData->m_bJump)
        m_bJumpRequested = true;
}

bool Simp_ClientEntity_Maggie::CanSwitch() const
{
    return false;
}

bool Simp_ClientEntity_Maggie::CanCurrentlyUseMoves() const
{
    return false;
}
