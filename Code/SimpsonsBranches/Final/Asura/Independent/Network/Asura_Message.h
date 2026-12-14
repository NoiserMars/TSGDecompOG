#ifndef ASURA_MESSAGE_H
#define ASURA_MESSAGE_H

// Engine message IDs. Engine messages run up to ASURA_MSG_END_OF_ENGINE_MESSAGES, the project's own start at
// ASURA_MSG_PROJECT_SPECIFIC. IDs with no name here stay as numbers where they're used.
enum ASURA_MSG_ID {
    ASURA_MSG_INVALID = 0,
    ASURA_MSG_INITIALISE = 1,
    // Destroys the entity (activatables destroy themselves; also sent when an entity and its clients are destroyed)
    ASURA_MSG_DESTRUCT = 2,
    // Activatables: OnActivation
    ASURA_MSG_ACTIVATE = 3,
    // Activatables: OnDeactivation
    ASURA_MSG_DEACTIVATE = 4,
    // Activatables: OnTrigger; the sound controller sends it when triggered
    ASURA_MSG_TRIGGER = 5,
    // Splitter block: sets the indexed output
    ASURA_MSG_SPLITTER_ACTIVATEOUTPUT = 6,
    // Splitter block: clears the indexed output
    ASURA_MSG_SPLITTER_DEACTIVATEOUTPUT = 7,
    // A physical object's animation change (24 bytes)
    ASURA_MSG_CHANGE_ANIMATION = 8,
    ASURA_MSG_GLASS_SMASH = 9,
    // Activatables: OnUnTrigger
    ASURA_MSG_UNTRIGGER = 10,
    ASURA_MSG_LOCK = 11,
    ASURA_MSG_UNLOCK = 12,
    ASURA_MSG_LIFTCALL = 13,
    // Time, timeline and counted triggers reset
    ASURA_MSG_RESET = 14,
    ASURA_MSG_SWITCHON = 15,
    ASURA_MSG_SWITCHOFF = 16,
    // Template: sends the named input's block
    ASURA_MSG_TEMPLATE_TRIGGERINPUT = 17,
    // Template: sends the named output's block
    ASURA_MSG_TEMPLATE_TRIGGEROUTPUT = 18,
    // Cutscene controller: starts at the given time
    ASURA_MSG_ACTIVATECUTSCENEWITHTIME = 19,
    // Logic trigger: sets the hashed input
    ASURA_MSG_LOGICTRIGGER_INPUTON = 20,
    // Logic trigger: clears the hashed input
    ASURA_MSG_LOGICTRIGGER_INPUTOFF = 21,
    // Cutscene controller: sets an event bit
    ASURA_MSG_CUTSCENE_ENABLEEVENT = 22,
    // Cutscene controller: clears an event bit
    ASURA_MSG_CUTSCENE_DISABLEEVENT = 23,
    // Timeline trigger: enables the hashed block
    ASURA_MSG_TIMELINETRIGGER_ENABLEMESSAGE = 24,
    // Timeline trigger: disables the hashed block
    ASURA_MSG_TIMELINETRIGGER_DISABLEMESSAGE = 25,
    // Environment texture animation control (Asura_Message_TextureAnimation)
    ASURA_MSG_TEXTUREANIMATION = 26,
    // Client physical objects: set / clear the physical-flag invisibility
    ASURA_MSG_HIDE = 27,
    ASURA_MSG_UNHIDE = 28,
    ASURA_MSG_COLLISIONSON = 29,
    ASURA_MSG_COLLISIONSOFF = 30,
    ASURA_MSG_METAMUSIC_ACTIVATEZONE = 31,
    ASURA_MSG_METAMUSIC_DEACTIVATEZONE = 32,
    ASURA_MSG_SET_FSFX = 33,
    ASURA_MSG_AUDIO_REVERB = 34,
    ASURA_MSG_AUDIO_EVENT = 35,
    ASURA_MSG_AUDIO_MIXINGGROUP = 36,
    ASURA_MSG_AUDIO_AMBIENCE = 37,
    ASURA_MSG_SET_DESTRUCTIBLE = 38,
    ASURA_MSG_SET_FSFX_NEW = 39,
    // Client: sets the sound mixer preset (Asura_Message_SoundMixerPreset)
    ASURA_MSG_SOUND_MIXER_PRESET = 40,
    // Sequential behaviour manager: takes its behaviours
    ASURA_MSG_AXON_CREATE_GOAL = 41,
    ASURA_MSG_AXON_SET_PAUSED = 42,
    // Time and timeline triggers: set the timer
    ASURA_MSG_SETTIMER = 43,
    // Time trigger: sets the trigger time
    ASURA_MSG_TIMETRIGGER_SETTRIGGERTIME = 44,
    // Timeline trigger: sets a block's trigger time (hash and time)
    ASURA_MSG_TIMELINETRIGGER_SETTRIGGERTIME = 45,
    // Time and timeline triggers: stop
    ASURA_MSG_PAUSETIMER = 46,
    // Time and timeline triggers: start
    ASURA_MSG_UNPAUSETIMER = 47,
    // Counted trigger: sets the counter
    ASURA_MSG_COUNTEDTRIGGER_SETCOUNTER = 48,
    // Counted trigger: enables the hashed block
    ASURA_MSG_COUNTEDTRIGGER_ENABLEMESSAGE = 49,
    // Counted trigger: disables the hashed block
    ASURA_MSG_COUNTEDTRIGGER_DISABLEMESSAGE = 50,
    // Counted trigger: sets a block's trigger count (hash and count)
    ASURA_MSG_COUNTEDTRIGGER_SETTRIGGERCOUNT = 51,
    // Proxy trigger: starts forwarding
    ASURA_MSG_PROXY_ACTIVATE = 52,
    // Proxy trigger: stops forwarding
    ASURA_MSG_PROXY_DEACTIVATE = 53,
    // Proxy trigger: adds the GUID to its targets
    ASURA_MSG_PROXY_ADDTARGET = 54,
    // Proxy trigger: removes the GUID
    ASURA_MSG_PROXY_REMOVETARGET = 55,
    // Proxy trigger: clears the targets, then adds the GUID
    ASURA_MSG_PROXY_SETTARGET = 56,
    // Sent with no payload to a teleported buddy whose brain is on a gamescene
    ASURA_MSG_AXON_GAMESCENE_LEAVE_GAMESCENE_AI = 57,
    ASURA_MSG_AXON_GAMESCENE_PATHFIND_TO_NODE = 58,
    // Gamescene node: sets m_bNeverStopHere
    ASURA_MSG_AXON_GAMESCENE_NEVER_STOP_AT_NODE = 59,
    ASURA_MSG_AXON_GAMESCENE_LEAVE_NODE_IF_THERE = 60,
    // Tells an actor a gamescene animation sequence has started
    ASURA_MSG_AXON_GAMESCENE_ANIM_SEQUENCE = 61,
    // Teleports an actor to a node (8 bytes; sent after a load)
    ASURA_MSG_AXON_GAMESCENE_TELEPORT_TO_NODE = 62,
    // Gamescene attractor: Axon_Msg_Gamescene_Attractor_Node_Pulse
    ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_PULSE = 63,
    // Gamescene attractor: cancels the attraction
    ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_CANCEL = 64,
    // Gamescene attractor: releases its lock
    ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_ARRIVED = 65,
    // Spline node: clears m_bLinkDisabled
    ASURA_MSG_AXON_ENABLE_LINK = 66,
    // Spline node: sets m_bLinkDisabled
    ASURA_MSG_AXON_DISABLE_LINK = 67,
    ASURA_MSG_LIFT_START = 68,
    ASURA_MSG_LIFT_STOP = 69,
    ASURA_MSG_LIFT_REVERSE = 70,
    ASURA_MSG_LIFT_SETFLAGS = 71,
    // Lift node: sets its stop-here flags
    ASURA_MSG_LIFT_NODE_SETFLAGS = 72,
    // A dialogue instance's message, sent through the static message blocks
    ASURA_MSG_DIALOGUE_FROMINSTANCE = 73,
    // Client: passed to the dialogue system
    ASURA_MSG_DIALOGUE_PLAYLINE = 74,
    // Client: passed to the dialogue system
    ASURA_MSG_DIALOGUE_PLAYLINEONENTITY = 75,
    // Gamescene node: forwarded to the actor
    ASURA_MSG_AXON_GAMESCENE_FORCE_ACTOR_EXIT = 76,
    ASURA_MSG_GUIMENU_ACTIVATE = 77,
    ASURA_MSG_AXON_GAMESCENE_LEAVE_NODE = 78,
    // Attracts an actor to a node (12 bytes; sent by the stubborn ape when getting a barrel)
    ASURA_MSG_AXON_GAMESCENE_ATTRACT_TO_NODE = 79,
    // Client: passed to the dialogue system
    ASURA_MSG_DIALOGUE_CANCELSUBTITLE = 80,
    // Gamescene node: sets m_bStopHere
    ASURA_MSG_AXON_GAMESCENE_ALWAYS_STOP_AT_NODE = 81,
    ASURA_MSG_LIFT_GOTO_NODE = 82,
    // Teleporter: teleports the GUID
    ASURA_MSGID_TELEPORT_ENTITY = 83,
    // Cutscene controllers: set the active camera by hash
    ASURA_MSG_CUTSCENE_SETCAMERA = 84,
    ASURA_MSG_DYNAMICLIGHT_FADE = 85,
    // Counted trigger: adds to the counter
    ASURA_MSG_COUNTEDTRIGGER_ADDCOUNTER = 86,
    // Time trigger: adds time
    ASURA_MSG_TIMETRIGGER_ADDTIME = 87,
    // Console variable entity: changes the variable (8 bytes)
    ASURA_MSG_CHANGE_CONSOLEVAR = 88,
    // Gamescene node: forwarded to the actor as ASURA_MSG_AXON_GAMESCENE_FORCE_ACTOR_EXIT
    ASURA_MSG_AXON_GAMESCENE_ACTOR_ATTRACT_TO_NODE = 89,
    // An entity's client update
    ASURA_MSG_CLIENTUPDATE = 91,
    // Packed buffer of messages, sent when the network message buffer is flushed
    ASURA_MSG_PACKEDMESSAGES = 92,
    // A client asks for an entity's create message
    ASURA_MSG_CLIENT_REQUESTCREATEMSG = 94,
    // Client: Asura_MsgData_ValidClientGuid
    ASURA_MSG_VALIDCLIENTGUID = 95,
    // A player connected (4 bytes)
    ASURA_MSG_PLAYERCONNECTED = 96,
    // A player disconnected (8 bytes)
    ASURA_MSG_PLAYERDISCONNECTED = 97,
    // Cutscene controller: asks the server for the cutscene profile (answered with the next message)
    ASURA_MSG_CUTSCENECONTROLLER_REQ_PROFILE_CUTSCENE = 98,
    // Cutscene controller client: profiles the cutscene
    ASURA_MSG_CUTSCENECONTROLLER_PROFILE_CUTSCENE = 99,
    // Cutscene controller: sent when the server activates it
    ASURA_MSG_CUTSCENECONTROLLER_ACTIVATE = 100,
    // Cutscene controller: the client ignores it
    ASURA_MSG_CUTSCENECONTROLLER_CLIENTUPDATE = 101,
    // Cutscene controller: the server sends the event bits after they change
    ASURA_MSG_CUTSCENECONTROLLER_UPDATEEVENTSTATE = 102,
    // Hides an entity for a cutscene (a one-byte flag)
    ASURA_MSG_HIDEFORCUTSCENE = 103,
    // Client: passed to the beam system
    ASURA_MSG_CREATE_BEAM = 113,
    // Music trigger: Asura_MsgData_MusicSystem_Play
    ASURA_MSG_MUSICSYSTEM_PLAY = 114,
    // Meta-music trigger: Asura_MsgData_MetaMusic_Play
    ASURA_MSG_METAMUSIC_PLAY = 115,
    // Meta-music trigger: Asura_MsgData_MetaMusic_ChangeState
    ASURA_MSG_METAMUSIC_CHANGESTATE = 116,
    // Meta-music trigger: Asura_MsgData_MetaMusic_Restart
    ASURA_MSG_METAMUSIC_RESTARTLASTTRACK = 117,
    // Look-at trigger: server's setup data for a client trigger (64 bytes), sent in answer to a create request
    ASURA_MSG_LOOKATTRIGGER_CLIENTSETUP = 122,
    // Look-at trigger client: the look count changed (8 bytes)
    ASURA_MSG_LOOKATTRIGGER_CLIENTCOUNTCHANGE = 123,
    // Something finished: a dialogue playback object or a use move ends; the dialogue trigger fires its event 12
    ASURA_MSG_NOTIFYFINISHED = 125,
    // Environment texture animation control's client update
    ASURA_MSG_ENVTEXTUREANIMATION = 126,
    // PFX effect: switches the client effect on from the server's elapsed time (float)
    ASURA_MSG_PFX_START = 127,
    // Skips the cutscenes on the clients
    ASURA_MSG_SKIP_CUTSCENES = 128,
    // Dialogue trigger: passed to the dialogue system
    ASURA_MSG_DIALOGUE_TRIGGER = 129,
    // Client physical objects: link to the parent's marker without and with physics (8 bytes)
    ASURA_MSG_LINK_TO_PARENT = 130,
    ASURA_MSG_LINK_TO_PARENT_WITH_PHYSICS = 131,
    // Links to a parent bone (36 bytes)
    ASURA_MSG_LINK_TO_PARENT_BONE_RELATIVE = 132,
    // Sticks to a parent (24 bytes)
    ASURA_MSG_LINK_TO_PARENT_STICKY = 133,
    ASURA_MSG_UNLINK_FROM_PARENT = 134,
    // A menu page notification (20 bytes)
    ASURA_MSG_GUIMENU_NOTIFY = 135,
    // A physical object's teleport (28 bytes)
    ASURA_MSGID_TELEPORT = 136,
    // Teleporter: begins a player teleport (44 bytes)
    ASURA_MSGID_BEGIN_PLAYER_TELEPORT = 137,
    // An attractor's flags
    ASURA_MSG_ATTRACTOR_FLAGS = 141,
    // Plays a sound event (4-byte sound event hash; sent by lifts and see-saws)
    ASURA_MSG_PLAYSOUNDEVENT = 142,
    // Streaming background sound controller's flags
    ASURA_MSG_STREAMINGBACKGROUNDSOUND_FLAGS = 143,
    // Message packing maps IDs from here on into the project range
    ASURA_MSG_END_OF_ENGINE_MESSAGES = 144,
    // Project range base (Simp / Axon IDs start at 0x8001)
    ASURA_MSG_PROJECT_SPECIFIC = 32768
};

// Entity message. Recipient and sender GUIDs, sent and delivery times, message ID, entity classification, payload,
// delivery flags.
class Asura_Message {
public:
    float GetSentTime() const { return SentTime; }
    void *GetData() { return m_pData; }
    void UseGuaranteedDelivery() { m_bGuaranteed = true; }
    const void *GetData() const { return m_pData; }
    unsigned short GetMsgID() const { return m_usMsgID; }
    unsigned int GetFromGuid() const { return From; }
    unsigned int To, From;
    float SentTime, DeliveryTime;
    unsigned short m_usMsgID, m_usEntityClassification;
    unsigned int m_uDataSize;
    void *m_pData;
    union {
        unsigned int m_uFlags;
        struct { unsigned int m_bGuaranteed:1, m_bIsForwarded:1,
            m_bAllocatedOwnData:1, unused:29; };
    };
};
typedef char AsuraMessageSize[sizeof(Asura_Message) == 32 ? 1 : -1];
#endif
