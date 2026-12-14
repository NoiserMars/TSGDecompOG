// Coronas live in a tracking-handle pool; each is drawn for every camera that can see it.
#include "Asura_MemoryManagement_System.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#include "Asura_Corona_System.h"
Asura_Corona_Handler Asura_Corona_System::s_xHandler;

void Asura_Corona_System::Initialise() {
    s_xHandler.m_pxCoronaPool=new Asura_TrackingHandlePool<Asura_Corona>(16);
    Platform_Initialise();
}
void Asura_Corona_System::Shutdown() {
    Platform_Shutdown(); s_xHandler.Shutdown();
}
void Asura_Corona_System::Reset() { s_xHandler.Reset(); }
void Asura_Corona_System::Render() {
    if(Asura_Render::s_abSystemEnabled[ASURA_RENDER_SYSTEM_CORONAS]) {
        Platform_RenderStart();
        int byteOffset;
        for(Asura_TrackingHandlePool_Node<Asura_Corona> *p=s_xHandler.m_pxCoronaPool->m_pxHeadOfPoolList;p;p=p->m_pxNextNode) {
            Asura_Tracking_Handle_List *list=p->m_pxHandleList;
            int i=list->Position-1;
            byteOffset=i*4;
            for(;i>=0;--i,byteOffset-=4) RenderCorona(&p->m_pxElementPool[*(int *)((char *)list->List+byteOffset)]);
        }
        Platform_RenderEnd();
    }
}
float Asura_Corona_System::GetDefaultVolumetricDepthScale() { return 0.0f; }

static bool CoronaInModules(Asura_Corona *p);

