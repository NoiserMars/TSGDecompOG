// Server half of the debug waypoint trigger. Title plus up to eight lines of text from the chunk, shown at the
// trigger's screen position. Opens when the player (Guid 1000) comes within the trigger radius or the trigger
// fires; hidden while the camera's line of sight to it is blocked. Lines go to a 128-entry queue drawn elsewhere.
// Message 14 cancels the display.
#include "Asura_DebugWaypointTrigger.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Attractor_EntityViews.h"       // Asura_ServerEntity_PhysicalObject::FindEntity
#include "Asura_Camera.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_CommandConsole.h"
#include "Asura_LOS.h"
#include "Asura_Message.h"
#include "Asura_RGBA_Packing.h"
#include "Asura_Timers.h"
#include "RVL_Mtx.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static bool cnsl_bRenderDebugWaypointTriggerMessages = true;
static unsigned int m_uDefaultShapeID;

unsigned int Asura_ServerEntity_DebugWaypointTrigger::GetDefaultShapeID()
{
    return m_uDefaultShapeID;
}

bool Asura_ServerEntity_DebugWaypointTrigger::s_bEnableMessages = true;
unsigned int Asura_ServerEntity_DebugWaypointTrigger::s_uStringDisplayCount;

Asura_ServerEntity_DebugWaypointTrigger::~Asura_ServerEntity_DebugWaypointTrigger()
{
    if (m_pxClient)
        delete m_pxClient;
}

void Asura_ServerEntity_DebugWaypointTrigger::ClientDestroyed(Asura_ClientEntity_DebugWaypointTrigger *pxClient)
{
    m_pxClient = 0;
}

void Asura_ServerEntity_DebugWaypointTrigger::InitData()
{
    m_fR = 255.0f;
    m_fG = 255.0f;
    m_fB = 255.0f;
    m_xTitleString = "";
    m_xStringToDisplay[0] = "Text";
    for (int i = 1; i < 8; i++)
        m_xStringToDisplay[i] = "";
    m_fTimeToDisplayString = -1.0f;
    m_fTriggerRadius = 5.0f;
    m_bDisplayingString = false;
    m_iUseRadiusTriggering = 1;
    m_fTimer = 0.0f;
    m_uDisplayOffset = 0;
    m_iAlwaysShowTitle = 0;
    m_xPosition.Zero();
    m_xOrientation.Identity();
    m_uShape = 0;
    m_iUseLoS = 1;
}

bool Asura_ServerEntity_DebugWaypointTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case 14:
            m_bDisplayingString = false;
            m_fTimer = 0.0f;
            return true;
        }
    }
    return Asura_ServerEntity_Trigger::HandleMessage(pxMessage);
}

bool Asura_ServerEntity_DebugWaypointTrigger::IsTriggered()
{
    return m_bDisplayingString;
}

void Asura_ServerEntity_DebugWaypointTrigger::OnTrigger()
{
    m_bDisplayingString = true;
    m_fTimer = 0.0f;
    if (++s_uStringDisplayCount > 10)
        s_uStringDisplayCount = 0;
    m_uDisplayOffset = s_uStringDisplayCount;
    Asura_ServerEntity_Trigger::OnTrigger();
}

void Asura_ServerEntity_DebugWaypointTrigger::OnUnTrigger()
{
    m_bDisplayingString = false;
    m_fTimer = 0.0f;
    Asura_ServerEntity_Trigger::OnUnTrigger();
}

