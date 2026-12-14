#ifndef ASURA_CONTROLLER_H
#define ASURA_CONTROLLER_H
// Controller base, one input device's current and previous key values.
#include "Asura_Input.h"

//-----------------------------------------------------------------------------
// Purpose: One registered controller.
//-----------------------------------------------------------------------------
// Each key has a current and previous value. Out-of-range keys read 0; above 0 is pressed, and a debounced press is
// one that wasn't pressed the frame before.
class Asura_Controller {
public:
    Asura_Controller(unsigned uControllerIndex, unsigned uNumKeys)
        : m_uControllerIndex(uControllerIndex), m_uNumKeys(uNumKeys)
    {
        m_pfCurrentKeys = new float[uNumKeys];
        m_pfPreviousKeys = new float[uNumKeys];
        Asura_Input::RegisterController(m_uControllerIndex, this);
    }
    virtual ~Asura_Controller()
    {
        delete[] m_pfCurrentKeys;
        delete[] m_pfPreviousKeys;
        Asura_Input::UnregisterController(m_uControllerIndex);
    }
    virtual bool HasAnyKeyBeenPressed() const;
    virtual bool DebouncedHasAnyKeyBeenPressed() const;
    virtual void Platform_Update() {}
    void Update();

    unsigned m_uControllerIndex; // 0x04
    unsigned m_uNumKeys;         // 0x08
    float *m_pfCurrentKeys;      // 0x0C
    float *m_pfPreviousKeys;     // 0x10

    float GetKey(unsigned key) const {
        return key < m_uNumKeys ? m_pfCurrentKeys[key] : 0.0f;
    }
    float GetPreviousKey(unsigned key) const {
        return key < m_uNumKeys ? m_pfPreviousKeys[key] : 0.0f;
    }
    bool KeyPressed(unsigned key) const { return GetKey(key) > 0.0f; }
    bool PreviousKeyPressed(unsigned key) const { return GetPreviousKey(key) > 0.0f; }
    bool DebouncedKey(unsigned key) const {
        return KeyPressed(key) && !PreviousKeyPressed(key);
    }
};
typedef char WiiInputBaseSizeCheck[sizeof(Asura_Controller) == 20 ? 1 : -1];

#endif
