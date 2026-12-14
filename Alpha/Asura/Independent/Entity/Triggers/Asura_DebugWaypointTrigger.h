#ifndef ASURA_DEBUGWAYPOINTTRIGGER_H
#define ASURA_DEBUGWAYPOINTTRIGGER_H

// Debug waypoint trigger pair and its on-screen line queue. Entity classification 70 is the debug waypoint
// trigger's.
#include "Asura_ServerEntity_Trigger.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_Shape_Instance.h"
#include "Asura_String.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Vector_2.h"

class Asura_ClientEntity_DebugWaypointTrigger;

// Queued waypoint text line: screen position, line offset, colour, text.
class Asura_DebugWaypointTrigger_Message {
public:
    Asura_Vector_2 xScreenPos;                      // 0x00 screen position
    float fXOffset;                                 // 0x08 x offset (never set)
    float fYOffset;                                 // 0x0C line offset
    unsigned int uColor;                            // 0x10 packed colour
    char *szString;                                 // 0x14 the text
};

// Queue of up to 128 waypoint text lines, drawn elsewhere.
class Asura_DebugWaypointTrigger_Messages {
public:
    // Queues one line if there's room.
    // NOTE: screen y declared before x but x read first; the build needs it.
    static void AddMessage(const Asura_Vector_3 &xScreenPos, int iLine, unsigned int uColor, char *szString)
    {
        if (s_iNumDebugMessages < 128) {
            Asura_DebugWaypointTrigger_Message &xMessage = s_axDebugMessages[s_iNumDebugMessages];
            float fY;
            float fX;
            fX = xScreenPos.x;
            fY = xScreenPos.y;
            xMessage.xScreenPos.x = fX;
            xMessage.xScreenPos.y = fY;
            xMessage.fYOffset = (float)iLine;
            xMessage.uColor = uColor;
            xMessage.szString = szString;
            s_iNumDebugMessages++;
        }
    }
    static int s_iNumDebugMessages;
    static Asura_DebugWaypointTrigger_Message s_axDebugMessages[128];
};

//-----------------------------------------------------------------------------
// Purpose: Server half of a debug waypoint trigger. Title plus up to eight lines of text at the trigger's screen
//          position; opened by radius or by the trigger firing.
//-----------------------------------------------------------------------------
class Asura_ServerEntity_DebugWaypointTrigger : public Asura_ServerEntity_Trigger {
public:
    // Empties the line queue; sets the classification and default data.
    Asura_ServerEntity_DebugWaypointTrigger(unsigned int uGuid) : Asura_ServerEntity_Trigger(uGuid)
    {
        Asura_DebugWaypointTrigger_Messages::s_iNumDebugMessages = 0;
        Classification = 70;
        InitData();
    }
    static unsigned int GetDefaultShapeID();
    virtual ~Asura_ServerEntity_DebugWaypointTrigger();
    void ClientDestroyed(Asura_ClientEntity_DebugWaypointTrigger *pxClient);
    void InitData();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool IsTriggered();
    virtual void OnTrigger();
    virtual void OnUnTrigger();
    virtual void Update();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    static void AddConsoleCommands();
    static bool ConsoleCmd_DebugWaypointTriggerEnable(bool bEnable, bool bQuery, bool bHelp);
    virtual bool IsFilledFromChunkBuffer() const { return false; }

    static bool s_bEnableMessages;
    static unsigned int s_uStringDisplayCount;

    Asura_String m_xTitleString;                    // 0x20 the title
    Asura_String m_xStringToDisplay[8];             // 0x2C the text lines
    float m_fTimeToDisplayString;                   // 0x8C how long the text shows
    unsigned int m_uDisplayOffset;                  // 0x90 screen row
    float m_fTimer;                                 // 0x94 time shown so far
    bool m_bDisplayingString;                       // 0x98 showing
    bool m_bPlayerInVolume;                         // 0x99 the player is within the radius
    float m_fR;                                     // 0x9C colour, red (0..255)
    float m_fG;                                     // 0xA0 colour, green (0..255)
    float m_fB;                                     // 0xA4 colour, blue (0..255)
    float m_fTriggerRadius;                         // 0xA8 opening radius
    int m_iUseRadiusTriggering;                     // 0xAC opens by radius
    int m_iAlwaysShowTitle;                         // 0xB0 the title always shows
    int m_iUseLoS;                                  // 0xB4 hidden when the line of sight is blocked
    Asura_Vector_3 m_xPosition;                     // 0xB8 position
    Asura_Matrix_3x3 m_xOrientation;                // 0xC4 orientation
    unsigned int m_uShape;                          // 0xE8 shape the client draws (0: the default)
    Asura_ClientEntity_DebugWaypointTrigger *m_pxClient;   // 0xEC the client half
};

// Client half of a debug waypoint trigger; draws the server's shape at the trigger's position.
class Asura_ClientEntity_DebugWaypointTrigger : public Asura_Entity_Renderable {
public:
    Asura_ClientEntity_DebugWaypointTrigger(Asura_ServerEntity_DebugWaypointTrigger *pxServerEntity,
                                            const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    virtual ~Asura_ClientEntity_DebugWaypointTrigger();
    virtual void Render();
    void SetPositionAndOrientation(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);

    static bool s_bConsoleVarsInitialised;

    Asura_Shape_Instance m_xShapeInstance;          // 0x58 the drawn shape
    bool m_bHidden;                                 // 0xF0 hidden
    Asura_Vector_3 m_xPosition;                     // 0xF4 position
    Asura_Matrix_3x3 m_xOrientation;                // 0x100 orientation
    bool m_bSetShape;                               // 0x124 the shape has been set
    Asura_ServerEntity_DebugWaypointTrigger *m_pxServerEntity;   // 0x128 the server half
};

#endif