void Asura_ServerEntity_DebugWaypointTrigger::Update()
{
    if (IsDestroyed())
        return;
    if (!IsActive())
        return;
    m_pxClient->SetPositionAndOrientation(m_xPosition, m_xOrientation);
    if ((m_fTimeToDisplayString < 0.0f || (m_fTimeToDisplayString >= 0.0f && !m_bDisplayingString)) &&
        m_iUseRadiusTriggering) {
        Asura_ServerEntity_PhysicalObject *pxPlayer = Asura_ServerEntity_PhysicalObject::FindEntity(1000);
        if (pxPlayer) {
            Asura_Vector_3 xDistance;
            PSVECSubtract((const Vec *)&m_xPosition, (const Vec *)pxPlayer->GetPosition(), (Vec *)&xDistance);
            if (PSVECSquareMag((const Vec *)&xDistance) < m_fTriggerRadius * m_fTriggerRadius) {
                if (m_fTimeToDisplayString < 0.0f) {
                    m_bDisplayingString = true;
                } else if (!m_bPlayerInVolume) {
                    OnTrigger();
                    m_bPlayerInVolume = true;
                }
            } else {
                m_bPlayerInVolume = false;
                m_bDisplayingString = false;
            }
        } else {
            return;
        }
    }

    Asura_Vector_3 xScreenPos = m_xPosition;
    float fY = xScreenPos.y - 0.5f;   // NOTE: a named temporary, as the build needs
    xScreenPos.y = fY;
    Asura_Camera::ProjectWorldCoordsToScreenSpace(xScreenPos, true);

    unsigned int uColour;
    Asura_RGBA xColour(m_fR / 255.0f, m_fG / 255.0f, m_fB / 255.0f, 1.0f);
    uColour = PackColour(xColour);

    bool bIsVisibleFromCamera;
    if (m_iUseLoS && (m_bPlayerInVolume || !m_iUseRadiusTriggering)) {
        Asura_Vector_3 xRay;
        PSVECSubtract((const Vec *)&m_xPosition, (const Vec *)&Asura_Camera::GetPosition(), (Vec *)&xRay);
        float fDistance = xRay.Magnitude();
        xRay.Normalise();
        float fTestDist = 100.0f;
        Asura_LOS_InputData xInput;
        xInput.Initialise(Asura_Camera::GetPosition(), xRay, 3, fTestDist);
        Asura_LOS_OutputData *pxOutput = Asura_LOS::TestAgainstEnvironment(&xInput);
        if (pxOutput->m_bHitEnvironment)
            fTestDist = pxOutput->m_fDistanceToIntersection;
        if (fDistance < fTestDist)
            bIsVisibleFromCamera = true;
        else
            bIsVisibleFromCamera = false;
    } else {
        bIsVisibleFromCamera = true;
    }
    m_pxClient->m_bHidden = !bIsVisibleFromCamera;

    if (m_iAlwaysShowTitle && bIsVisibleFromCamera && xScreenPos.z >= 0.0f)
        Asura_DebugWaypointTrigger_Messages::AddMessage(xScreenPos, -2, uColour, m_xTitleString.Buffer);

    if (!m_bDisplayingString)
        return;
    m_fTimer += Asura_Timers::GetGameTimeSlice();
    if (m_fTimer >= m_fTimeToDisplayString)
        m_bDisplayingString = false;
    if (m_fTimeToDisplayString < 0.0f)
        m_bDisplayingString = true;
    if (bIsVisibleFromCamera && s_bEnableMessages && xScreenPos.z >= 0.0f) {
        if (!m_iAlwaysShowTitle)
            Asura_DebugWaypointTrigger_Messages::AddMessage(xScreenPos, -2, uColour, m_xTitleString.Buffer);
        for (int i = 0; i < 8; i++)
            Asura_DebugWaypointTrigger_Messages::AddMessage(xScreenPos, i, uColour, m_xStringToDisplay[i].Buffer);
    }
}

void Asura_ServerEntity_DebugWaypointTrigger::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerEntity_DebugWaypointTrigger *pxTrigger = new Asura_ServerEntity_DebugWaypointTrigger(uGuid);
    if (pxTrigger)
        pxTrigger->InitialiseFromChunkBuffer(pcChunkBuffer);
}

void Asura_ServerEntity_DebugWaypointTrigger::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    Asura_ServerEntity_DebugWaypointTrigger::ReadFromChunkStream(xStream);
    m_pxClient = new Asura_ClientEntity_DebugWaypointTrigger(this, m_xPosition, m_xOrientation);
}

