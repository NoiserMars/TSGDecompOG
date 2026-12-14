#ifndef ASURA_SERVERENTITY_GLASS_H
#define ASURA_SERVERENTITY_GLASS_H

// Server glass pane; physics object that takes decals and smashes.
#include "Asura_ServerEntity_PhysicsObject.h"
#include "Asura_HashedList.h"
#include "Asura_WorldSpace_Rectangle.h"
#include "Asura_Collision_Pane.h"
#include "Asura_String.h"

class Asura_Message;
class Asura_Vector_2;

// Glass pane. World rectangle + collision pane, texture coords, colour, texture. Bullets leave decals; smashes when
// hit hard enough. All panes are in one hashed list.
class Asura_ServerEntity_Glass : public virtual Asura_ServerEntity_PhysicsObject {
public:
    static Asura_ServerEntity_Glass *FindEntity(unsigned int uGuid);
    static const Asura_Hashed_List<Asura_ServerEntity_Glass> *GetList();
    virtual void FillInChunkBuffer(char *&pcChunkBfr);
    virtual int GetChunkBufferSize();
    const Asura_Vector_3 &GetCornerPosition() const;
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeDead();
    virtual void SetCornerPosition(const Asura_Vector_3 &xPosition);
    virtual void Update();
    void CopyOrientationToPane();
    void ApplyDecal(const Asura_Vector_3 &xPosition);
    void SmashGlass(float fForce, bool bSendMessage);
    void SmashGlass(const Asura_Vector_3 &xPosition, float fForce, const Asura_Vector_3 &xDirection);

protected:
    Asura_ServerEntity_Glass();
    virtual ~Asura_ServerEntity_Glass() {}
    void ApplyDecal(const Asura_Vector_2 &xPanePosition);
    void SmashGlass(const Asura_Vector_2 &xPanePosition, float fForce, const Asura_Vector_3 &xDirection);
    void MapFromWorldToObject(const Asura_Vector_3 &xWorldPosition, Asura_Vector_2 &xPanePosition) const;
    virtual void MakeClientUpdateMessage();

    Asura_WorldSpace_Rectangle m_xPane;                  // 0x08
    Asura_Collision_Pane m_xCollisionPane;               // 0x40
    float m_afU[4];                                      // 0x68
    float m_afV[4];                                      // 0x78
    unsigned int m_uColour;                              // 0x88
    Asura_String m_xTextureName;                         // 0x8C
    union {
        struct {
            unsigned int m_bUseEnvironmentMap : 1;       // 0x98
            unsigned int SpareGlassBits : 31;
        };
        unsigned int m_uGlassFlags;
    };
    bool m_bHasClientBeenUpdated;                        // 0x9C

public:
    static Asura_Hashed_List<Asura_ServerEntity_Glass> s_xList;
};

#endif
