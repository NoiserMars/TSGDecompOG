#ifndef SIMP_SERVERENTITY_DEATHVOLUME_H
#define SIMP_SERVERENTITY_DEATHVOLUME_H
#include "Asura_Entity_Server.h"
#include "Asura_HashedList.h"
#include "Asura_Vector_3.h"
#include "Asura_Maths.h"
#include "Simp_ActorEnums.h"   // SIMP_DEATHVOLUMETYPE

class Simp_ServerEntity_Actor;
class Asura_OrientedVolume;
class Asura_Message;
class Asura_Chunk_Stream;

// Cylinder between two end points, with a radius.
class Simp_CylindricalVolume {
public:
    Simp_CylindricalVolume() : m_fRadius(0.0f), m_xEnd0(Asura_Maths::ZeroVector3), m_xEnd1(Asura_Maths::ZeroVector3) {}
    // True if the point is between the two end caps and within the radius of the axis.
    bool Contains(const Asura_Vector_3 &xPos) const
    {
        Asura_Vector_3 xAxis = m_xEnd1 - m_xEnd0;
        float fLength = xAxis.Normalise();
        Asura_Vector_3 xDelta = xPos - m_xEnd0;
        float fAlong = xDelta * xAxis;
        if (fAlong < 0.0f || fAlong > fLength)
            return false;
        float fRadiusSquared = m_fRadius * m_fRadius;
        Asura_Vector_3 xNearest = m_xEnd0 + xAxis * fAlong;
        Asura_Vector_3 xOffset = xPos - xNearest;
        return !(xOffset.MagnitudeSquared() > fRadiusSquared);
    }

    float m_fRadius;                                // 0x00
    Asura_Vector_3 m_xEnd0;                         // 0x04
    Asura_Vector_3 m_xEnd1;                         // 0x10
};
typedef char SimpCylindricalVolumeSize[sizeof(Simp_CylindricalVolume) == 0x1c ? 1 : -1];

// Death volume. Actors entering it respawn at one of its respawn points; players can be excluded, and a
// player's camera can detach on death. Shape: oriented boxes around its pos, or a cylinder. Destructible
// objects that fall in are destroyed.
class Simp_ServerEntity_DeathVolume : public Asura_Entity_Server {
public:
    Simp_ServerEntity_DeathVolume(unsigned int uGuid, bool bDefaultBox);
    virtual ~Simp_ServerEntity_DeathVolume();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    // Picks the respawn point for an actor.
    unsigned int ChooseRespawnPoint(Simp_ServerEntity_Actor *pxActor);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    static bool IsPositionInAnyDeathVolume(Asura_Vector_3 xPos);
    void RespawnActor(Simp_ServerEntity_Actor *pxActor, const unsigned int uRespawnPoint);
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual bool CanBeSavedToChunk() const { return true; }
    // True if the point is inside the cylinder or one of the boxes.
    bool IsPositionInVolume(Asura_Vector_3 xPos) const;

    static Asura_Hashed_List<Simp_ServerEntity_DeathVolume> s_xList;
    // Finds a death volume by GUID.
    // NOTE: defined in Simp_ServerEntity_DamagerObject.cpp, where the lookup it uses is visible.
    static Simp_ServerEntity_DeathVolume *FindEntity(unsigned int guid);

    unsigned int m_uNumVolumes;                     // 0x14
    Asura_OrientedVolume *m_pxVolumes;              // 0x18
    unsigned int m_uNumRespawnPoints;               // 0x1C
    unsigned int *m_puRespawnPoints;                // 0x20
    Asura_Vector_3 m_xPosition;                     // 0x24
    SIMP_DEATHVOLUMETYPE m_eType;                   // 0x30
    Simp_CylindricalVolume m_xCylindricalVolume;    // 0x34
    union {                                         // 0x50
        unsigned int m_uDeathVolumeFlags;
        struct {
            unsigned int m_bActive:1, m_bAppliesToPlayers:1, m_bDetachCameraOnDeath:1, m_bUseCylindricalVolumes:1,
                m_uDeathVolumeSpareFlags:28;
        };
    };
};
typedef char SimpServerEntityDeathVolumeSize[sizeof(Simp_ServerEntity_DeathVolume) == 0x54 ? 1 : -1];

#endif
