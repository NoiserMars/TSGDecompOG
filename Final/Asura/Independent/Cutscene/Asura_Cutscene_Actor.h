#ifndef ASURA_CUTSCENE_ACTOR_H
#define ASURA_CUTSCENE_ACTOR_H

// Cutscene actors only the actor allocator makes: camera target and shape actor.
#include "Asura_Cutscene.h"
#include "Simp_Cutscene.h"
#include "Asura_Cutscene_Actor_Camera.h"
#include "Asura_ClientCutscene_Actor_Camera.h"
#include "Asura_Shape_Instance.h"

// Point a cutscene camera can look at. Only follows its tracks.
class Asura_Cutscene_Actor_CameraTarget : public Asura_Cutscene_Actor {
public:
    Asura_Cutscene_Actor_CameraTarget(Asura_Cutscene *pxCutscene) : Asura_Cutscene_Actor(pxCutscene, ACAT_CameraTarget) {}
};

// Cutscene actor drawn as a shape: shape hash plus flags (bit 0: no shadow).
class Asura_Cutscene_Actor_Shape : public Asura_Cutscene_Actor {
public:
    Asura_Cutscene_Actor_Shape(Asura_Cutscene *pxCutscene)
        : Asura_Cutscene_Actor(pxCutscene, ACAT_Shape), m_uShapeHash(0), m_uShapeFlags(1) {}
    virtual void Update(float fFrameTime);
    virtual int GetChunkSize();
    virtual void SaveToChunk(char *&pcChunkBuffer);
    virtual void LoadFromChunk(Asura_Chunk_Actor *pxChunk, int iFileHandle);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    unsigned int m_uShapeHash;     // 0x70
    unsigned int m_uShapeFlags;    // 0x74
};

// Client shape actor, a shape instance placed at the actor.
class Asura_ClientCutscene_Actor_Shape : public Asura_Cutscene_Actor_Shape {
public:
    Asura_ClientCutscene_Actor_Shape(Asura_Cutscene *pxCutscene) : Asura_Cutscene_Actor_Shape(pxCutscene) {}
    virtual void Initialise();
    virtual void Render();
    virtual void RenderShadow();

    Asura_Shape_Instance m_xShapeInstance;    // 0x78
};

typedef char AsuraCutsceneActorShapeSize[sizeof(Asura_Cutscene_Actor_Shape) == 120 ? 1 : -1];
typedef char AsuraClientCutsceneActorShapeSize[sizeof(Asura_ClientCutscene_Actor_Shape) == 272 ? 1 : -1];
typedef char AsuraCutsceneActorCameraSize[sizeof(Asura_Cutscene_Actor_Camera) == 180 ? 1 : -1];

#endif
