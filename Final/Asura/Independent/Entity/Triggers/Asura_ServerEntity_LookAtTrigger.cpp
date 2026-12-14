// Server look-at trigger. Every 0.2 seconds counts the live actors (guids above 99999) inside its distance band that
// face it within its cone (optional inward cone around its own direction, optional line of sight; or the opposite,
// for "not looking"). Enough of them for its time -> triggers. Screen-area triggers are counted by the clients
// (message 123 carries their change); 94 asks for the setup sent to the clients (message 122).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_LookAtTrigger.h"
#include "Asura_ServerEntity_Actor.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Timers.h"
#include "Asura_Random.h"
#include "Asura_Maths.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Guid.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Setup sent to the clients: Asura_ClientEntity_LookAtTrigger's members from m_bActive on.
class LookAtTriggerSetup {
public:
    bool m_bActive;                             // 0x00
    float m_fMaxDistance;                       // 0x04
    float m_fMinDistance;                       // 0x08
    bool m_bUseScreenArea;                      // 0x0C
    float m_fFirstFloat;                        // 0x10
    float m_fSecondFloat;                       // 0x14
    bool m_bUseLOS;                             // 0x18
    bool m_bTriggerOnNotLooking;                // 0x19
    float m_fInwardConeCosMaxAngle;             // 0x1C
    bool m_bAdjustForFOV;                       // 0x20
    int m_iSpecifiedPlayer;                     // 0x24
    Asura_Vector_3 m_xPosition;                 // 0x28
    Asura_Vector_3 m_xDirection;                // 0x34
};

// Guid-only ctor: default settings (classification 35, zero position facing +z, one required actor, reset on early
// look-away, adjusted for FOV) and a random update timer. Never used by the game.
Asura_ServerEntity_LookAtTrigger::Asura_ServerEntity_LookAtTrigger(unsigned int uGuid)
    : Asura_ServerEntity_Trigger(uGuid)
{
    Classification = AsuraEntityClass_LookAtTrigger;
    m_fMinDistance = 0.0f;
    m_fCosMinAngle = 1.0f;
    m_fScreenEdgeDeadzone = 0.0f;
    m_fScreenCentreDeadzone = 0.0f;
    m_fTime = 0.0f;
    m_fInwardConeCosMaxAngle = 1.0f;
    m_uTriggeringTypes = 1;
    m_iSpecifiedPlayer = 0;
    m_iNumberRequired = 1;
    m_xPosition = Asura_Maths::ZeroVector3;
    m_xDirection.x = 0.0f;
    m_xDirection.y = 0.0f;
    m_xDirection.z = 1.0f;
    m_bUseScreenArea = false;
    m_bUseLOS = false;
    m_bTriggerOnNotLooking = false;
    m_bResetTimeOnEarlyLookAway = true;
    m_bAdjustForFOV = true;
    m_bTriggered = false;
    m_fTimeRemaining = 0.0f;
    m_iNumberCurrentlyTriggering = 0;
    m_fUpdateTimer = Asura_Random::GetSeededFloat(0.0f, 0.2f);
    m_iClientNumberCurrentlyTriggering = 0;
}

Asura_ServerEntity_LookAtTrigger::Asura_ServerEntity_LookAtTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Trigger(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_LookAtTrigger;
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion == 0) {
        ChunkData xData = *(const ChunkData *)pcChunkBuffer;
        pcChunkBuffer += sizeof(ChunkData);
        m_fMaxDistance = xData.fMaxDistance;
        m_fMinDistance = xData.fMinDistance;
        m_bUseScreenArea = xData.bUseScreenArea;
        m_fCosMaxAngle = xData.fCosMaxAngle;
        m_fCosMinAngle = xData.fCosMinAngle;
        m_fScreenEdgeDeadzone = xData.fScreenEdgeDeadzone;
        m_fScreenCentreDeadzone = xData.fScreenCentreDeadzone;
        m_bUseLOS = xData.bUseLOS;
        m_bTriggerOnNotLooking = xData.bTriggerOnNotLooking;
        m_fTime = xData.fTime;
        m_bResetTimeOnEarlyLookAway = xData.bResetTimeOnEarlyLookAway;
        m_fInwardConeCosMaxAngle = xData.fInwardConeCosMaxAngle;
        m_bAdjustForFOV = xData.bAdjustForFOV;
        m_uTriggeringTypes = xData.uTriggeringTypes;
        m_iSpecifiedPlayer = xData.iSpecifiedPlayer;
        m_iNumberRequired = xData.iNumberRequired;
        m_xPosition = xData.xPosition;
        m_xDirection = xData.xDirection;
        m_bTriggered = xData.bTriggered;
    }
    m_fTimeRemaining = m_fTime;
    m_iNumberCurrentlyTriggering = 0;
    m_fUpdateTimer = Asura_Random::GetSeededFloat(0.0f, 0.2f);
    m_iClientNumberCurrentlyTriggering = 0;
    SetAlwaysUpdateClient(true);
}

