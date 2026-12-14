#ifndef ASURA_PHOTON_H
#define ASURA_PHOTON_H

#include "Asura_Vector_3.h"
#include "Asura_Bounding_Box.h"

class Asura_AABB_Tree;
template <class T> class Asura_TrackingHandlePool;

// Photon (light source): position, range, colour, handle, optional bounding box, flags (active, static, shadow
// volume, environment lighting off, ...).
class Asura_Photon {
public:
    // Handle is set and read by the photon system.
    friend class Asura_Photon_System;
    Asura_Photon() {}
    void SetPosition(const Asura_Vector_3 &xPosition) { m_xPosition = xPosition; }
    void SetColours(const float fR, const float fG, const float fB)
    {
        m_fR = fR;
        m_fG = fG;
        m_fB = fB;
    }
    void SetRange(const float fRange) { m_fRange = fRange; }
    void SetUseBoundingBox(bool bUseBoundingBox) { m_bUseBoundingBox = bUseBoundingBox; }
    void SetBoundingBox(const Asura_Bounding_Box &xBoundingBox) { m_xBoundingBox = xBoundingBox; }
    void SetDontLightEnv(bool bDontLightEnv) { m_bDontLightEnv = bDontLightEnv; }
    void SetAsActive(const bool bActive) { m_bActive = bActive; }
    bool IsActive() const { return m_bActive; }
    const Asura_Vector_3 &GetPosition() const { return m_xPosition; }
    float GetRedComponent() const { return m_fR; }
    float GetGreenComponent() const { return m_fG; }
    float GetBlueComponent() const { return m_fB; }
    float GetRange() const { return m_fRange; }
    bool IsStatic() const { return m_bIsStatic; }

    Asura_Vector_3 m_xPosition;                 // 0x0
    float m_fRange;                             // 0xC
    float m_fR;                                 // 0x10
    float m_fG;                                 // 0x14
    float m_fB;                                 // 0x18
private:
    int m_iHandle;                              // 0x1C
public:
    Asura_Bounding_Box m_xBoundingBox;          // 0x20
    union {                                     // 0x38
        unsigned int m_uFlags;
        struct {
            unsigned int m_bActive : 1;
            unsigned int m_bUseCuboidalRanges : 1;
            unsigned int m_bHasCorona : 1;
            unsigned int m_bUseBoundingBox : 1;
            unsigned int m_bIsShadowVolume : 1;
            unsigned int m_bIsStatic : 1;
            unsigned int m_bDontLightEnv : 1;
            unsigned int m_bUsingCustomLightVolume : 1;
            unsigned int m_bIsDirectional : 1;
        };
    };
};
typedef char AsuraPhotonSize[sizeof(Asura_Photon) == 60 ? 1 : -1];

// Photon lighting the current object, with its influence.
class Asura_Local_Photon {
public:
    // Photon system fills the local photon list directly.
    friend class Asura_Photon_System;
    const Asura_Vector_3 &GetPosition() const { return Photon->GetPosition(); }
    // Static photon colour is scaled by the shadow-volume scale.
    inline float GetRedComponent() const;
    inline float GetGreenComponent() const;
    inline float GetBlueComponent() const;
    float GetRange() const { return Photon->GetRange(); }
    Asura_Photon *GetPhoton() const { return Photon; }
private:
    Asura_Photon *Photon;                       // 0x0
    float Influence;                            // 0x4
};
typedef char AsuraLocalPhotonSize[sizeof(Asura_Local_Photon) == 8 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Photon system (static service).
//-----------------------------------------------------------------------------
// Dynamic photons in a tracking handle pool, static photons in a bounding-box tree, and the list of up to 32
// photons lighting a bounding box.
class Asura_Photon_System {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static Asura_Photon *CreatePhoton();
    static void DestroyPhoton(const Asura_Photon *pxPhoton);
private:
    static int PhotonSortSub(const void *cmp1, const void *cmp2);
    static void DynamicPhotonCallback(Asura_Photon *pxPhoton);
    static bool StaticPhotonCallback(unsigned short index);
public:
    static void MakePhotonListForBoundingBox(const Asura_Bounding_Box &xBoundingBox, const Asura_Vector_3 &xBoundingBoxCentre, const bool bIncludeStaticPhotons,
                                             const bool bIncludeDynamicPhotons, unsigned int uMaxNumberOfPhotons, bool bResetLocalPhotons);
    static bool AABBTreeCreateCallback(unsigned int uNumStaticPhotons, Asura_Bounding_Box *pxBBs, Asura_Vector_3 *);

    static unsigned int NumberOfLocalPhotons;
    static Asura_Local_Photon LocalPhotons[32];
    static Asura_TrackingHandlePool<Asura_Photon> *s_pxDynamicPhotonList;
    static Asura_AABB_Tree *s_pxStaticPhotonTree;
    static Asura_Photon *s_pxStaticPhotonStorage;
    static unsigned int s_uNumberOfStaticPhotons;
    static Asura_Photon *s_pxTemporaryAveragePhoton;
private:
    static Asura_Vector_3 *s_pxProximityTestCentre;
    static Asura_Bounding_Box *s_pxProximityTestBoundingBox;
    static float s_fProximityTestMaxInfluence;
    static float s_fShadowVolumeScale;
public:
    static float GetShadowVolumeScale() { return s_fShadowVolumeScale; }
private:
    static bool s_bGettingPhotonsForEnv;
};

inline float Asura_Local_Photon::GetRedComponent() const
{
    return Photon->IsStatic() ? Photon->GetRedComponent() * Asura_Photon_System::GetShadowVolumeScale() : Photon->GetRedComponent();
}

inline float Asura_Local_Photon::GetGreenComponent() const
{
    return Photon->IsStatic() ? Photon->GetGreenComponent() * Asura_Photon_System::GetShadowVolumeScale() : Photon->GetGreenComponent();
}

inline float Asura_Local_Photon::GetBlueComponent() const
{
    return Photon->IsStatic() ? Photon->GetBlueComponent() * Asura_Photon_System::GetShadowVolumeScale() : Photon->GetBlueComponent();
}

#endif
