#ifndef ASURA_WII_SKYBOX_H
#define ASURA_WII_SKYBOX_H

#include "Asura_Vector_3.h"

// Wii skybox renderer behind Asura_Skybox's platform hooks. DoRenderSetup loads the six face textures and rotates
// the eight cube corners about Y; Render draws the textured faces around every active camera.
class Asura_Wii_Skybox {
public:
    static void DoRenderSetup();
    static void Render();

    static int s_aiSkyBoxTextureIndex[6];
    static Asura_Vector_3 s_axVertices[8];
};

#endif
