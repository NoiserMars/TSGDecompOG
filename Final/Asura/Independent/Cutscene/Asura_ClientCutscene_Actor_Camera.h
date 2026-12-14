#ifndef ASURA_CLIENTCUTSCENE_ACTOR_CAMERA_H
#define ASURA_CLIENTCUTSCENE_ACTOR_CAMERA_H
// The client cutscene camera actor.
#include "Asura_Cutscene_Actor_Camera.h"

// Moves the game camera to itself while it's the cutscene's active camera. The cutscene controller sets Disable while
// fast-forwarding a cutscene.
class Asura_ClientCutscene_Actor_Camera : public Asura_Cutscene_Actor_Camera {
public:
    Asura_ClientCutscene_Actor_Camera(Asura_Cutscene *pxCutscene) : Asura_Cutscene_Actor_Camera(pxCutscene) {}
    virtual void Update(float fFrameTime);
    static bool Disable;
};

#endif
