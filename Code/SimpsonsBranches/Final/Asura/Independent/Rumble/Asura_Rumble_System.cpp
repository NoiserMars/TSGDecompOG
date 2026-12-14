// Rumble system. HUD rumbles belong to one player's controller; world rumbles are felt by every player near their
// position. Per frame: active rumbles step through their pooled rumble definitions, results are summed into one
// magnitude per controller, scaled by the player's rumble setting, and passed to the platform.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_TrackingHandlePool.h"
#include "Asura_Rumble_System.h"
#include "Asura_Timers.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_CombinedList.h"   // Asura_Entity_Renderable::FindEntity
#include "Asura_HashedList.h"
#include "Asura_Vector_3.h"
#include "MSL_math.h"
#include "Asura_Guid.h"

// Loops unrolled by the back end get at most two copies of their body.
#pragma ppc_unroll_factor_limit 2

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_TrackingHandlePool<Asura_HUDRumble> *Asura_Rumble_System::s_pxHUDRumbleList;
Asura_TrackingHandlePool<Asura_WorldRumble> *Asura_Rumble_System::s_pxWorldRumbleList;
Asura_TrackingHandlePool<Asura_Platform_Rumble> *Asura_Rumble_System::s_pxDynamicPlatformRumbleList;
Asura_TrackingHandlePool<Asura_Rumble> *Asura_Rumble::s_pxDynamicRumbleList;
Asura_TrackingHandlePool<Asura_Rumble_Step> *Asura_Rumble::s_pxDynamicRumbleStepList;
float Asura_Rumble_System::s_fCurrentTimeSlice;
bool Asura_Rumble_System::s_bPaused;
bool Asura_Rumble_System::s_bIsInitialised;
bool (*Asura_Rumble_System::s_pfnProjectIsRumbleActive)(unsigned int);
bool (*Asura_Rumble_System::s_pfnProjectGetRumblerPosition)(unsigned int, Asura_Vector_3 &);
float Asura_Rumble_System::s_fCurrentMotorMagnitudes[4];
Asura_Rumble_System::Asura_Rumble_User Asura_Rumble_System::s_axCurrentUsers[4];

template<class T> inline Asura_TrackingHandlePool_Node<T>::~Asura_TrackingHandlePool_Node() {
    delete[] m_pxElementPool; delete m_pxHandleList; delete m_pxNextNode;
}

void Asura_Rumble_System::Initialise()
{
    s_pxHUDRumbleList = new Asura_TrackingHandlePool<Asura_HUDRumble>(16);
    s_pxWorldRumbleList = new Asura_TrackingHandlePool<Asura_WorldRumble>(16);
    s_pxDynamicPlatformRumbleList = new Asura_TrackingHandlePool<Asura_Platform_Rumble>(16);
    Asura_Rumble::s_pxDynamicRumbleList = new Asura_TrackingHandlePool<Asura_Rumble>(16);
    Asura_Rumble::s_pxDynamicRumbleStepList = new Asura_TrackingHandlePool<Asura_Rumble_Step>(16);
    s_bPaused = false;
    Platform_Initialise();
    Project_Initialise();
    for (int i = 0; i < 4; i++) {
        s_axCurrentUsers[i].m_uGuid = ASURA_GUID_UNREGISTERED;
        s_axCurrentUsers[i].m_iIndex = 0;
    }
    s_bIsInitialised = true;
}

void Asura_Rumble_System::Shutdown()
{
    StopAllRumbling();
    delete s_pxHUDRumbleList;
    delete s_pxWorldRumbleList;
    delete s_pxDynamicPlatformRumbleList;
    delete Asura_Rumble::s_pxDynamicRumbleList;
    delete Asura_Rumble::s_pxDynamicRumbleStepList;
    for (int i = 0; i < 4; i++) {
        s_axCurrentUsers[i].m_uGuid = ASURA_GUID_UNREGISTERED;
        s_axCurrentUsers[i].m_iIndex = 0;
    }
    Platform_Shutdown();
    Project_Shutdown();
    s_bIsInitialised = false;
}

void Asura_Rumble_System::AddPlayer(int iPlayer, unsigned int uGuid)
{
    s_axCurrentUsers[iPlayer].m_uGuid = uGuid;
    s_axCurrentUsers[iPlayer].m_iIndex = iPlayer;
    s_axCurrentUsers[iPlayer].m_fScale = 1.0f;
}

