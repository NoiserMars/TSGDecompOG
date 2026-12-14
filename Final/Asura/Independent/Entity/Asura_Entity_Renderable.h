#ifndef ASURA_ENTITY_RENDERABLE_H
#define ASURA_ENTITY_RENDERABLE_H

// Client entity and renderable entity, the client-side bases of everything drawn.
#include "Asura_Entity.h"
#include "Asura_StreamValueViews.h"
template <class T> class Asura_Classified_List;
template <class T> class Asura_Combined_List;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;

//-----------------------------------------------------------------------------
// Purpose: Base of every client entity.
//-----------------------------------------------------------------------------
// Kept in a combined list (found by GUID); the ones that need updating are also in the updateable list.
class Asura_Entity_Client : public virtual Asura_Entity {
    static Asura_Combined_List<Asura_Entity_Client> s_xList;
public:
    static Asura_Classified_List<Asura_Entity_Client> s_xUpdateableList;
    static Asura_Entity_Client *FindEntity(unsigned int guid);
    static Asura_Entity_Client *FindObject(unsigned int uGuid, bool bIncludeDestroyed);
    static Asura_Classified_List<Asura_Entity_Client> *GetList();
    static void DestroyAllEntities();
    static bool HasRecentlyBeenDestroyed(unsigned int uGuid);
    Asura_Entity_Client();
    Asura_Entity_Client(unsigned int uGuid);
    void AddToUpdateableList();
    void RemoveFromUpdateableList(const bool bRemoveFromList);
    virtual ~Asura_Entity_Client();
    virtual void SetAsDestroyed();
};

// Drawn client entity. Current pos, orientation, velocity and angular velocity, server time of the last reported
// pos, movement flags, and the reasons it's invisible.
class Asura_Entity_Renderable : public Asura_Entity_Client {
    // The entity system renders the entities.
    friend class Asura_Entity_System;
public:
    static Asura_Classified_List<Asura_Entity_Renderable> *GetRenderableList();
    static Asura_Classified_List<Asura_Entity_Renderable> s_xRenderableList;
private:
    static Asura_Combined_List<Asura_Entity_Renderable> s_xList;
public:
    static Asura_Entity_Renderable *FindEntity(unsigned int uGuid);
    static Asura_Classified_List<Asura_Entity_Renderable> *GetList();
    Asura_Entity_Renderable();
    virtual ~Asura_Entity_Renderable();
    virtual Asura_Vector_3 *GetCurrentPosition() const;
    virtual Asura_Matrix_3x3 *GetCurrentOrientation() const;
    virtual void GetCurrentVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    virtual void OnVisibilityChanged() {}
    virtual void RenderShadow() {}
protected:
    virtual void Render() = 0;
public:
    virtual bool LOSTest(const Asura_LOS_InputData *, Asura_LOS_OutputData *) { return false; }
protected:
    virtual void SetEntityCurrentlyMoving(bool bMoving) {}
public:
    inline void AddToRenderableList();
    inline void RemoveFromRenderableList();
    inline void AddToList();
    // True if the entity is invisible for any reason.
    bool IsInvisible() const { return m_ucInvisibleFlags != 0; }
    void SetInvisibleByPhysicalFlag(bool bInvisible);
    void ProcessNewPositionAndOrientationData(const Asura_Vector_3 &xPosition, const Asura_Quat &xOrientation, float fServerTimestamp);
    void SetInvisibleByCutscene(bool bInvisible);

    float m_fLastReportedServerTimestamp;    // 0x08
    Asura_Euler_3 m_xCurrentAngularVelocity; // 0x0C
    Asura_Vector_3 m_xCurrentPosition;       // 0x18
    Asura_Matrix_3x3 m_xCurrentOrientation;  // 0x24
    Asura_Vector_3 m_xCurrentVelocity;       // 0x48
    union {
        unsigned char m_ucRenderableFlags; // 0x54
        struct {
            unsigned char m_bIgnoreVisibilityChecks:1, m_bIsEntityCurrentlyMoving:1,
                m_bEntityAlwaysMoves:1, m_bRemoveFromRenderableListIfInvisible:1,
                m_uSpareRenderableFlags:4;
        };
    };
    union {
        unsigned char m_ucInvisibleFlags; // 0x55 non-zero while the entity is invisible for any reason
        struct {
            // Bits 3..7 are unused.
            unsigned char m_bInvisibleGeneral:1, m_bInvisibleByPhysicalFlag:1,
                m_bInvisibleByCutscene:1, m_ucInvisibleFlagsPadding:5;
        };
    };
};
// Layout checks
#define ASURA_RENDERABLE_OFFSET(member, offset) \
    typedef char AsuraRenderable_##member##_offset[(unsigned)&((Asura_Entity_Renderable *)0)->member == offset ? 1 : -1]
ASURA_RENDERABLE_OFFSET(m_fLastReportedServerTimestamp, 8);
ASURA_RENDERABLE_OFFSET(m_xCurrentAngularVelocity, 12);
ASURA_RENDERABLE_OFFSET(m_xCurrentPosition, 24);
ASURA_RENDERABLE_OFFSET(m_xCurrentOrientation, 36);
ASURA_RENDERABLE_OFFSET(m_xCurrentVelocity, 72);
ASURA_RENDERABLE_OFFSET(m_ucRenderableFlags, 84);
ASURA_RENDERABLE_OFFSET(m_ucInvisibleFlags, 85);
#undef ASURA_RENDERABLE_OFFSET
#endif
