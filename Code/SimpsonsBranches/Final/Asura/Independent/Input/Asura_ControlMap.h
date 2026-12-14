#ifndef ASURA_CONTROL_MAP_H
#define ASURA_CONTROL_MAP_H

// Control maps. Each turns controller keys and axes into a list of game values via chains of mappings (axis, key,
// held key, tapped key, product of two mappings).
#include "Asura_ControlMapping.h"   // the base class

enum ASURA_CONTROLMAPPING_AXIS_MASK {
    ASURA_CONTROLMAPPING_AXIS_MASK_ALL,
    ASURA_CONTROLMAPPING_AXIS_MASK_POSITIVE,
    ASURA_CONTROLMAPPING_AXIS_MASK_NEGATIVE
};
// Maps a positive / negative controller ID pair onto a value, with response and decay times. The mask limits it to
// one half of the axis.
class Asura_ControlMapping_Axis : public Asura_ControlMapping {
public:
    Asura_ControlMapping_Axis(const unsigned int, const unsigned int, const float, const float, const float,
                              const ASURA_CONTROLMAPPING_AXIS_MASK);
    virtual ~Asura_ControlMapping_Axis() {}
    virtual void ResetValue();
    virtual void UpdateValues(bool bActive, float &fValue, float &fHUDValue);
    unsigned m_uPositiveID, m_uNegativeID;                 // 0x14, 0x18
protected:
    float m_fValueToReport, m_fResponseTime, m_fDecayTime; // 0x1C, 0x20, 0x24
    ASURA_CONTROLMAPPING_AXIS_MASK m_eSection;             // 0x28
};
// Key -> value on press or release, optionally debounced.
class Asura_ControlMapping_Key : public Asura_ControlMapping {
public:
    Asura_ControlMapping_Key(const int, const KeyHoldType, const float);
    virtual ~Asura_ControlMapping_Key() {}
    virtual void ResetValue();
    virtual void UpdateValues(bool bActive, float &rfValue, float &rfHUDValue);
protected:
    int m_iKeyID;                   // 0x14
    KeyHoldType m_eKeyHoldType;     // 0x18
    float m_fOldValue, m_fNewValue; // 0x1C, 0x20
};
// Key held for a minimum time -> value, optionally ramped up.
class Asura_ControlMapping_HoldKey : public Asura_ControlMapping {
public:
    enum RampType { NO_RAMPING, LINEAR_RAMPING, KEY_SCALED_LINEAR_RAMPING,
                    MAX_RAMP_TYPES };
    Asura_ControlMapping_HoldKey(const int, const float, const float, const RampType, const KeyHoldType);
    virtual ~Asura_ControlMapping_HoldKey() {}
    virtual void ResetValue();
    virtual void UpdateValues(bool bActive, float &fValue, float &fHUDValue);
private:
    int m_iKeyID;                           // 0x14
    float m_fMinDuration, m_fValueToReport; // 0x18, 0x1C
    KeyHoldType m_eHoldType;                // 0x20
    RampType m_eRampType;                   // 0x24
    float m_fCurrentDuration;               // 0x28
};
// N quick taps of a key -> value; max press and release time per tap.
class Asura_ControlMapping_TapKey : public Asura_ControlMapping {
public:
    enum State { INACTIVE, PRESSING, RELEASING, MAX_STATES };
    Asura_ControlMapping_TapKey(const int iKeyID, const float fMaxPressDuration, const float fScale);
    virtual ~Asura_ControlMapping_TapKey() {}
    virtual void ResetValue();
    virtual void UpdateValues(bool bActive, float &fValue, float &fHUDValue);
protected:
    int m_iKeyID;                                     // 0x14
    unsigned m_uNumTaps;                              // 0x18
    KeyHoldType m_eHoldType;                          // 0x1C
    float m_fMaxPressDuration, m_fMaxReleaseDuration; // 0x20, 0x24
    State m_eState;                                   // 0x28
    unsigned m_uCurrentNumTaps;                       // 0x2C
    float m_fCurrentDuration;                         // 0x30
};
// Combines two mappings. Reports the product of theirs as both value and HUD value.
class Asura_ControlMapping_Combination : public Asura_ControlMapping {
public:
    Asura_ControlMapping_Combination(Asura_ControlMapping *pxFirstMapping, Asura_ControlMapping *pxSecondMapping,
                                     float fScale);
    virtual ~Asura_ControlMapping_Combination();
    virtual void ResetValue();
    virtual void UpdateValues(bool bActive, float &fValue, float &fHUDValue);
    virtual void SetOwner(Asura_ControlMap *pxOwner);
private:
    Asura_ControlMapping *m_pxControlMapping1;   // 0x14
    Asura_ControlMapping *m_pxControlMapping2;   // 0x18
    float m_fValueToReport;                      // 0x1C
};
typedef char ControlCombinationSizeCheck[sizeof(Asura_ControlMapping_Combination) == 32 ? 1 : -1];