void Asura_Rumble_System::RemovePlayer(int iPlayer)
{
    s_axCurrentUsers[iPlayer].m_uGuid = ASURA_GUID_UNREGISTERED;
    s_axCurrentUsers[iPlayer].m_iIndex = 0;
}

void Asura_Rumble_System::Update()
{
    s_fCurrentTimeSlice = Asura_Timers::s_fFrameTime;
    Update2();
}

// The optimizer unrolls the motor loops here by two.
#pragma push
#pragma opt_unroll_count 2
#pragma opt_full_unroll_limit 2
void Asura_Rumble_System::Update2()
{
    bool bPaused = s_bPaused;
    for (int iMotor = 0; iMotor < 4; iMotor++)
        s_fCurrentMotorMagnitudes[iMotor] = 0.0f;
    if (!bPaused) {
        s_pxHUDRumbleList->Traverse(CheckHUDRumbleCallback);
        s_pxWorldRumbleList->Traverse(CheckWorldRumbleCallback);
        int i;
        for (i = 0; i < 4; i++) {
            bool bActive = true;
            if (s_pfnProjectIsRumbleActive && !s_pfnProjectIsRumbleActive(i))
                bActive = false;
            if (bActive)
                s_fCurrentMotorMagnitudes[i] *= s_axCurrentUsers[i].m_fScale;
            else
                s_fCurrentMotorMagnitudes[i] = 0.0f;
        }
        for (unsigned int u = 0; u < 4; u++) {
            if (s_fCurrentMotorMagnitudes[u] > 1.0f)
                s_fCurrentMotorMagnitudes[u] = 1.0f;
            else if (s_fCurrentMotorMagnitudes[u] < 0.0f)
                s_fCurrentMotorMagnitudes[u] = 0.0f;
        }
    }
    Platform_PlayCurrentRumbles();
}
#pragma pop

// Restarts the rumble from its first step for the next play.
inline void Asura_ActiveRumble::Restart()
{
    for (int iMotor = 0; iMotor < 1; iMotor++) {
        m_axMotor[iMotor].m_fStepFraction = 0.0f;
        if (m_pxPlatformRumble && m_pxPlatformRumble[iMotor].m_pxRumble) {
            m_axMotor[iMotor].m_pxCurrentStep = m_pxPlatformRumble[iMotor].m_pxRumble->m_pxFirstStep;
            m_axMotor[iMotor].m_iStepTicksRemaining = m_axMotor[iMotor].m_pxCurrentStep->m_iTicks;
        } else {
            m_axMotor[iMotor].m_iStepTicksRemaining = 0;
        }
    }
}

void Asura_Rumble_System::CheckHUDRumbleCallback(Asura_HUDRumble *pxRumble)
{
    if (pxRumble && !pxRumble->m_bSuspended && pxRumble->m_iPlaysRemaining) {
        bool bUpdating = true;
        float fElapsedTime;
        if (pxRumble->m_bStarted) {
            fElapsedTime = s_fCurrentTimeSlice;
        } else {
            pxRumble->m_bStarted = true;
            fElapsedTime = 0.0f;
        }
        while (bUpdating) {
            if (pxRumble->m_pxPlatformRumble && pxRumble->m_pxPlatformRumble->m_pxRumble) {
                float fStrength = pxRumble->Update(fElapsedTime, 0);
                if (fStrength < 0.0f) {
                    if (fElapsedTime > -fStrength)
                        fElapsedTime = -fStrength;
                } else {
                    bUpdating = false;
                    s_fCurrentMotorMagnitudes[pxRumble->m_iPlayerIndex] += fStrength;
                }
            }
            if (bUpdating) {
                if (pxRumble->m_iPlaysRemaining == 1) {
                    s_pxHUDRumbleList->Deallocate(pxRumble->m_iHandle);
                    bUpdating = false;
                } else {
                    if (pxRumble->m_iPlaysRemaining > 1)
                        pxRumble->m_iPlaysRemaining--;
                    pxRumble->Restart();
                }
            }
        }
    }
}

