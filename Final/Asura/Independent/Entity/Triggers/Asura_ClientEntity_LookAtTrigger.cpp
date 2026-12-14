// Client look-at trigger. Asks the server for its setup, then every 0.2 s counts the players whose cameras look at it
// (range, screen area or cone, inward cone, line of sight) and tells the server when the count changes.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_LookAtTrigger.h"
#include "Asura_Entity_Player.h"
#include "Asura_HashedList.h"
#include "Asura_Camera.h"
#include "Asura_Timers.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Random.h"
#include "Asura_LOS.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"   // Abs
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Setup message payload (64 bytes), member for member as HandleMessage copies it.
struct LookAtSetupData {
    bool bActive;
    float fMaxDistance;
    float fMinDistance;
    bool bUseScreenArea;
    float fFirstFloat;
    float fSecondFloat;
    bool bUseLOS;
    bool bTriggerOnNotLooking;
    float fInwardConeCosMaxAngle;
    bool bAdjustForFOV;
    int iSpecifiedPlayer;
    Asura_Vector_3 xPosition;
    Asura_Vector_3 xDirection;
};

// A float in [fMin, fMax) from the seeded generator (same form as the shared generator's GetFloat).
static inline float GetSeededFloat(float fMin, float fMax)
{
    return fMin + (fMax - fMin) *
                      ((float)(int)((unsigned int)Asura_Random::s_xSeededGenerator.m_xGenerator.GetInt() >> 1) / 2147483648.0f);
}

Asura_ClientEntity_LookAtTrigger::Asura_ClientEntity_LookAtTrigger(unsigned int uGuid) : Asura_Entity_Client(uGuid)
{
    m_iNumberCurrentlyTriggering = 0;
    m_fUpdateTimer = 1.0f;
    m_bReceivedCreateMessage = false;

    Classification = AsuraEntityClass_LookAtTrigger;

    AddToUpdateableList();

    Asura_Message *pxRequest = Asura_Network::CreateMessage(94, 0, 0, 0);
    Send(pxRequest, uGuid);
}

Asura_ClientEntity_LookAtTrigger::~Asura_ClientEntity_LookAtTrigger()
{
    RemoveFromUpdateableList(true);
}

