#ifndef SIMP_STATICMESSAGE_SYSTEM_H
#define SIMP_STATICMESSAGE_SYSTEM_H

// Game-side static-message filter.
#include "Asura_StaticMessage.h"

// Decides which static messages get through.
class Simp_StaticMessage_System {
public:
    static bool MessageFilterCallback(const Asura_StaticMessage *pxMessage);
};

#endif