void Asura_ServerEntity_DebugWaypointTrigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ServerEntity_Trigger::ReadFromChunkStream(xStream);
    int iVersion;
    xStream >> iVersion;
    if (iVersion < 10) {
        if (iVersion >= 1) {
            xStream >> m_fTimeToDisplayString;
            xStream.ReadString(&m_xStringToDisplay[0]);
        }
        if (iVersion >= 2) {
            float fIgnore;
            xStream >> fIgnore;
        }
        if (iVersion >= 3) {
            xStream >> m_fR;
            xStream >> m_fG;
            xStream >> m_fB;
        }
        if (iVersion >= 4) {
            int iIgnore;
            xStream >> iIgnore;
        }
        if (iVersion >= 5)
            xStream >> m_xPosition;
        if (iVersion >= 6) {
            xStream.ReadString(&m_xTitleString);
            xStream.ReadString(&m_xStringToDisplay[1]);
            xStream.ReadString(&m_xStringToDisplay[2]);
            xStream.ReadString(&m_xStringToDisplay[3]);
            xStream.ReadString(&m_xStringToDisplay[4]);
            xStream.ReadString(&m_xStringToDisplay[5]);
            xStream.ReadString(&m_xStringToDisplay[6]);
            xStream.ReadString(&m_xStringToDisplay[7]);
            xStream >> m_iAlwaysShowTitle;
            xStream >> m_xOrientation;
        }
        if (iVersion >= 7)
            xStream >> m_uShape;
        if (iVersion >= 8)
            xStream >> m_fTriggerRadius;
        if (iVersion == 9)
            xStream >> m_iUseRadiusTriggering;
    }
    if (iVersion >= 10) {
        xStream >> m_fTimeToDisplayString;
        xStream >> m_fR;
        xStream >> m_fG;
        xStream >> m_fB;
        xStream >> m_iAlwaysShowTitle;
        xStream >> m_iUseRadiusTriggering;
        xStream >> m_xPosition;
        xStream >> m_xOrientation;
        xStream.ReadString(&m_xTitleString);
        xStream.ReadString(&m_xStringToDisplay[0]);
        xStream.ReadString(&m_xStringToDisplay[1]);
        xStream.ReadString(&m_xStringToDisplay[2]);
        xStream.ReadString(&m_xStringToDisplay[3]);
        xStream.ReadString(&m_xStringToDisplay[4]);
        xStream.ReadString(&m_xStringToDisplay[5]);
        xStream.ReadString(&m_xStringToDisplay[6]);
        xStream.ReadString(&m_xStringToDisplay[7]);
        xStream >> m_uShape;
        xStream >> m_fTriggerRadius;
    }
    if (iVersion >= 11)
        xStream >> m_iUseLoS;
}

void Asura_ServerEntity_DebugWaypointTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_Trigger::WriteToChunkStream(xStream);
    xStream << 11;
    xStream << m_fTimeToDisplayString;
    xStream << m_fR;
    xStream << m_fG;
    xStream << m_fB;
    xStream << m_iAlwaysShowTitle;
    xStream << m_iUseRadiusTriggering;
    xStream << m_xPosition;
    xStream << m_xOrientation;
    xStream << m_xTitleString;
    xStream << m_xStringToDisplay[0];
    xStream << m_xStringToDisplay[1];
    xStream << m_xStringToDisplay[2];
    xStream << m_xStringToDisplay[3];
    xStream << m_xStringToDisplay[4];
    xStream << m_xStringToDisplay[5];
    xStream << m_xStringToDisplay[6];
    xStream << m_xStringToDisplay[7];
    xStream << m_uShape;
    xStream << m_fTriggerRadius;
    xStream << m_iUseLoS;
}

void Asura_ServerEntity_DebugWaypointTrigger::AddConsoleCommands()
{
    Asura_CommandConsole::AddCmd(L"DebugWaypointTriggerEnable", ConsoleCmd_DebugWaypointTriggerEnable,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Asura.DebugWaypointTriggers.RenderMessages", &cnsl_bRenderDebugWaypointTriggerMessages,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

bool Asura_ServerEntity_DebugWaypointTrigger::ConsoleCmd_DebugWaypointTriggerEnable(bool bEnable, bool bQuery, bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"Sets whether debug waypoint trigger text should be displayed");
        Asura_CommandConsole::Printf(L"Syntax: DebugWaypointTriggerEnable <true | false>");
    } else {
        if (!bQuery)
            s_bEnableMessages = bEnable;
        Asura_CommandConsole::Printf(L"Debug Waypoint Trigger: %ls.", s_bEnableMessages ? L"enabled" : L"disabled");
    }
    return true;
}

int Asura_DebugWaypointTrigger_Messages::s_iNumDebugMessages;
Asura_DebugWaypointTrigger_Message Asura_DebugWaypointTrigger_Messages::s_axDebugMessages[128];
