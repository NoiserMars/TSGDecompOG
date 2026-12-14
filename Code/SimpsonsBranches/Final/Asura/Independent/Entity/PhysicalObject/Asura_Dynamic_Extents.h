#ifndef ASURA_DYNAMIC_EXTENTS_H
#define ASURA_DYNAMIC_EXTENTS_H

// Collision object used for a moving object's extents.
class Asura_Collision_Object;

// Static extents service. GetCollisionObject tries the project's handler, then the shape (by hash), then the entity's
// skin (by GUID), and falls back to a default box.
class Asura_Dynamic_Extents {
public:
    static const Asura_Collision_Object *GetCollisionObject(int iIndex, unsigned int uShapeHash, unsigned int uGuid);
    static void SetExtentsHandler(const Asura_Collision_Object *(*pfnHandler)(int, unsigned int, unsigned int));
private:
    static const Asura_Collision_Object *(*s_pfnProjectHandler)(int, unsigned int, unsigned int);
protected:
    static inline const Asura_Collision_Object *GetCollisionObjectForShape(const unsigned int uShapeHash);
    static inline const Asura_Collision_Object *GetCollisionObjectForEntity(const unsigned int uGuid);
};

#endif