// Control values for one controller. Per value: chain of mappings, scale, current value, HUD value.
class Asura_ControlMap {
public:
    Asura_ControlMap();
    ~Asura_ControlMap();
    void CreateMappings(unsigned uNumberOfMappings);
    void DeleteMappings();
    void AddAxisMapping(unsigned uMapping, unsigned uPositiveID, unsigned uNegativeID, float fScale, float fResponseTime, float fDecayTime,
                        ASURA_CONTROLMAPPING_AXIS_MASK eSection);
    void AddKeyMapping(unsigned uMapping, int iKeyID, Asura_ControlMapping::KeyHoldType eHoldType, float fScale);
    void AddHoldKeyMapping(unsigned uMapping, int iKeyID, float fMinDuration, float fScale,
                          Asura_ControlMapping_HoldKey::RampType eRampType,
                          Asura_ControlMapping::KeyHoldType eHoldType);
    void AddTapKeyMapping(unsigned uMapping, int iKeyID, float fMaxPressDuration, float fScale);
    void AddCombinationMapping(unsigned uMapping, Asura_ControlMapping_Combination *pxMapping);
    void DeleteMapping(unsigned uMapping);
    void Activate();
    void Update();
    void Deactivate();
    float GetValue(unsigned uMapping) const;
    void ResetValues();

    unsigned m_uControllerIndex;                    // 0x00
    bool m_bActive;                                 // 0x04
    unsigned m_uNumberOfMappings;                   // 0x08
    Asura_ControlMapping **m_ppxMappings;           // 0x0C
    float *m_pfScales, *m_pfValues, *m_pfHUDValues; // 0x10, 0x14, 0x18

private:
    // Appends a mapping to the end of a value's chain; this map becomes its owner.
    void AppendMapping(unsigned index, Asura_ControlMapping *mapping) {
        Asura_ControlMapping *last = 0;
        Asura_ControlMapping *current = m_ppxMappings[index];
        while (current) {
            last = current;
            current = current->m_pxNextMapping;
        }
        mapping->SetOwner(this);
        if (!last) m_ppxMappings[index] = mapping;
        else last->m_pxNextMapping = mapping;
    }
};
// Layout checks
typedef char ControlMapSizeCheck[sizeof(Asura_ControlMap) == 28 ? 1 : -1];
typedef char ControlMappingSizeCheck[sizeof(Asura_ControlMapping) == 20 ? 1 : -1];
typedef char ControlAxisSizeCheck[sizeof(Asura_ControlMapping_Axis) == 44 ? 1 : -1];
typedef char ControlKeySizeCheck[sizeof(Asura_ControlMapping_Key) == 36 ? 1 : -1];
typedef char ControlHoldSizeCheck[sizeof(Asura_ControlMapping_HoldKey) == 44 ? 1 : -1];
typedef char ControlTapSizeCheck[sizeof(Asura_ControlMapping_TapKey) == 52 ? 1 : -1];
typedef char ControlMappingScaleOffset[(unsigned long)&((Asura_ControlMapping *)0)->m_fScale == 8 ? 1 : -1];
typedef char ControlMappingNextOffset[(unsigned long)&((Asura_ControlMapping *)0)->m_pxNextMapping == 12 ? 1 : -1];
typedef char ControlMappingOwnerOffset[(unsigned long)&((Asura_ControlMapping *)0)->m_pxOwner == 16 ? 1 : -1];
typedef char ControlMapArrayOffset[(unsigned long)&((Asura_ControlMap *)0)->m_ppxMappings == 12 ? 1 : -1];
#endif
