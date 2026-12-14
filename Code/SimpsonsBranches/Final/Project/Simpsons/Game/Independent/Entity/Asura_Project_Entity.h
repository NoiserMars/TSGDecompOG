#ifndef ASURA_PROJECT_ENTITY_H
#define ASURA_PROJECT_ENTITY_H

class Asura_Message;
class Asura_Vector_3;
class Asura_Quat;
class Asura_ServerEntity_PhysicalObject;
class Asura_ServerNode_GamesceneAttractor;

// Project entity services: send a message to a meta GUID, teleport a server entity, attract an entity to a
// gamescene attractor, send an attraction pulse. Three of these get installed as engine hooks at start-up.
class Simp_Entity_System {
public:
    static bool DeliverMessageToMetaGUID(const Asura_Message *pxMsg);
    static bool TeleportServerEntity(const unsigned int uGuidToTeleport, const Asura_Vector_3 &xPosition,
                                     const Asura_Quat &xOrientation);
    static void AttractServerEntity(const Asura_ServerEntity_PhysicalObject *pxPhysicalObject,
                                    const Asura_ServerNode_GamesceneAttractor *pxAttractor);
    static bool SendAttractionPulseToMetaGUID(const unsigned int uGuidToAttract,
                                              const Asura_ServerNode_GamesceneAttractor *pxAttractor);
};

#endif
