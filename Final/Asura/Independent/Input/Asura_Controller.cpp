// Controller. Copies the key states each update before the platform update; answers whether any key has been pressed.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Controller.h"
#include "Asura_Mem.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Controller::Update()
{
    memcpy(m_pfPreviousKeys, m_pfCurrentKeys, m_uNumKeys * sizeof(float));
    Platform_Update();
}

bool Asura_Controller::HasAnyKeyBeenPressed() const
{
    for (unsigned int uKey = 0; uKey < m_uNumKeys; ++uKey) {
        if (m_pfCurrentKeys[uKey] > 0.0f)
            return true;
    }
    return false;
}

bool Asura_Controller::DebouncedHasAnyKeyBeenPressed() const
{
    for (unsigned int uKey = 0; uKey < m_uNumKeys; ++uKey) {
        if (m_pfCurrentKeys[uKey] > 0.0f && !(m_pfPreviousKeys[uKey] > 0.0f))
            return true;
    }
    return false;
}
