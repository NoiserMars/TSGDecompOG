#ifndef ASURA_CORONA_SYSTEM_H
#define ASURA_CORONA_SYSTEM_H

// Coronas: camera-facing glow sprites at light positions, kept in a tracking handle pool.
extern "C" void *malloc(unsigned long);
extern "C" void free(void *);
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Module_System.h"
#include "Asura_Camera.h"
#include "Asura_Render.h"
#include "RVL_Mtx.h"                    // PSVECSubtract, PSVECDotProduct
#include "Asura_Handle.h"               // the handle lists
#include "Asura_TrackingHandlePool.h"   // the pool templates

// One corona. Position and dir, flags, radius, texture, colour, volumetric depth scale, the modules it lies in.
class Asura_Corona {
public:
    Asura_Vector_3 m_xPosition,m_xDirection; // 0x00, 0x0C
    union { unsigned int m_uFlags; struct {  // 0x18
        unsigned int m_bIsHidden:1,m_bOnlyDrawIfPositionSetPerFrame:1,m_bPositionUpdatedThisFrame:1,
        m_bUseDirectionEffect:1,m_bScaleWithDistance:1,m_bDoNotFadeOutWithDistance:1,
        m_bDoNotFadeOutNear:1,m_bUseModuleLinking:1;
    }; };
    float m_fRadius; int m_iTextureIndex; float m_fRed,m_fGreen,m_fBlue; // 0x1C, 0x20, 0x24..0x2C
    float m_fVolumetricDepthScale;                                       // 0x30
    unsigned short m_ausModuleList[4]; int m_iLastKnownModule;           // 0x34, 0x3C
    Asura_Corona() {}
    void CalculateModuleList();
};
// Owns the corona pool. Create / copy / destroy by handle; the setters change one corona by handle and do nothing for
// an unknown handle.
class Asura_Corona_Handler {
public:
    Asura_TrackingHandlePool<Asura_Corona> *m_pxCoronaPool;
    Asura_Corona_Handler() {}
    ~Asura_Corona_Handler();
    void Shutdown() { delete m_pxCoronaPool; m_pxCoronaPool=0; }
    void Reset() { m_pxCoronaPool->Reset(); }
    int CreateCorona(); int CopyCorona(int iSrcHandle); void DestroyCorona(int &iHandle);
    // Looks a corona up by handle.
    Asura_Corona *GetCorona(const int iHandle) { return m_pxCoronaPool->GetPointer(iHandle); }
    // If a moved corona uses module linking, its module list is recalculated before the new position is stored.
    void SetPosition(const int iHandle, const Asura_Vector_3 &xPosition) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) {
            if(pxCorona->m_bUseModuleLinking) {
                bool bMoved=pxCorona->m_xPosition.x!=xPosition.x || pxCorona->m_xPosition.y!=xPosition.y ||
                    pxCorona->m_xPosition.z!=xPosition.z;
                if(bMoved) pxCorona->CalculateModuleList();
            }
            pxCorona->m_xPosition=xPosition;
            pxCorona->m_bPositionUpdatedThisFrame=true;
        }
    }
    void SetDirection(const int iHandle, const Asura_Vector_3 &xDirection) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) pxCorona->m_xDirection=xDirection;
    }
    void SetRadius(const int iHandle, float fRadius) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) pxCorona->m_fRadius=fRadius;
    }
    void SetTextureIndex(const int iHandle, int iTextureIndex) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) pxCorona->m_iTextureIndex=iTextureIndex;
    }
    void SetColour(const int iHandle, const float fRed, const float fGreen, const float fBlue) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) { pxCorona->m_fRed=fRed; pxCorona->m_fGreen=fGreen; pxCorona->m_fBlue=fBlue; }
    }
    void SetFlag_OnlyDrawIfPositionSetPerFrame(const int iHandle, bool bOnlyDraw) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) pxCorona->m_bOnlyDrawIfPositionSetPerFrame=bOnlyDraw;
    }
    void SetFlag_UseDirectionEffect(const int iHandle, bool bUseDirectionEffect) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) pxCorona->m_bUseDirectionEffect=bUseDirectionEffect;
    }
    void SetFlag_Hidden(const int iHandle, const bool bHidden) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) pxCorona->m_bIsHidden=bHidden;
    }
    void SetFlag_DontFadeWithDistance(const int iHandle, const bool bDontFade) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) pxCorona->m_bDoNotFadeOutWithDistance=bDontFade;
    }
    void SetFlag_DontFadeNear(const int iHandle, const bool bDontFadeNear) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) pxCorona->m_bDoNotFadeOutNear=bDontFadeNear;
    }
    // Turning module linking on calculates the module list first.
    void SetFlag_UseModuleLinking(const int iHandle, const bool bUseModuleLinking) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) {
            if(bUseModuleLinking && !pxCorona->m_bUseModuleLinking) pxCorona->CalculateModuleList();
            pxCorona->m_bUseModuleLinking=bUseModuleLinking;
        }
    }
    void SetVolumetricDepthScale(const int iHandle, float fVolumetricDepthScale) {
        Asura_Corona *pxCorona=GetCorona(iHandle);
        if(pxCorona) pxCorona->m_fVolumetricDepthScale=fVolumetricDepthScale;
    }
};
// Static corona service and its one handler. Renders every corona each frame.
class Asura_Corona_System {
public:
    static Asura_Corona_Handler s_xHandler;
    static void Initialise(); static void Shutdown(); static void Reset(); static void Render();
    static float GetDefaultVolumetricDepthScale(); static void RenderCorona(Asura_Corona *pxCorona);
    static void Platform_Initialise(); static void Platform_Shutdown();
    static void Platform_RenderStart(); static void Platform_RenderEnd();
    static void Platform_RenderCorona(const Asura_Corona *pxCorona, unsigned int uCamVisFlags);
};
// Layout checks
typedef char CoronaSize[sizeof(Asura_Corona)==64?1:-1];
typedef char CoronaPoolSize[sizeof(Asura_TrackingHandlePool<Asura_Corona>)==20?1:-1];
typedef char CoronaNodeSize[sizeof(Asura_TrackingHandlePool_Node<Asura_Corona>)==16?1:-1];
typedef char CoronaHandleListSize[sizeof(Asura_Handle_List)==16?1:-1];
#define CORONA_OFFSET(type,member,offset) typedef char type##_##member##_offset[(unsigned int)&((type *)0)->member==offset?1:-1]
CORONA_OFFSET(Asura_Corona,m_uFlags,24);
CORONA_OFFSET(Asura_Corona,m_fRadius,28);
CORONA_OFFSET(Asura_Corona,m_fVolumetricDepthScale,48);
CORONA_OFFSET(Asura_Corona,m_ausModuleList,52);
CORONA_OFFSET(Asura_Corona,m_iLastKnownModule,60);
CORONA_OFFSET(Asura_Handle_List,List,4);
CORONA_OFFSET(Asura_Handle_List,Size,8);
CORONA_OFFSET(Asura_Handle_List,Position,12);
CORONA_OFFSET(Asura_Module_Handler,RenderList,16);
typedef char CoronaCameraStride[sizeof(Asura_CameraData)==136?1:-1];
#undef CORONA_OFFSET
#endif
