// Wii rumble back end. The Remote motor is only on or off, so each frame every controller's current motor magnitude
// is accumulated and the motor pulses whenever the sum passes 1 (sum then restarts). Paused rumble system -> every
// motor stopped once. Initialise builds the four standard rumbles (heartbeat, hit, explosion, single shot) from rumble
// steps and gives each a platform rumble from the system's pool.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_TrackingHandlePool.h"
#include "Asura_Rumble_System.h"
#include "RVL_WPAD.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Platform_Rumble *Asura_Rumble_System::ASURA_STANDARD_RUMBLE_EXPLOSION;
Asura_Platform_Rumble *Asura_Rumble_System::ASURA_STANDARD_RUMBLE_SINGLESHOT;
Asura_Platform_Rumble *Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HEARTBEAT;
Asura_Platform_Rumble *Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT;

// Each controller's accumulated motor magnitude.
static float g_fRumbleAccumulators[4];
static bool g_bWasPaused;

// NOTE: this header inline is defined here, where the original keeps its copy.
inline Asura_Rumble *Asura_Rumble::GetRumblePointer(int iRumble)
{
    return s_pxDynamicRumbleList->GetPointer(iRumble);
}

template<class T> inline Asura_TrackingHandlePool_Node<T>::~Asura_TrackingHandlePool_Node() {
    delete[] m_pxElementPool; delete m_pxHandleList; delete m_pxNextNode;
}

void Asura_Rumble_System::Platform_PlayCurrentRumbles()
{
    if (s_bPaused) {
        if (!g_bWasPaused) {
            for (int i = 0; i < 4; ++i)
                WPADControlMotor(i, 0);
            g_bWasPaused = true;
        }
    } else {
        g_bWasPaused = false;
        for (int i = 0; i < 4; ++i) {
            g_fRumbleAccumulators[i] += s_fCurrentMotorMagnitudes[i];
            if (g_fRumbleAccumulators[i] > 1.0f) {
                WPADControlMotor(i, 1);
                g_fRumbleAccumulators[i] = 0.0f;
            } else {
                WPADControlMotor(i, 0);
            }
        }
    }
}

void Asura_Rumble_System::Platform_Initialise()
{
    for (int i = 0; i < 4; ++i)
        g_fRumbleAccumulators[i] = 0.0f;

    int iRumble = Asura_Rumble::CreateAsuraRumble((RUMBLE_BASE_EFFECT)0, (RUMBLE_ADJUST)0, 0.0f, 0.0f, 5.0f, 1);
    Asura_Rumble::AddRumbleStep(iRumble, (RUMBLE_BASE_EFFECT)0, (RUMBLE_ADJUST)0, 1.0f, 0.0f, 3.0f, 1);
    Asura_Rumble::AddRumbleStep(iRumble, (RUMBLE_BASE_EFFECT)0, (RUMBLE_ADJUST)0, 0.0f, 0.0f, 1.0f, 1);
    ASURA_STANDARD_RUMBLE_HEARTBEAT = s_pxDynamicPlatformRumbleList->GetPointer(s_pxDynamicPlatformRumbleList->Allocate());
    ASURA_STANDARD_RUMBLE_HEARTBEAT->m_pxRumble = Asura_Rumble::GetRumblePointer(iRumble);

    iRumble = Asura_Rumble::CreateAsuraRumble((RUMBLE_BASE_EFFECT)1, (RUMBLE_ADJUST)1, 1.0f, 0.0f, 1.0f, 1);
    ASURA_STANDARD_RUMBLE_HIT = s_pxDynamicPlatformRumbleList->GetPointer(s_pxDynamicPlatformRumbleList->Allocate());
    ASURA_STANDARD_RUMBLE_HIT->m_pxRumble = Asura_Rumble::GetRumblePointer(iRumble);

    iRumble = Asura_Rumble::CreateAsuraRumble((RUMBLE_BASE_EFFECT)0, (RUMBLE_ADJUST)0, 1.0f, 0.0f, 2.5f, 1);
    Asura_Rumble::AddRumbleStep(iRumble, (RUMBLE_BASE_EFFECT)1, (RUMBLE_ADJUST)1, 1.0f, 0.0f, 1.0f, 1);
    Asura_Rumble::AddRumbleStep(iRumble, (RUMBLE_BASE_EFFECT)1, (RUMBLE_ADJUST)1, 1.0f, 0.0f, 0.5f, 1);
    ASURA_STANDARD_RUMBLE_EXPLOSION = s_pxDynamicPlatformRumbleList->GetPointer(s_pxDynamicPlatformRumbleList->Allocate());
    ASURA_STANDARD_RUMBLE_EXPLOSION->m_pxRumble = Asura_Rumble::GetRumblePointer(iRumble);

    iRumble = Asura_Rumble::CreateAsuraRumble((RUMBLE_BASE_EFFECT)0, (RUMBLE_ADJUST)0, 1.0f, 0.0f, 2.5f, 1);
    ASURA_STANDARD_RUMBLE_SINGLESHOT = s_pxDynamicPlatformRumbleList->GetPointer(s_pxDynamicPlatformRumbleList->Allocate());
    ASURA_STANDARD_RUMBLE_SINGLESHOT->m_pxRumble = Asura_Rumble::GetRumblePointer(iRumble);
}

void Asura_Rumble_System::Platform_StopAllRumbles()
{
    for (int i = 0; i < 4; ++i)
        WPADControlMotor(i, 0);
}

void Asura_Rumble_System::Platform_Shutdown()
{
    for (int i = 0; i < 4; ++i)
        WPADControlMotor(i, 0);
}
