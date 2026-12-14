#ifndef ASURA_SKYBOX_H
#define ASURA_SKYBOX_H

#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Shape_Instance.h"
#include "Asura_List.h"
//-----------------------------------------------------------------------------
// Purpose: Skybox. Face textures, colours, Y-axis rotation, clouds, skybox object list.
//-----------------------------------------------------------------------------
class Asura_String;

class Asura_Skybox {
public:
    // Texture slots: six box faces, two cloud layers.
    enum ASURA_SKYBOX_TEXTURES {
        ASURA_SKYBOX_DN = 0,
        ASURA_SKYBOX_FR = 1,
        ASURA_SKYBOX_BK = 2,
        ASURA_SKYBOX_LF = 3,
        ASURA_SKYBOX_RT = 4,
        ASURA_SKYBOX_UP = 5,
        ASURA_SKYBOX_FRACTALSKY = 6,
        ASURA_SKYBOX_FRACTALSKY_2 = 7,
        ASURA_SKYBOX_NUM_TEXTURES = 8
    };

    // Skybox object. Pos, orientation, shape or skin + anim, full-bright flag. Owns its shape instance.
    struct SkyboxObject {
    public:
        SkyboxObject() : m_pxShapeInst(0) {}
        ~SkyboxObject() { delete m_pxShapeInst; }

        Asura_Vector_3 m_xPosition;                 // 0x00
        Asura_Matrix_3x3 m_xOrientation;            // 0x0C
        int m_iAnimFlags;                           // 0x30
        unsigned int m_uShapeOrSkinID;              // 0x34
        unsigned int m_uAnimID;                     // 0x38
        Asura_Shape_Instance *m_pxShapeInst;        // 0x3C
        union {                                     // 0x40
            unsigned int m_uFlags;
            struct {
                unsigned int m_bFullBright : 1;
            };
        };
    };

    static void SetTexture(const char *szName, int iFace);
    static void SetOrientationAroundYAxis(float fAngle);
    static void SetColours(float fRed, float fGreen, float fBlue);
    static void SetObjectColours(float fRed, float fGreen, float fBlue);
    static void SetBackTextureIsFrontUpsideDown(bool bUpsideDown);
    static void SetRightTextureIsLeftUpsideDown(bool bUpsideDown);
    static bool s_bDrawClouds;
    static Asura_List<SkyboxObject> s_xSkyboxObjects;
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void Render();
    static void ClearSkyboxObjectList();
private:
    // Clears texture names and the object list, requests a new render setup. Reset also resets the platform.
    static void ResetInternal(bool bCallPlatformReset);
    static void Platform_DoRenderSetup();
    static void Platform_Reset();
    static void Platform_Initialise();
    static void Platform_Render();
    static void Platform_Shutdown();
    static bool Platform_ShouldModifyFogForSkyboxObjects();

    // Read by the Wii renderer: face textures, rotation, upside-down flags.
    friend class Asura_Wii_Skybox;

    static Asura_String s_axTextureName[8];
    static float s_fOrientationAroundYAxis;
    static float s_fRed;
    static float s_fGreen;
    static float s_fBlue;
    static float s_fObjectRed;
    static float s_fObjectGreen;
    static float s_fObjectBlue;
    static bool s_bUseSecondClouds;
    static bool s_bBackTextureIsFrontUpsideDown;
    static bool s_bRightTextureIsLeftUpsideDown;
    static bool s_bShouldRenderSkyboxObjects;
};
typedef char SkyboxObjectSize[sizeof(Asura_Skybox::SkyboxObject) == 68 ? 1 : -1];

#endif
