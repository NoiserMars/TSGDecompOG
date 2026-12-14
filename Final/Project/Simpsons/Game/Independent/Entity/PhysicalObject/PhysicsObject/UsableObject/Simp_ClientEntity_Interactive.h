#ifndef SIMP_CLIENTENTITY_INTERACTIVE_H
#define SIMP_CLIENTENTITY_INTERACTIVE_H

#include "Simp_ClientEntity_UsableObject.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"

class Simp_MsgData_Interactive_ClientUpdate;

// Client-side interactive object: a usable object operated in place. One anim per player character, plus the
// pos/orientation the user stands at.
class Simp_ClientEntity_Interactive : public Simp_ClientEntity_UsableObject {
public:
    Simp_ClientEntity_Interactive();
    virtual ~Simp_ClientEntity_Interactive();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
    virtual unsigned int GetUseAnimID(const Simp_ClientEntity_Actor *) const { return 0; }
    void ProcessInteractiveUpdate(const Simp_MsgData_Interactive_ClientUpdate *pxMsgData, float fServerTime);
    // Interact animation for the given actor.
    unsigned int GetInteractAnimHash(const Simp_ClientEntity_Actor *pxActor) const;

    static void Create(const Asura_Message *pxMsg);

    static Asura_Hashed_List<Simp_ClientEntity_Interactive> s_xList;
    unsigned int m_auPlayerAnimHashes[5];                                // 0x20 one interact animation per player character
    Asura_Vector_3 m_xOriginPos;                                         // 0x34 where the user stands
    Asura_Matrix_3x3 m_xOriginOri;                                       // 0x40 which way the user faces
};
// Layout checks
typedef char SimpClientInteractiveOrigin[(unsigned)&((Simp_ClientEntity_Interactive *)0)->m_xOriginPos == 52 ? 1 : -1];
typedef char SimpClientInteractiveOri[(unsigned)&((Simp_ClientEntity_Interactive *)0)->m_xOriginOri == 64 ? 1 : -1];

#endif