void Asura_Rumble_System::CheckWorldRumbleCallback(Asura_WorldRumble *pxRumble)
{
    if (pxRumble && !pxRumble->m_bSuspended) {
        float afDistance[4];
        for (int i = 0; i < 4; i++) {
            Asura_Vector_3 xPosition;
            bool bFound = false;
            afDistance[i] = -1.0f;
            if (s_pfnProjectGetRumblerPosition) {
                bFound = s_pfnProjectGetRumblerPosition(s_axCurrentUsers[i].m_uGuid, xPosition);
            } else if (s_axCurrentUsers[i].m_uGuid != ASURA_GUID_UNREGISTERED) {
                Asura_Entity_Renderable *pxRenderable = Asura_Entity_Renderable::FindEntity(s_axCurrentUsers[i].m_uGuid);
                if (pxRenderable)
                    xPosition = *pxRenderable->GetCurrentPosition();
            }
            if (bFound) {
                xPosition -= pxRumble->m_xPosition;
                afDistance[i] = xPosition.Magnitude();
            }
        }
        float fElapsedTime;
        if (pxRumble->m_bStarted) {
            fElapsedTime = s_fCurrentTimeSlice;
        } else {
            pxRumble->m_bStarted = true;
            fElapsedTime = 0.0f;
        }
        if (pxRumble->m_iPlaysRemaining) {
            bool bUpdating = true;
            while (bUpdating) {
                if (pxRumble->m_pxPlatformRumble && pxRumble->m_pxPlatformRumble->m_pxRumble) {
                    float fStrength = pxRumble->Update(fElapsedTime, 0);
                    if (fStrength < 0.0f) {
                        if (fElapsedTime > -fStrength)
                            fElapsedTime = -fStrength;
                    } else {
                        for (int j = 0; j < 4; j++) {
                            float fDistance = afDistance[j];
                            if (fDistance < 0.0f)
                                continue;
                            if (fDistance < pxRumble->m_fOuterRadius) {
                                if (fDistance <= pxRumble->m_fInnerRadius) {
                                    s_fCurrentMotorMagnitudes[s_axCurrentUsers[j].m_iIndex] += fStrength;
                                } else {
                                    float fFalloff = fStrength - 1.0f + (pxRumble->m_fOuterRadius - fDistance) /
                                                                            (pxRumble->m_fOuterRadius - pxRumble->m_fInnerRadius);
                                    if (fFalloff > 0.0f)
                                        s_fCurrentMotorMagnitudes[s_axCurrentUsers[j].m_iIndex] += fFalloff;
                                }
                            }
                        }
                        bUpdating = false;
                    }
                }
                if (bUpdating) {
                    if (pxRumble->m_iPlaysRemaining == 1) {
                        s_pxWorldRumbleList->Deallocate(pxRumble->m_iHandle);
                        bUpdating = false;
                    } else {
                        if (pxRumble->m_iPlaysRemaining > 1)
                            pxRumble->m_iPlaysRemaining--;
                        pxRumble->Restart();
                    }
                }
            }
        }
    }
}

int Asura_Rumble_System::AddHUDRumble(int iPlayer, const Asura_HUDRumble_Template &xTemplate, bool bSuspended)
{
    float fTimeScale = xTemplate.m_fTimeScale;
    float fBaseStrength = xTemplate.m_fBaseStrength;
    float fFullStrength = xTemplate.m_fFullStrength;
    int iPlayCount = xTemplate.m_iPlayCount;
    Asura_Platform_Rumble *pxPlatformRumble = xTemplate.m_pxPlatformRumble;
    if ((unsigned int)(iPlayer - 1) > 3)
        return -1;
    int iHandle = s_pxHUDRumbleList->Allocate();
    if (iHandle == -1)
        return -1;
    Asura_HUDRumble *pxRumble = s_pxHUDRumbleList->GetPointer(iHandle);
    pxRumble->m_iPlayerIndex = iPlayer - 1;
    pxRumble->m_pxPlatformRumble = pxPlatformRumble;
    pxRumble->m_iPlaysRemaining = iPlayCount;
    pxRumble->m_fFullStrength = fFullStrength;
    pxRumble->m_fBaseStrength = fBaseStrength;
    pxRumble->m_fTimeScale = fTimeScale;
    pxRumble->m_bSuspended = bSuspended;
    pxRumble->m_iHandle = iHandle;
    pxRumble->m_bStarted = false;
    pxRumble->m_iRumbleKind = 0;
    pxRumble->Restart();
    return iHandle;
}

// Takes a world rumble from the pool and returns its handle, or -1.
static int AllocateWorldRumble()
{
    return Asura_Rumble_System::s_pxWorldRumbleList->Allocate();
}

