#ifndef ASURA_FULLSCREENSFX_SYSTEM_H
#define ASURA_FULLSCREENSFX_SYSTEM_H

// Full-screen effects: fade to / from a colour, motion blur.
// Static service; the platform draws the fade and the motion blur.
class Asura_FullScreenSFX_System {
public:
    enum FADE { FADE_NONE, FADE_TO_COLOUR, FADE_FROM_COLOUR };

    static void BeginFade(FADE eFade, float fDuration, unsigned int uColour);
    static void CancelFade();
    static void Initialise();
    static void Render_Early();
    static void Render_Late();
    static void Render2DEffects();
    static void Reset();
    static void Shutdown();
    static void Update();
private:
    static void Platform_RenderFade(unsigned int uColour);
    static void Platform_InitialiseMotionBlur();
    static void Platform_RenderMotionBlur(unsigned char ucAmount);
};

#endif
