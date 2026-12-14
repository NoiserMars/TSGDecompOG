#ifndef ASURA_PHYSICS_BROADPHASE_H
#define ASURA_PHYSICS_BROADPHASE_H

// Asura_Physics_Broadphase.h (October 24, 2026, batch as198): the original header name (prototype file tables; the
// inline accessors below carry its lines). Asura_Physics_Broadphase_Entry: prototype DIE 0xb50d1 (8 bytes: the instance,
// the next entry); GetInstance (lines 79..80) and GetNextEntry (84..85) are inlines (prototype WEAK 0x8010076c /
// 0x801009f8; retail WEAK 0x801219a0 / 0x80121bf0: one lwz). Asura_Physics_Broadphase_Query: prototype DIE 0xb5089
// (4 bytes: the first entry); constructor (prototype line 59; retail GLOBAL 0x800ff730 stores 0), destructor (retail
// 0x800ff740 frees the entry chain), MakeQuery (prototype line 86, parameter names from DIE: xBroadphaseAABB,
// bTestAgainstStatics, bTestAgainstExternalControl, bTestAgainstActors, bTestAgainstDynamics; retail 0x800ff7d0),
// MakeQuery_StandardActorMovement (retail 0x801000e0; AvP signature) and GetFirstEntry (line 58, an inline; retail WEAK
// 0x80121990).
// RECOVERY DEBT: the AvP members Reset, AddEntry, Entry::Create / Destroy and the Entry's constructor / destructor wait
// for their owner Asura_Physics_Broadphase.cpp (not reconstructed; MakeQuery and the destructor inline them); the
// broadphase system class (Asura_Physics_Broadphase_System) declared in the same original header.
// November 9, 2026 (debt pass S1, DEC-2): MakeQuery_StandardActorMovement's parameter names are the AvP PDB's
// procedure record's (xBroadphaseAABB, bTestAgainstExternalControl, bTestAgainstActors, bTestAgainstDynamics; same
// signature, and the same names as the prototype DIE's MakeQuery). (debt pass S5): the AvP class records
// Asura_Physics_Broadphase_Query (4 bytes, m_pxFirstEntry) and _Entry (8 bytes, m_pxInstance, m_pxNextEntry) with this
// layout; its Reset / AddEntry / Create / Destroy have no TSG symbol (inlined in the owner's bodies).
class Asura_Bounding_Box;
class Asura_Physics_RigidBodyInstance;

class Asura_Physics_Broadphase_Entry {                    // DIE 0xb50d1
public:
    static inline Asura_Physics_Broadphase_Entry *Create(Asura_Physics_RigidBodyInstance *pxInstance,
                                                         Asura_Physics_Broadphase_Entry *pxNextEntry);
    static inline void Destroy(const Asura_Physics_Broadphase_Entry *pxEntry);
    Asura_Physics_RigidBodyInstance *GetInstance() const { return m_pxInstance; }
    const Asura_Physics_Broadphase_Entry *GetNextEntry() const { return m_pxNextEntry; }

private:
    Asura_Physics_Broadphase_Entry() {}
    ~Asura_Physics_Broadphase_Entry() {}

    Asura_Physics_RigidBodyInstance *m_pxInstance;                      // +0
    Asura_Physics_Broadphase_Entry *m_pxNextEntry;                      // +4
};
typedef char AsuraPhysicsBroadphaseEntrySize[sizeof(Asura_Physics_Broadphase_Entry) == 8 ? 1 : -1];

class Asura_Physics_Broadphase_Query {                    // DIE 0xb5089
public:
    Asura_Physics_Broadphase_Query();
    ~Asura_Physics_Broadphase_Query();
    void Reset();
    void MakeQuery(const Asura_Bounding_Box &xBroadphaseAABB, bool bTestAgainstStatics, bool bTestAgainstExternalControl,
                   bool bTestAgainstActors, bool bTestAgainstDynamics);
    void MakeQuery_StandardActorMovement(const Asura_Bounding_Box &xBroadphaseAABB, bool bTestAgainstExternalControl,
                                         bool bTestAgainstActors, bool bTestAgainstDynamics);
    const Asura_Physics_Broadphase_Entry *GetFirstEntry() const { return m_pxFirstEntry; }
    void AddEntry(Asura_Physics_RigidBodyInstance *pxInstance);

private:
    Asura_Physics_Broadphase_Entry *m_pxFirstEntry;                     // +0
};
typedef char AsuraPhysicsBroadphaseQuerySize[sizeof(Asura_Physics_Broadphase_Query) == 4 ? 1 : -1];

class Asura_OBB;

// Broadphase: static and dynamic bodies sorted by bounding box.
class Asura_Physics_Broadphase_System {
public:
    static void Reset();
    static void ResetStaticBroadphase();
    static void ResetDynamicBroadphase();
    static void AddObjectToStaticBroadphase(Asura_Physics_RigidBodyInstance *pxInstance, const bool bMakePairings,
                                            const bool bRememberObject);
    static void AddObjectToDynamicBroadphase(Asura_Physics_RigidBodyInstance *pxInstance, const bool bMakePairings,
                                             const bool bRememberObject);
    static bool DoesOBBIntersectStaticObjects(const Asura_OBB &xOBB, int iHandleOfObjectToIgnore);
    static bool DoesOBBIntersectDynamicObjects(const Asura_OBB &xOBB, int iHandleOfObjectToIgnore);
};

#endif