int Asura_Rumble_System::AddWorldRumble(const Asura_Vector_3 &xPosition, Asura_WorldRumble_Template &xTemplate,
                                        bool bSuspended)
{
    float fTimeScale = xTemplate.m_fTimeScale;
    float fBaseStrength = xTemplate.m_fBaseStrength;
    float fFullStrength = xTemplate.m_fFullStrength;
    int iPlayCount = xTemplate.m_iPlayCount;
    float fInnerRadius = xTemplate.m_fInnerRadius;
    float fOuterRadius = xTemplate.m_fOuterRadius;
    Asura_Platform_Rumble *pxPlatformRumble = xTemplate.m_pxPlatformRumble;
    int iHandle = AllocateWorldRumble();
    if (iHandle == -1)
        return -1;
    Asura_WorldRumble *pxRumble = s_pxWorldRumbleList->GetPointer(iHandle);
    pxRumble->m_xPosition = xPosition;
    pxRumble->m_fOuterRadius = fOuterRadius;
    pxRumble->m_fInnerRadius = fInnerRadius;
    pxRumble->m_pxPlatformRumble = pxPlatformRumble;
    pxRumble->m_iPlaysRemaining = iPlayCount;
    pxRumble->m_fFullStrength = fFullStrength;
    pxRumble->m_fBaseStrength = fBaseStrength;
    pxRumble->m_fTimeScale = fTimeScale;
    pxRumble->m_bSuspended = bSuspended;
    pxRumble->m_iHandle = iHandle;
    pxRumble->m_bStarted = false;
    pxRumble->m_iRumbleKind = 1;
    pxRumble->Restart();
    return iHandle;
}

void Asura_Rumble_System::StopRumble(int iRumbleHandle)
{
    s_pxWorldRumbleList->Deallocate(iRumbleHandle);
}

void Asura_Rumble_System::StopAllRumbling()
{
    Asura_TrackingHandlePool_Iterator<Asura_HUDRumble> xHUDIt(s_pxHUDRumbleList);
    for (xHUDIt.Begin(); !xHUDIt.End(); xHUDIt.Next())
        s_pxHUDRumbleList->Deallocate(xHUDIt.GetCurrentHandle());
    Asura_TrackingHandlePool_Iterator<Asura_WorldRumble> xWorldIt(s_pxWorldRumbleList);
    for (xWorldIt.Begin(); !xWorldIt.End(); xWorldIt.Next())
        s_pxWorldRumbleList->Deallocate(xWorldIt.GetCurrentHandle());
    s_bPaused = false;
    Platform_StopAllRumbles();
}

int Asura_Rumble::CreateAsuraRumble(RUMBLE_BASE_EFFECT eBaseEffect, RUMBLE_ADJUST eAdjust, float fMax, float fMin,
                                    float fTimeScale, int iTicks)
{
    int iRumble = s_pxDynamicRumbleList->Allocate();
    int iStep = s_pxDynamicRumbleStepList->Allocate();
    if (iRumble == -1 || iStep == -1)
        return -1;
    Asura_Rumble *pxRumble = s_pxDynamicRumbleList->GetPointer(iRumble);
    Asura_Rumble_Step *pxStep = s_pxDynamicRumbleStepList->GetPointer(iStep);
    pxStep->m_eBaseEffect = eBaseEffect;
    pxStep->m_uAdjust = eAdjust;
    pxStep->m_fMax = fMax;
    pxStep->m_fMin = fMin;
    pxStep->m_fTimeScale = fTimeScale;
    pxStep->m_iTicks = iTicks;
    pxStep->m_pxNextStep = 0;
    pxRumble->m_pxFirstStep = pxStep;
    pxRumble->m_fTimeScale = 1.0f;
    pxRumble->m_fFullStrength = 1.0f;
    pxRumble->m_fBaseStrength = 0.0f;
    return iRumble;
}

void Asura_Rumble::AddRumbleStep(int iRumble, RUMBLE_BASE_EFFECT eBaseEffect, RUMBLE_ADJUST eAdjust, float fMax,
                                 float fMin, float fTimeScale, int iTicks)
{
    int iStep = s_pxDynamicRumbleStepList->Allocate();
    if (iStep == -1)
        return;
    Asura_Rumble *pxRumble = s_pxDynamicRumbleList->GetPointer(iRumble);
    Asura_Rumble_Step *pxStep = s_pxDynamicRumbleStepList->GetPointer(iStep);
    pxStep->m_eBaseEffect = eBaseEffect;
    pxStep->m_uAdjust = eAdjust;
    pxStep->m_fMax = fMax;
    pxStep->m_fMin = fMin;
    pxStep->m_fTimeScale = fTimeScale;
    pxStep->m_iTicks = iTicks;
    pxStep->m_pxNextStep = 0;
    Asura_Rumble_Step *pxLast = pxRumble->m_pxFirstStep;
    while (pxLast->m_pxNextStep)
        pxLast = pxLast->m_pxNextStep;
    pxLast->m_pxNextStep = pxStep;
}

