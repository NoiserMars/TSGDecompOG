// Full-screen effects (colour fades). Fade to the colour: holds at full alpha when done. Fade from the colour: stops
// when done. The fade colour keeps its RGB and takes the faded alpha (rounded).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Timers.h"
#include "Asura_Glow_System.h"
#include "Asura_RGBA_Packing.h"   // RoundToInt
#include "Asura_FullScreenSFX_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static Asura_FullScreenSFX_System::FADE g_eFadeType;
static float g_fFadeDuration;
static float g_fRemainingFadeTime;
static float g_fOriginalFadeAlpha;
static unsigned int g_uCurFadeColour;
static bool g_bGlowEnabled;
static bool g_bMotionBlurEnabled;
static unsigned char g_uMotionBlurAlpha;

static void UpdateFade();

void Asura_FullScreenSFX_System::BeginFade(FADE eFade, float fDuration, unsigned int uColour)
{
    g_eFadeType = eFade;
    g_fFadeDuration = fDuration;
    g_fRemainingFadeTime = fDuration;
    g_fOriginalFadeAlpha = (float)(uColour >> 24);
    g_uCurFadeColour = uColour;
    if (eFade == FADE_TO_COLOUR)
        g_uCurFadeColour = uColour & 0x00FFFFFF;
}

void Asura_FullScreenSFX_System::CancelFade()
{
    g_eFadeType = FADE_NONE;
}

void Asura_FullScreenSFX_System::Initialise()
{
    Reset();
    Asura_Glow_System::Initialise();
    Platform_InitialiseMotionBlur();
}

void Asura_FullScreenSFX_System::Render_Early()
{
    if (g_bGlowEnabled)
        Asura_Glow_System::Render();
}

void Asura_FullScreenSFX_System::Render_Late()
{
    if (g_bMotionBlurEnabled)
        Platform_RenderMotionBlur(g_uMotionBlurAlpha);
}

void Asura_FullScreenSFX_System::Render2DEffects()
{
    if (g_eFadeType != FADE_NONE)
        Platform_RenderFade(g_uCurFadeColour);
}

void Asura_FullScreenSFX_System::Reset()
{
    g_eFadeType = FADE_NONE;
    Asura_Glow_System::Reset();
}

void Asura_FullScreenSFX_System::Shutdown()
{
    Reset();
    Asura_Glow_System::Shutdown();
}

void Asura_FullScreenSFX_System::Update()
{
    UpdateFade();
}

static void UpdateFade()
{
    if (g_eFadeType != Asura_FullScreenSFX_System::FADE_NONE) {
        g_fRemainingFadeTime -= Asura_Timers::GetGameTimeSlice();
        if (g_fRemainingFadeTime <= 0.0f) {
            switch (g_eFadeType) {
            case Asura_FullScreenSFX_System::FADE_TO_COLOUR:
                g_fRemainingFadeTime = 0.0f;
                break;
            case Asura_FullScreenSFX_System::FADE_FROM_COLOUR:
                g_eFadeType = Asura_FullScreenSFX_System::FADE_NONE;
                return;
            }
        }
        float fAlpha;
        g_uCurFadeColour &= 0x00FFFFFF;
        if (g_fFadeDuration != 0.0f) {
            if (g_eFadeType != Asura_FullScreenSFX_System::FADE_FROM_COLOUR)
                fAlpha = 1.0f - g_fRemainingFadeTime / g_fFadeDuration;
            else
                fAlpha = g_fRemainingFadeTime / g_fFadeDuration;
        } else {
            if (g_eFadeType == Asura_FullScreenSFX_System::FADE_FROM_COLOUR)
                fAlpha = 0.0f;
            else
                fAlpha = 1.0f;
        }
        g_uCurFadeColour |= RoundToInt(fAlpha * g_fOriginalFadeAlpha) << 24;
    }
}
