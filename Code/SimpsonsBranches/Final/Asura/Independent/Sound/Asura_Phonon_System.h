#ifndef ASURA_PHONON_SYSTEM_H
#define ASURA_PHONON_SYSTEM_H

class Asura_Phonon_Handler;
class Asura_Phonon;

//-----------------------------------------------------------------------------
// Purpose: Phonon system (static service).
//-----------------------------------------------------------------------------
// Phonon handler, next phonon GUID, number playing; silences them all; has a switch that disables phonons.
class Asura_Phonon_System {
    friend class Asura_Phonon_Handler;
public:
    static Asura_Phonon_Handler s_xHandler;
    static unsigned int s_uNextGuid;
private:
    static unsigned int s_uNumPlayingPhonons;
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Silence();
    // Recounts the playing phonons and updates every phonon; defined in Asura_Phonon.h.
    static void Update();
    static bool s_bDisablePhonons;
    // Defined in Asura_Phonon.h, with the handler.
    static Asura_Phonon *GetPhonon(unsigned int uGuid);
};

#endif