void Asura_ServerEntity_LookAtTrigger::Update()
{
    if (IsActive()) {
        m_fUpdateTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fUpdateTimer < 0.0f) {
            m_fUpdateTimer += 0.2f;
            m_iNumberCurrentlyTriggering = m_iClientNumberCurrentlyTriggering;
            if ((m_uTriggeringTypes & 2) && !m_bUseScreenArea) {
                Asura_Hashed_List_ConstIt<Asura_ServerEntity_Actor> xActorIt(&Asura_ServerEntity_Actor::s_xList);
                while (!xActorIt.Done()) {
                    const Asura_ServerEntity_Actor *pxActor = xActorIt.GetCurrent();
                    xActorIt.Next();
                    if (pxActor && pxActor->Guid > 99999 && !pxActor->IsDead()) {
                        Asura_Vector_3 xActorToTriggerDirection = m_xPosition - *pxActor->GetPosition();
                        float fActorToTriggerDistance = xActorToTriggerDirection.Normalise();
                        bool bActorIsLooking = false;
                        if (fActorToTriggerDistance <= m_fMaxDistance && fActorToTriggerDistance >= m_fMinDistance) {
                            Asura_Vector_3 xActorDirection(pxActor->GetOrientation()->e13, pxActor->GetOrientation()->e23,
                                                           pxActor->GetOrientation()->e33);
                            float fCosAngle = xActorDirection * xActorToTriggerDirection;
                            if (fCosAngle >= m_fCosMaxAngle && fCosAngle <= m_fCosMinAngle) {
                                bool bContinue = m_fInwardConeCosMaxAngle >= 1.0f;
                                if (!bContinue) {
                                    float fCosOtherAngle = m_xDirection * -xActorToTriggerDirection;
                                    bContinue = fCosOtherAngle >= m_fInwardConeCosMaxAngle;
                                }
                                if (bContinue) {
                                    if (m_bUseLOS) {
                                        Asura_LOS_InputData xInput;
                                        xInput.Initialise(*pxActor->GetPosition(), xActorToTriggerDirection, 999,
                                                          fActorToTriggerDistance);
                                        Asura_LOS_OutputData *pxOutput = Asura_LOS::TestAgainstEnvironment(&xInput);
                                        if (!pxOutput->m_bHitEnvironment)
                                            bActorIsLooking = true;
                                    } else {
                                        bActorIsLooking = true;
                                    }
                                }
                            }
                        }
                        if (bActorIsLooking != m_bTriggerOnNotLooking)
                            ++m_iNumberCurrentlyTriggering;
                    }
                }
            }
        }
        if (m_iNumberCurrentlyTriggering >= m_iNumberRequired)
            m_fTimeRemaining -= Asura_Timers::GetGameTimeSlice();
        else if (m_bResetTimeOnEarlyLookAway)
            m_fTimeRemaining = m_fTime;
    }
    Asura_ServerEntity_Trigger::Update();
}

void Asura_ServerEntity_LookAtTrigger::MakeClientUpdateMessage()
{
    if (m_uTriggeringTypes == 4 || (m_uTriggeringTypes & 1)) {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(91, 1, Classification, 0);
        if (pxMessage) {
            bool *pbActive = (bool *)pxMessage->m_pData;
            if (pbActive)
                *pbActive = IsActive();
            Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
        }
    }
}

