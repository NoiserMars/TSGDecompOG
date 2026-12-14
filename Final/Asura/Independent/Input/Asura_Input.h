#ifndef ASURA_INPUT_H
#define ASURA_INPUT_H

class Asura_Controller;

//-----------------------------------------------------------------------------
// Purpose: Input service (static class) over the four registered controllers.
//-----------------------------------------------------------------------------
// Key queries: pressed, debounced, analogue values and axes.
class Asura_Input {
public:
    static void Initialise();
    static void Shutdown();
    static void Update();
    static void RegisterController(unsigned int uIndex, Asura_Controller *pxController);
    static void UnregisterController(unsigned int uIndex);
    static Asura_Controller *GetController(unsigned int uIndex);
    static bool IsKeyPressed(unsigned int uController, unsigned int uKey);
    static bool IsDebouncedKeyPressed(unsigned int uController, unsigned int uKey);
    static float GetKeyValue(unsigned int uController, unsigned int uKey);
    static float GetAxisValue(unsigned int uController, unsigned int uPositiveKey, unsigned int uNegativeKey);
    static void Platform_Initialise();
    static void Platform_Shutdown();
    static void Platform_Update();
    static unsigned int Platform_GetNumConnectedControllers();
    static bool DebouncedHasAnyKeyBeenPressed();
    static unsigned int GetNumConnectedControllers() { return Platform_GetNumConnectedControllers(); }

    static Asura_Controller *m_apxControllers[4];
    // Cleared by Update.
    static bool s_bAnyKeyPressedEvaluated;
    static bool s_bDebouncedAnyKeyPressedHasBeenEvaluated;
};

#endif
