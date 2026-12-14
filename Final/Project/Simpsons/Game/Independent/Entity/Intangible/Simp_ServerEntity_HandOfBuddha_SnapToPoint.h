#ifndef SIMP_SERVERENTITY_HANDOFBUDDHA_SNAPTOPOINT_H
#define SIMP_SERVERENTITY_HANDOFBUDDHA_SNAPTOPOINT_H
#include "Asura_Entity_Server.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
template <class T> class Asura_Classified_List;

class Asura_OrientedVolume;

// Snap point for physics objects carried by Lisa's Hand of Buddha (temporary or permanent). Assigned objects,
// snap distance or volumes, enabled/active/permanent flags.
class Simp_ServerEntity_HandOfBuddha_SnapToPoint : public Asura_Entity_Server {
public:
    Simp_ServerEntity_HandOfBuddha_SnapToPoint(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Simp_ServerEntity_HandOfBuddha_SnapToPoint();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    // Nearest snap point to the position within the given squared distance (which it updates). The object with the
    // given guid doesn't count.
    static Simp_ServerEntity_HandOfBuddha_SnapToPoint *GetDistanceSquaredAndNearestSnapToPosition(
        const Asura_Vector_3 &xPosition, float &fDistanceSquared, unsigned int uGuid);
    bool DoObjectsSnapPermanently();
    // True if the point is active and takes the object (any object when none are assigned). Callers check that it's
    // enabled first.
    bool CanSnapObject(unsigned int uGuid)
    {
        if (!m_bActive)
            return false;
        if (!m_iGuidCount)
            return true;
        for (int i = 0; i < m_iGuidCount; i++) {
            if (uGuid == m_pxAssignedSnapObjectList[i])
                return true;
        }
        return false;
    }
    void OnPermanentSnap(unsigned int uGuid);
    void OnTemporarySnap(unsigned int uGuid);
    static bool OnUnsnap(unsigned int uUnsnappedGuid);
    Asura_Vector_3 *GetPosition() { return &m_xPosition; }
    Asura_Matrix_3x3 *GetOrientation() { return &m_xOrientation; }

    static Asura_Classified_List<Simp_ServerEntity_HandOfBuddha_SnapToPoint> s_xBuddhaSnapToList;

    Asura_Vector_3 m_xPosition;                     // 0x14
    Asura_Matrix_3x3 m_xOrientation;                // 0x20
    unsigned int *m_pxAssignedSnapObjectList;       // 0x44
    int m_iGuidCount;                               // 0x48
    float m_fSnapDistance;                          // 0x4C
    int m_iNumVolumes;                              // 0x50
    Asura_OrientedVolume *m_pxVolumes;              // 0x54
    union {                                         // 0x58
        unsigned int m_uSnapToFlags;
        struct {
            unsigned int m_bEnabled : 1;
            unsigned int m_bIsSnappingPermanent : 1;
            unsigned int m_bUseAdvancedVolumes : 1;
            unsigned int m_bActive : 1;
        };
    };
    unsigned int m_uSnappedToGuid;                  // 0x5C
};
typedef char SimpSnapToPointSize[sizeof(Simp_ServerEntity_HandOfBuddha_SnapToPoint) == 96 ? 1 : -1];
typedef char SimpSnapToPointPositionOffset[(unsigned)&((Simp_ServerEntity_HandOfBuddha_SnapToPoint *)0)->m_xPosition == 20 ? 1 : -1];
typedef char SimpSnapToPointOrientationOffset[(unsigned)&((Simp_ServerEntity_HandOfBuddha_SnapToPoint *)0)->m_xOrientation == 32 ? 1 : -1];

#endif
