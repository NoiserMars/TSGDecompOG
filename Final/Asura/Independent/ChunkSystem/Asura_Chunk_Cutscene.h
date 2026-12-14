#ifndef ASURA_CHUNK_CUTSCENE_H
#define ASURA_CHUNK_CUTSCENE_H

// The cutscene chunks: the cutscene, its actors, their tracks, events and attachments.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header
#include "Asura_Vector_3.h"

class Asura_Cutscene;
class Asura_Cutscene_Actor;

class Asura_Chunk_Cutscene : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle);

    // The cutscene being loaded and the next actor and event slots to fill.
    static Asura_Cutscene *CurrentCutscene;
    static int NextActorIndex;
    static int NextEventIndex;

    int NumberOfActors;
    int NumberOfEvents;
    Asura_Vector_3 Position;
};

class Asura_Chunk_Actor : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle);

    // The actor being loaded and the next track slot to fill.
    static Asura_Cutscene_Actor *CurrentActor;
    static int NextTrackIndex;

    int Type;
    int NumberOfTracks;
};

class Asura_Chunk_CutsceneTrack : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle);

    int NumberOfPoints;
};

class Asura_Chunk_CutsceneEvent : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle);

    int Type;
    float TriggerTime;
};

class Asura_Chunk_CutsceneAttachment : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle);

    int m_iType;
};

#endif