bool Asura_ServerEntity_LookAtTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CLIENT_REQUESTCREATEMSG: {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_LOOKATTRIGGER_CLIENTSETUP, sizeof(LookAtTriggerSetup), 0, 0);
        if (pxMessage) {
            LookAtTriggerSetup *pxData = (LookAtTriggerSetup *)pxMessage->m_pData;
            if (pxData) {
                pxData->m_bActive = IsActive();
                pxData->m_bAdjustForFOV = m_bAdjustForFOV;
                pxData->m_bUseLOS = m_bUseLOS;
                pxData->m_bTriggerOnNotLooking = m_bTriggerOnNotLooking;
                pxData->m_bUseScreenArea = m_bUseScreenArea;
                pxData->m_fFirstFloat = m_bUseScreenArea ? m_fScreenEdgeDeadzone : m_fCosMaxAngle;
                pxData->m_fSecondFloat = m_bUseScreenArea ? m_fScreenCentreDeadzone : m_fCosMinAngle;
                pxData->m_fInwardConeCosMaxAngle = m_fInwardConeCosMaxAngle;
                pxData->m_fMaxDistance = m_fMaxDistance;
                pxData->m_fMinDistance = m_fMinDistance;
                pxData->m_iSpecifiedPlayer = m_uTriggeringTypes == 4 ? m_iSpecifiedPlayer : (m_uTriggeringTypes & 1) - 2;
                pxData->m_xDirection = m_xDirection;
                pxData->m_xPosition = m_xPosition;
            }
            Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
        }
        return true;
    }
    case ASURA_MSG_LOOKATTRIGGER_CLIENTCOUNTCHANGE: {
        const int *piCounts = (const int *)pxMessage->m_pData;
        if (piCounts)
            m_iClientNumberCurrentlyTriggering += piCounts[1] - piCounts[0];
        return true;
    }
    case ASURA_MSG_ACTIVATE:
        if (!IsActive()) {
            OnActivation();
            m_bActive = true;
            SetNeverUpdates(false);
            RequestClientUpdate();
        }
        return true;
    case ASURA_MSG_DEACTIVATE:
        if (IsActive()) {
            OnDeactivation();
            m_bActive = false;
            SetNeverUpdates(true);
            RequestClientUpdate();
        }
        return true;
    }
    return Asura_ServerEntity_Activatable::HandleMessage(pxMessage);
}

bool Asura_ServerEntity_LookAtTrigger::IsTriggered()
{
    if (m_bTriggered)
        return false;
    if (m_iNumberCurrentlyTriggering >= m_iNumberRequired && m_fTimeRemaining <= 0.0f) {
        m_bTriggered = true;
        return true;
    }
    return false;
}

bool Asura_ServerEntity_LookAtTrigger::IsUnTriggered()
{
    if (!m_bTriggered)
        return false;
    if (m_iNumberCurrentlyTriggering < m_iNumberRequired || m_fTimeRemaining > 0.0f) {
        m_bTriggered = false;
        return true;
    }
    return false;
}

int Asura_ServerEntity_LookAtTrigger::GetChunkBufferSize()
{
    return Asura_ServerEntity_Trigger::GetChunkBufferSize() + sizeof(int) + sizeof(ChunkData);
}

void Asura_ServerEntity_LookAtTrigger::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Trigger::FillInChunkBuffer(pcChunkBuffer);
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);

    ChunkData xData;
    xData.fMaxDistance = Asura_Maths::Max(m_fMaxDistance, m_fMinDistance);
    xData.fMinDistance = Asura_Maths::Min(m_fMaxDistance, m_fMinDistance);
    xData.fCosMaxAngle = Asura_Maths::Min(m_fCosMaxAngle, m_fCosMinAngle);
    xData.fCosMinAngle = Asura_Maths::Max(m_fCosMaxAngle, m_fCosMinAngle);
    xData.fScreenEdgeDeadzone = m_fScreenEdgeDeadzone;
    xData.fScreenCentreDeadzone = m_fScreenCentreDeadzone;
    xData.fTime = m_fTime;
    xData.fInwardConeCosMaxAngle = m_fInwardConeCosMaxAngle;
    xData.uTriggeringTypes = m_uTriggeringTypes;
    xData.iSpecifiedPlayer = m_iSpecifiedPlayer;
    xData.iNumberRequired = m_iNumberRequired;
    xData.xPosition = m_xPosition;
    xData.xDirection = m_xDirection;
    xData.uFlags = 0;
    xData.bUseScreenArea = m_bUseScreenArea;
    xData.bUseLOS = m_bUseLOS;
    xData.bResetTimeOnEarlyLookAway = m_bResetTimeOnEarlyLookAway;
    xData.bAdjustForFOV = m_bAdjustForFOV;
    xData.bTriggerOnNotLooking = m_bTriggerOnNotLooking;
    *(ChunkData *)pcChunkBuffer = xData;
    pcChunkBuffer += sizeof(ChunkData);
}
