#ifndef SIMP_SERVERENTITY_HANDOFBUDDHAPORT_H
#define SIMP_SERVERENTITY_HANDOFBUDDHAPORT_H
#include "Simp_ServerEntity_Interactive.h"

// Hand of Buddha port. An interactive object Lisa uses to start the Hand of Buddha.
// Remembers which Lisa is using it.
class Simp_ServerEntity_HandOfBuddhaPort : public Simp_ServerEntity_Interactive {
public:
    Simp_ServerEntity_HandOfBuddhaPort(unsigned int uGuid);
    virtual ~Simp_ServerEntity_HandOfBuddhaPort();
    virtual void Use(Simp_ServerEntity_Actor *pxUser);
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMessage);

    unsigned int m_uLisaUser;                                                          // 0xC0 the Lisa using the port, 999 for none
};
typedef char SimpServerHoBPortLisaUserOffset[(unsigned)&((Simp_ServerEntity_HandOfBuddhaPort *)0)->m_uLisaUser == 192 ? 1 : -1];

#endif
