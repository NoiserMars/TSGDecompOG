#ifndef ASURA_CONTROLMAPPING_H
#define ASURA_CONTROLMAPPING_H

// Control mapping base. Derived mappings live in Asura_ControlMap.h.
class Asura_ControlMap;
// One link in a control value's mapping chain: enabled flag, scale, next mapping, owning control map. Deleting a
// mapping deletes the rest of the chain.
class Asura_ControlMapping {
public:
    enum KeyHoldType { ON_PRESS, ON_RELEASE, ON_DEBOUNCED_PRESS,
                       ON_DEBOUNCED_RELEASE, MAX_KEY_HOLD_TYPES };
    Asura_ControlMapping(float fScale) : m_bEnabled(false), m_fScale(fScale), m_pxNextMapping(0), m_pxOwner(0) {}
    virtual ~Asura_ControlMapping() { delete m_pxNextMapping; }
    virtual void ResetValue() = 0;
    virtual void UpdateValues(bool active, float &value, float &hudValue) = 0;
    virtual void SetOwner(Asura_ControlMap *owner);
    bool m_bEnabled;                       // 0x04
    float m_fScale;                        // 0x08
    Asura_ControlMapping *m_pxNextMapping; // 0x0C
    Asura_ControlMap *m_pxOwner;           // 0x10
};

#endif
