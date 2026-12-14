// Input system: registered controllers, plus key, debounced-key and axis queries on them. GetAxisValue = first key's
// value minus the second's.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Controller.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Controller *Asura_Input::m_apxControllers[4];
bool Asura_Input::s_bAnyKeyPressedEvaluated;
bool Asura_Input::s_bDebouncedAnyKeyPressedHasBeenEvaluated;

void Asura_Input::Initialise()
{
    Platform_Initialise();
}

void Asura_Input::Shutdown()
{
    Platform_Shutdown();
}

void Asura_Input::Update()
{
    s_bAnyKeyPressedEvaluated = false;
    s_bDebouncedAnyKeyPressedHasBeenEvaluated = false;
    for (unsigned int uController = 0; uController < 4; ++uController) {
        Asura_Controller *pxController = m_apxControllers[uController];
        if (pxController)
            pxController->Update();
    }
    Platform_Update();
}

void Asura_Input::RegisterController(unsigned int uIndex, Asura_Controller *pxController)
{
    m_apxControllers[uIndex] = pxController;
}

void Asura_Input::UnregisterController(unsigned int uIndex)
{
    m_apxControllers[uIndex] = 0;
}

Asura_Controller *Asura_Input::GetController(unsigned int uIndex)
{
    if (uIndex < 4)
        return m_apxControllers[uIndex];
    return 0;
}

bool Asura_Input::DebouncedHasAnyKeyBeenPressed()
{
    for (unsigned int uController = 0; uController < 4; ++uController) {
        if (m_apxControllers[uController]->DebouncedHasAnyKeyBeenPressed())
            return true;
    }
    return false;
}

bool Asura_Input::IsKeyPressed(unsigned int uController, unsigned int uKey)
{
    Asura_Controller *pxController = m_apxControllers[uController];
    if (pxController)
        return pxController->KeyPressed(uKey);
    return false;
}

bool Asura_Input::IsDebouncedKeyPressed(unsigned int uController, unsigned int uKey)
{
    Asura_Controller *pxController = m_apxControllers[uController];
    if (pxController)
        return pxController->DebouncedKey(uKey);
    return false;
}

float Asura_Input::GetKeyValue(unsigned int uController, unsigned int uKey)
{
    Asura_Controller *pxController = m_apxControllers[uController];
    if (pxController)
        return pxController->GetKey(uKey);
    return 0.0f;
}

float Asura_Input::GetAxisValue(unsigned int uController, unsigned int uPositiveKey, unsigned int uNegativeKey)
{
    Asura_Controller *pxController = m_apxControllers[uController];
    if (pxController)
        return pxController->GetKey(uPositiveKey) - pxController->GetKey(uNegativeKey);
    return 0.0f;
}
