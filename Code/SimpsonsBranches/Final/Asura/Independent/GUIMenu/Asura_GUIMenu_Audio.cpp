// GUI menu audio. Sounds play at the current camera's position, full volume. A chunk may carry more hashes than are
// kept; the first six are used.
#include "Asura_MemoryManagement_System.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Camera.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Asura_GUIMenu_Audio::s_uSoundEventHash[6];
bool Asura_GUIMenu_Audio::s_bDataChanged;

void Asura_GUIMenu_Audio::Initialise()
{
    for (int i = 0; i < 6; i++)
        s_uSoundEventHash[i] = 0;
    s_bDataChanged = false;
}

void Asura_GUIMenu_Audio::Shutdown()
{
}

void Asura_GUIMenu_Audio::Play(Asura_GUIMenu_Audio_Type eType)
{
    if (eType < ASURA_GUIMENU_AUDIO_TYPE_END_OF_LIST && s_uSoundEventHash[eType]) {
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(s_uSoundEventHash[eType]);
        if (pxEvent) {
            Asura_Vector_3 xPos = Asura_Camera::GetPosition();
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, &xPos, 1.0f);
        }
    }
}

void Asura_GUIMenu_Audio::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int u;
    unsigned int uItemCount = 0;
    unsigned int uTemp;
    xStream >> uItemCount;
    for (u = 0; u < uItemCount; u++) {
        xStream >> uTemp;
        if (u < 6)
            s_uSoundEventHash[u] = uTemp;
    }
}