float Asura_ActiveRumble::Update(float fElapsedTime, int iMotor)
{
    Asura_Rumble *pxRumble = m_pxPlatformRumble[iMotor].m_pxRumble;
    if (!pxRumble)
        return 0.0f;
    Asura_ActiveRumble_Motor &xMotor = m_axMotor[iMotor];
    float fTicks = xMotor.m_fStepFraction +
                   xMotor.m_pxCurrentStep->m_fTimeScale * (pxRumble->m_fTimeScale * (fElapsedTime * m_fTimeScale));
    int iTicks = (int)fTicks;
    while (iTicks > 0) {
        Asura_Rumble_Step *pxStep = xMotor.m_pxCurrentStep;
        if (!pxStep->m_iTicks) {
            fTicks -= (float)iTicks;
            iTicks = 0;
        } else if (xMotor.m_iStepTicksRemaining > iTicks) {
            xMotor.m_iStepTicksRemaining -= iTicks;
            fTicks -= (float)iTicks;
            iTicks = 0;
        } else {
            float fRemaining = (fTicks - (float)xMotor.m_iStepTicksRemaining) / pxStep->m_fTimeScale;
            Asura_Rumble_Step *pxNext = pxStep->m_pxNextStep;
            if (!pxNext) {
                xMotor.m_fStepFraction = 1.0f;
                return -fRemaining;
            }
            xMotor.m_pxCurrentStep = pxNext;
            fTicks = fRemaining * pxNext->m_fTimeScale;
            xMotor.m_iStepTicksRemaining = pxNext->m_iTicks;
            iTicks = (int)fTicks;
        }
    }
    xMotor.m_fStepFraction = fTicks;
    float fValue = xMotor.m_fStepFraction;
    Asura_Rumble_Step *pxStep = xMotor.m_pxCurrentStep;
    unsigned int uAdjust = pxStep->m_uAdjust;
    int eEffect = pxStep->m_eBaseEffect;
    if (fValue > 1.0f)
        fValue = 1.0f;
    else if (fValue < 0.0f)
        fValue = 0.0f;
    if (uAdjust & 1)
        fValue = 1.0f - fValue;
    float fResult;
    switch (eEffect) {
        default:
            fResult = 1.0f;
            break;
        case 1:
            fResult = fValue;
            break;
        case 2:
            fResult = fValue * fValue;
            break;
        case 3:
            fResult = (float)sin(1.5707964f * fValue);
            break;
        case 4:
            fResult = (1.0f + (float)cos((fValue - 0.5f) * 3.1415927f)) * 0.5f;
            break;
    }
    if (uAdjust & 2)
        fResult = 1.0f - fResult;
    return m_fBaseStrength +
           (pxStep->m_fMin + fResult * (pxStep->m_fMax - pxStep->m_fMin)) * (m_fFullStrength - m_fBaseStrength);
}

void Asura_HUDRumble_Template::Create(Asura_Platform_Rumble *pxRumble, float fFullStrength, float fBaseStrength,
                                      float fTimeScale, int iPlayCount)
{
    m_pxPlatformRumble = pxRumble;
    m_fFullStrength = fFullStrength;
    m_fBaseStrength = fBaseStrength;
    m_fTimeScale = fTimeScale;
    m_iPlayCount = iPlayCount;
}

void Asura_WorldRumble_Template::Create(Asura_Platform_Rumble *pxRumble, float fFullStrength, float fBaseStrength,
                                        float fTimeScale, int iPlayCount, float fOuterRadius, float fInnerRadius)
{
    m_pxPlatformRumble = pxRumble;
    m_fFullStrength = fFullStrength;
    m_fBaseStrength = fBaseStrength;
    m_fTimeScale = fTimeScale;
    m_iPlayCount = iPlayCount;
    m_fOuterRadius = fOuterRadius;
    m_fInnerRadius = fInnerRadius;
}
