#ifndef ASURA_PHYSICS_FORCEFIELD_H
#define ASURA_PHYSICS_FORCEFIELD_H

// Base of every physics force field (e.g. the conveyor): GUID, destroyed and active flags. All force fields live in
// one hashed list and are updated or reset together.
class Asura_Physics_ForceField {
public:
    Asura_Physics_ForceField();
    virtual ~Asura_Physics_ForceField();
    virtual void Update() = 0;
    virtual void DebugRender() = 0;
    static void UpdateAll();
    static void ResetAll();
    // Force-field list key.
    unsigned int GetGuid() const { return m_uGuid; }
    void SetActive(bool bActive) { m_bIsActive = bActive; }

    unsigned int m_uGuid;                           // 0x4
private:
    unsigned int m_bIsDestroyed : 1;                // 0x8 bit 0
    unsigned int m_bIsActive : 1;                   // 0x8 bit 1
};
typedef char AsuraPhysicsForceFieldSize[sizeof(Asura_Physics_ForceField) == 12 ? 1 : -1];

#endif
