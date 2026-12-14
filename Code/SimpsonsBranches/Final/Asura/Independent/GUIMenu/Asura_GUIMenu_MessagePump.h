#ifndef ASURA_GUIMENU_MESSAGEPUMP_H
#define ASURA_GUIMENU_MESSAGEPUMP_H

// Queue of notify messages between menu objects.
// Notify message: action type (see Asura_GUIMenu_Data_Message_Type), widget type, receiver and sender IDs, data word.
class Asura_Message_GUIMenu_Notify {
public:
    unsigned int uActionType; // 0x00
    unsigned int WidgetType;  // 0x04
    unsigned int uToID;       // 0x08
    unsigned int uFromID;     // 0x0C
    unsigned int uData;       // 0x10
};
typedef char GUIMenuNotifySize[sizeof(Asura_Message_GUIMenu_Notify) == 20 ? 1 : -1];

// Static message queue. Post with receiver, sender, action type, widget type and data; read back via GetNextMessage.
// A menu's pending messages can be deleted.
class Asura_GUIMenu_MessagePump {
public:
    static Asura_Message_GUIMenu_Notify *GetNextMessage();
private:
    static Asura_Message_GUIMenu_Notify *m_pucMessage;
    static unsigned int m_uMessageIndexToProcess;
    static unsigned int m_uMessageIndexCanPostTo;
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static bool PostMessage(unsigned int uTo, unsigned int uFrom, unsigned int uActionType, unsigned int uWidgetType,
                            unsigned int uData);
    static void DeleteMessagesForMenu(unsigned int uMenuHash);
};

#endif
