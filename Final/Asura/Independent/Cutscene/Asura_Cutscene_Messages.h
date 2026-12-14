#ifndef ASURA_CUTSCENE_MESSAGES_H
#define ASURA_CUTSCENE_MESSAGES_H

// Cutscene messages.
// Start a cutscene on the clients (messages 99 and 100): cutscene hash, start time, enabled events, flags.
class Asura_Msg_ActivateCutscene {
public:
    // NOTE: MESSSAGES is spelled as in the original.
    enum {
        FLAG_STARTS_ACTIVE = 1,
        FLAG_SKIP_MESSSAGES_AFTER_LOAD = 2
    };

    unsigned int m_uHash;                       // 0x00
    float m_fTimer;                             // 0x04
    unsigned int m_uEnabledEvents;              // 0x08
    unsigned char m_ucFlags;                    // 0x0C
};
typedef char AsuraMsgActivateCutsceneSize[sizeof(Asura_Msg_ActivateCutscene) == 16 ? 1 : -1];

#endif
