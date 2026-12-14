#ifndef ASURA_GUIMENU_AUDIO_H
#define ASURA_GUIMENU_AUDIO_H

// Sound event played for each kind of menu action.

class Asura_Chunk_Stream;

// Menu actions that play a sound:
// 0 navigation that found an exit; 1 accept (button, check box click, slider or text box activation, movie select);
// 2 back / cancel; 3 value change (check box toggle, carousel move); 4 failure (no exit, end of a carousel);
// 5 the menu page's cursor navigation.
enum Asura_GUIMenu_Audio_Type {
    ASURA_GUIMENU_AUDIO_TYPE_ON_NAVIGATE = 0,
    ASURA_GUIMENU_AUDIO_TYPE_ON_ACCEPT = 1,
    ASURA_GUIMENU_AUDIO_TYPE_ON_CANCEL = 2,
    ASURA_GUIMENU_AUDIO_TYPE_ON_VALUE_CHANGE = 3,
    ASURA_GUIMENU_AUDIO_TYPE_FAILURE = 4,
    ASURA_GUIMENU_AUDIO_TYPE_ON_CURSOR_NAVIGATE = 5,
    ASURA_GUIMENU_AUDIO_TYPE_END_OF_LIST = 6
};

// Static menu-audio service, one sound-event hash per action read from the menu chunk.
class Asura_GUIMenu_Audio {
public:
    static void Initialise();
    static void Shutdown();
    static void Play(Asura_GUIMenu_Audio_Type eType);
    static void ReadFromChunkStream(Asura_Chunk_Stream &xStream);

private:
    static unsigned int s_uSoundEventHash[6];
    static bool s_bDataChanged;
};

#endif