// Holds the current camera while a position is made relative to it.
struct CoronaCameraSnapshot {
    const Asura_CameraData *camera;
    CoronaCameraSnapshot(const Asura_CameraData *p):camera(p) {}
    ~CoronaCameraSnapshot() {}
    const Asura_CameraData *Relative(const Asura_Vector_3 &position,Asura_Vector_3 &relative) const {
        PSVECSubtract((const Vec *)&position,(const Vec *)&camera->Position,(Vec *)&relative);
        return camera;
    }
};
static inline Asura_Vector_3 CoronaWorldToView(const Asura_Vector_3 &position,Asura_Vector_3 &relative) {
    return CoronaCameraSnapshot(Asura_Camera::s_pxCurrentCamera).Relative(position,relative)->Orientation.ApplyTranspose(relative);
}
static inline bool CoronaReadVisibility(bool visible);
void Asura_Corona_System::RenderCorona(Asura_Corona *pxCorona) {
    unsigned int uCamVisFlags=0;
    if(pxCorona->m_bOnlyDrawIfPositionSetPerFrame && !pxCorona->m_bPositionUpdatedThisFrame) return;
    pxCorona->m_bPositionUpdatedThisFrame=false;
    if(pxCorona->m_bIsHidden) return;
    for(int i=0;i<Asura_Camera::s_iNumberOfCameras;++i) {
        Asura_Camera::SetCameraIndex(i);
        if(!pxCorona->m_bDoNotFadeOutWithDistance) {
            Asura_Vector_3 xToCam;
            PSVECSubtract((const Vec *)&Asura_Camera::s_pxCurrentCamera->Position,(const Vec *)&pxCorona->m_xPosition,(Vec *)&xToCam);
            if(PSVECDotProduct((const Vec *)&xToCam,(const Vec *)&xToCam)>=5625.0f) continue;
        }
        if(pxCorona->m_bUseModuleLinking && !CoronaInModules(pxCorona)) continue;
        float radius=pxCorona->m_fRadius;
        Asura_Vector_3 relative;
        Asura_Vector_3 transformed=CoronaWorldToView(pxCorona->m_xPosition,relative);
        float clipX;
        bool visible;
        if(transformed.z+radius>=0.0f) {
            const Asura_CameraData *fields=Asura_Camera::s_pxCurrentCamera;
            float horizontal=radius*fields->OneOverCosHalfFovX;
            clipX=transformed.z*fields->TanHalfFovX;
            if(transformed.x-clipX<=horizontal && -transformed.x-clipX<=horizontal) {
                clipX*=fields->YOverXAspectRatio;
                if(transformed.y-clipX<=radius*fields->OneOverCosHalfFovY && -transformed.y-clipX<=radius*fields->OneOverCosHalfFovY) {
                    visible=true; goto visibilityChecked;
                }
            }
        }
        visible=false;
    visibilityChecked:
        if(CoronaReadVisibility(visible)) uCamVisFlags|=1<<i;
    }
    if(uCamVisFlags) Platform_RenderCorona(pxCorona,uCamVisFlags);
}
static inline bool CoronaReadVisibility(bool visible) { return visible; }
static bool CoronaInModules(Asura_Corona *p) {
    if(p->m_ausModuleList[0]!=0xffff) {
        bool visible=false;
        for(int i=0;i<4;++i) {
            if(p->m_ausModuleList[i]==0xffff) break;
            if(Asura_Module_System::s_xHandler.IsModuleVisible(p->m_ausModuleList[i],Asura_Camera::s_ucCameraIndexBitFlag)) { visible=true; break; }
        }
        return visible;
    }
    Asura_Bounding_Box bb;
    bb.SetToPoint(p->m_xPosition);
    return Asura_Module_System::s_xHandler.DoesBBIntersectVisibleModule(bb,&p->m_iLastKnownModule);
}
Asura_Corona_Handler::~Asura_Corona_Handler() {}
template<class T> inline Asura_TrackingHandlePool_Node<T>::~Asura_TrackingHandlePool_Node() {
    delete[] m_pxElementPool; delete m_pxHandleList; delete m_pxNextNode;
}
template Asura_TrackingHandlePool_Node<Asura_Corona>::~Asura_TrackingHandlePool_Node();
inline Asura_Tracking_Handle_List::~Asura_Tracking_Handle_List() {}
inline Asura_Handle_List::~Asura_Handle_List() { delete[] List; }
int Asura_Corona_Handler::CreateCorona() {
    int handle=m_pxCoronaPool->Allocate();
    if(handle!=-1) {
        Asura_Corona *p=m_pxCoronaPool->GetPointer(handle);
        if(p) {
            p->m_uFlags=0; p->m_ausModuleList[0]=0xffff; p->m_iLastKnownModule=-1;
            p->m_fVolumetricDepthScale=Asura_Corona_System::GetDefaultVolumetricDepthScale();
        }
    }
    return handle;
}
int Asura_Corona_Handler::CopyCorona(int iSrcHandle) {
    int handle=m_pxCoronaPool->Allocate();
    if(handle!=-1) {
        Asura_Corona *p=m_pxCoronaPool->GetPointer(handle);
        Asura_Corona *src=m_pxCoronaPool->GetPointer(iSrcHandle);
        if(p && src) {
            p->m_xPosition=src->m_xPosition; p->m_xDirection=src->m_xDirection;
            p->m_fRadius=src->m_fRadius; p->m_iTextureIndex=src->m_iTextureIndex;
            p->m_fVolumetricDepthScale=src->m_fVolumetricDepthScale;
            p->m_fRed=src->m_fRed; p->m_fGreen=src->m_fGreen; p->m_fBlue=src->m_fBlue;
            p->m_uFlags=src->m_uFlags; p->CalculateModuleList();
        }
    }
    return handle;
}
static inline int CoronaReadHandle(const int &handle);
void Asura_Corona_Handler::DestroyCorona(int &iHandle) {
    if(iHandle!=-1) {
        Asura_TrackingHandlePool<Asura_Corona> *pool;
        int h=CoronaReadHandle(iHandle);
        pool=m_pxCoronaPool;
        if(h!=-1) {
            if(h==pool->m_iHandleOfLastUsedElement) pool->m_iHandleOfLastUsedElement=-1;
            Asura_TrackingHandlePool_Node<Asura_Corona> *found;
            Asura_TrackingHandlePool_Node<Asura_Corona> *p;
            for(p=pool->m_pxHeadOfPoolList;p;p=p->m_pxNextNode) {
                int lowest=p->m_iLowestHandle;
                if(lowest<=h) {
                    if(h<lowest+(int)pool->m_uNumberOfElementsPerPool) {
                        found=p; goto foundPool;
                    }
                }
            }
            found=0;
        foundPool:
            if(found) { h-=found->m_iLowestHandle; found->m_pxHandleList->ReleaseHandle(h); }
        }
        iHandle=-1;
    }
}
static inline int CoronaReadHandle(const int &handle) { return handle; }
inline void Asura_Tracking_Handle_List::ReleaseHandle(int handle) {
    for(int i=0;i<Position;++i) if(List[i]==handle) {
        List[i]=List[--Position]; List[Position]=handle; return;
    }
}
void Asura_Corona::CalculateModuleList() {
    Asura_Bounding_Box xBB;
    xBB.SetToPoint(m_xPosition);
    Asura_Module_System::s_xHandler.TestModuleTree(xBB,Asura_Module_System::CullingListModuleCallback);
    Asura_Module_System::s_xHandler.FillModuleList(m_ausModuleList);
}
inline void Asura_Handle_List::ReleaseHandle(int handle) {
    if(Position>0 && handle!=-1) List[--Position]=handle;
}