void Asura_ClientEntity_LookAtTrigger::Update()
{
    if (!m_bReceivedCreateMessage)
    {
        m_fUpdateTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fUpdateTimer <= 0.0f)
        {
            m_fUpdateTimer = 1.0f;

            Asura_Message *pxRequest = Asura_Network::CreateMessage(94, 0, 0, 0);
            Send(pxRequest, Guid);
        }
    }
    else if (m_bActive && m_iSpecifiedPlayer != -2)
    {
        m_fUpdateTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fUpdateTimer <= 0.0f)
        {
            m_fUpdateTimer = 0.2f;

            unsigned int uOriginalCameraIndex;
            int iPreviousCount = m_iNumberCurrentlyTriggering;
            m_iNumberCurrentlyTriggering = 0;

            Asura_Hashed_List_It<Asura_Entity_Player> xIt(&Asura_Entity_Player::s_xList);
            int iCameraCount = 0;

            uOriginalCameraIndex = Asura_Camera::s_uCameraIndex;

            while (!xIt.Done())
            {
                Asura_Entity *pxEntity = xIt.GetCurrent();
                xIt.Next();

                if (iCameraCount < Asura_Camera::s_iNumberOfCameras && pxEntity &&
                    (m_iSpecifiedPlayer == -1 || m_iSpecifiedPlayer + 1000 == pxEntity->Guid))
                {
                    Asura_Camera::SetCameraIndex(iCameraCount);

                    Asura_Vector_3 xCameraPosition = Asura_Camera::GetPosition();
                    const Asura_Matrix_3x3 &xOrientation = Asura_Camera::GetOrientation();
                    Asura_Vector_3 xCameraDirection;
                    xCameraDirection.x = xOrientation.e13;
                    xCameraDirection.y = xOrientation.e23;
                    xCameraDirection.z = xOrientation.e33;

                    Asura_Vector_3 xCameraToTriggerDirection = m_xPosition - xCameraPosition;
                    float fCameraToTriggerDistance = xCameraToTriggerDirection.Normalise();

                    float fAdjustedMaxDistance = m_fMaxDistance;
                    float fAdjustedMinDistance = m_fMinDistance;
                    if (m_bAdjustForFOV)
                    {
                        float fFOVAdjustment = 0.63661975f * (2.0f * Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewX);
                        fAdjustedMaxDistance /= fFOVAdjustment;
                        fAdjustedMinDistance /= fFOVAdjustment;
                    }

                    bool bLooking = false;
                    if (fCameraToTriggerDistance <= fAdjustedMaxDistance && fCameraToTriggerDistance >= fAdjustedMinDistance)
                    {
                        bool bGoToInwardConeStage = false;
                        bool bGoToLOSStage = false;

                        if (m_bUseScreenArea)
                        {
                            Asura_Vector_3 xScreenSpace = m_xPosition;
                            Asura_Camera::ProjectWorldCoordsToScreenSpace(xScreenSpace, false);
                            if (xScreenSpace.z > 0.0f)
                            {
                                float fActualFromCentreLivezone = 0.5f * (1.0f - m_fFirstFloat);
                                float fActualCentreDeadzone = 0.5f * m_fSecondFloat;
                                float fXFromCentre = Asura_Maths::Abs(xScreenSpace.x - 0.5f);
                                float fYFromCentre = Asura_Maths::Abs(xScreenSpace.y - 0.5f);
                                bGoToInwardConeStage = fXFromCentre <= fActualFromCentreLivezone &&
                                                       fYFromCentre <= fActualFromCentreLivezone &&
                                                       (fXFromCentre >= fActualCentreDeadzone ||
                                                        fYFromCentre >= fActualCentreDeadzone);
                            }
                        }
                        else
                        {
                            float fCosAngle = PSVECDotProduct((const Vec *)&xCameraDirection,
                                                              (const Vec *)&xCameraToTriggerDirection);
                            bGoToInwardConeStage = fCosAngle >= m_fFirstFloat && fCosAngle <= m_fSecondFloat;
                        }

                        if (bGoToInwardConeStage)
                        {
                            if (m_fInwardConeCosMaxAngle >= 1.0f)
                            {
                                bGoToLOSStage = true;
                            }
                            else
                            {
                                Asura_Vector_3 xTriggerToCamera = -xCameraToTriggerDirection;
                                float fCosOtherAngle =
                                    PSVECDotProduct((const Vec *)&m_xDirection, (const Vec *)&xTriggerToCamera);
                                bGoToLOSStage = fCosOtherAngle >= m_fInwardConeCosMaxAngle;
                            }
                        }

                        if (bGoToLOSStage)
                        {
                            if (m_bUseLOS)
                            {
                                Asura_LOS_InputData xInput;
                                xInput.Initialise(xCameraPosition, xCameraToTriggerDirection, 999, fCameraToTriggerDistance);
                                Asura_LOS_OutputData *pxOutput = Asura_LOS::TestAgainstEnvironment(&xInput);
                                if (!pxOutput->m_bHitEnvironment)
                                {
                                    bLooking = true;
                                }
                            }
                            else
                            {
                                bLooking = true;
                            }
                        }
                    }

                    if (bLooking != m_bTriggerOnNotLooking)
                    {
                        m_iNumberCurrentlyTriggering++;
                    }
                }
                iCameraCount++;
            }

            Asura_Camera::SetCameraIndex(uOriginalCameraIndex);

            if (iPreviousCount != m_iNumberCurrentlyTriggering)
            {
                Asura_Message *pxMessage = Asura_Network::CreateMessage(123, 8, 0, 0);
                if (pxMessage)
                {
                    int *piCounts = (int *)pxMessage->m_pData;
                    if (piCounts)
                    {
                        piCounts[1] = m_iNumberCurrentlyTriggering;
                        piCounts[0] = iPreviousCount;
                    }
                    Send(pxMessage, Guid);
                }
            }
        }
    }

    Asura_Entity::Update();
}

bool Asura_ClientEntity_LookAtTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID)
    {
    case ASURA_MSG_LOOKATTRIGGER_CLIENTSETUP:
    {
        const LookAtSetupData *pxData = (const LookAtSetupData *)pxMessage->m_pData;
        if (pxData)
        {
            m_bActive = pxData->bActive;
            m_fMaxDistance = pxData->fMaxDistance;
            m_fMinDistance = pxData->fMinDistance;
            m_bUseScreenArea = pxData->bUseScreenArea;
            m_fFirstFloat = pxData->fFirstFloat;
            m_fSecondFloat = pxData->fSecondFloat;
            m_bUseLOS = pxData->bUseLOS;
            m_bTriggerOnNotLooking = pxData->bTriggerOnNotLooking;
            m_fInwardConeCosMaxAngle = pxData->fInwardConeCosMaxAngle;
            m_bAdjustForFOV = pxData->bAdjustForFOV;
            m_iSpecifiedPlayer = pxData->iSpecifiedPlayer;
            m_xPosition = pxData->xPosition;
            m_xDirection = pxData->xDirection;
        }
        m_fUpdateTimer = GetSeededFloat(0.0f, 0.2f);
        m_bReceivedCreateMessage = true;
        return true;
    }
    case ASURA_MSG_CLIENTUPDATE:
    {
        const bool *pbActive = (const bool *)pxMessage->m_pData;
        if (pbActive)
        {
            m_bActive = *pbActive;
        }
        return true;
    }
    }
    return Asura_Entity::HandleMessage(pxMessage);
}

Asura_ClientEntity_LookAtTrigger *Asura_ClientEntity_LookAtTrigger::Create(unsigned int uGuid)
{
    return new Asura_ClientEntity_LookAtTrigger(uGuid);
}
