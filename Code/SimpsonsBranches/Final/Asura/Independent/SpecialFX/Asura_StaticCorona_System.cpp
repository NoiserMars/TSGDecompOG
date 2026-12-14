// Static coronas: the level's placed coronas, loaded by Asura_Chunk_Corona. The handler keeps them in an array grown
// by IncreaseAllocation; new slots start unallocated (and take Asura_Corona_System's default volumetric depth scale),
// AllocateOnLoad hands out a block of them.
// UpdateCorona mirrors one into an Asura_Corona_System dynamic corona: created on first use, destroyed when the
// corona has no texture.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Corona_System.h"
#include "Asura_StaticCorona_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_StaticCorona_Handler Asura_StaticCorona_System::s_xHandler;

// Inline members, always inlined at their call sites.
inline void Asura_StaticCorona::Initialise()
{
    m_fRed = 1.0f;
    m_fGreen = 1.0f;
    m_fBlue = 1.0f;
    m_fRadius = 0.5f;
    m_iTextureID = -1;
    m_uFlags = 0;
    m_bUseDirectionEffect = true;
    m_fVolumetricDepthScale = Asura_Corona_System::GetDefaultVolumetricDepthScale();
    m_xPosition.Zero();
    m_xDirection.x = m_xDirection.y = 0.0f;
    m_xDirection.z = 1.0f;
    m_iCoronaHandle = -1;
}

inline void Asura_StaticCorona::DeleteCorona()
{
    if (m_iCoronaHandle != -1) {
        Asura_Corona_System::s_xHandler.DestroyCorona(m_iCoronaHandle);
        m_iCoronaHandle = -1;
    }
}

inline const Asura_StaticCorona &Asura_StaticCorona::operator=(const Asura_StaticCorona &xCorona)
{
    m_fRed = xCorona.m_fRed;
    m_fGreen = xCorona.m_fGreen;
    m_fBlue = xCorona.m_fBlue;
    m_fRadius = xCorona.m_fRadius;
    m_iTextureID = xCorona.m_iTextureID;
    m_xPosition = xCorona.m_xPosition;
    m_xDirection = xCorona.m_xDirection;
    m_uFlags = xCorona.m_uFlags;
    m_fVolumetricDepthScale = xCorona.m_fVolumetricDepthScale;
    return *this;
}

inline void Asura_StaticCorona_Handler::Initialise()
{
    m_iArraySize = 0;
    m_pxCoronas = 0;
    m_iNumberOfCoronas = 0;
}

inline void Asura_StaticCorona_Handler::Shutdown()
{
    for (int i = 0; i < m_iArraySize; i++) {
        if (!m_pxCoronas[i].m_bNotAllocated)
            m_pxCoronas[i].DeleteCorona();
    }
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_CORONA);
    if (m_pxCoronas) { delete[] m_pxCoronas; m_pxCoronas = 0; }
    Asura_ResourceAllocator::PopResource();
}

inline void Asura_StaticCorona_Handler::Reset()
{
    Shutdown();
    Initialise();
}

void Asura_StaticCorona_System::Initialise()
{
    s_xHandler.Initialise();
}

void Asura_StaticCorona_System::Shutdown()
{
    s_xHandler.Shutdown();
}

void Asura_StaticCorona_System::Reset()
{
    s_xHandler.Reset();
}

int Asura_StaticCorona_Handler::AllocateOnLoad(int iNumberOfCoronas)
{
    int iRetVal = m_iArraySize;
    IncreaseAllocation(iNumberOfCoronas);

    m_iNumberOfCoronas += iNumberOfCoronas;

    for (int i = iRetVal; i < m_iArraySize; i++) {
        m_pxCoronas[i].m_bNotAllocated = false;
    }
    return iRetVal;
}

bool Asura_StaticCorona_Handler::IncreaseAllocation(int iAmount)
{
    int iNewArraySize = m_iArraySize + iAmount;

    Asura_StaticCorona *pxNewCoronas;

    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_CORONA);

    pxNewCoronas = iNewArraySize == 0 ? 0 : new Asura_StaticCorona[iNewArraySize];

    Asura_ResourceAllocator::PopResource();

    if (!pxNewCoronas)
    {
        return false;
    }

    for (int i = 0; i < m_iArraySize; i++) {
        pxNewCoronas[i] = m_pxCoronas[i];
        pxNewCoronas[i].m_iCoronaHandle = m_pxCoronas[i].m_iCoronaHandle;
    }

    for (int i = m_iArraySize; i < iNewArraySize; i++) {
        pxNewCoronas[i].Initialise();
        pxNewCoronas[i].m_bNotAllocated = true;
    }

    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_CORONA);

    if (m_pxCoronas) { delete[] m_pxCoronas; m_pxCoronas = 0; }

    Asura_ResourceAllocator::PopResource();

    m_pxCoronas = pxNewCoronas;
    m_iArraySize = iNewArraySize;

    return true;
}

Asura_StaticCorona *Asura_StaticCorona_Handler::GetCorona(int iIndex)
{
    if (!m_pxCoronas)
    {
        return 0;
    }
    if (iIndex < 0 || iIndex >= m_iArraySize)
    {
        return 0;
    }
    if (m_pxCoronas[iIndex].m_bNotAllocated)
    {
        return 0;
    }
    return &m_pxCoronas[iIndex];
}

void Asura_StaticCorona::UpdateCorona()
{
    if (m_iTextureID != -1) {
        if (m_iCoronaHandle == -1) {
            if ((m_iCoronaHandle = Asura_Corona_System::s_xHandler.CreateCorona()) == -1)
                return;
        }

        Asura_Corona_System::s_xHandler.SetPosition(m_iCoronaHandle, m_xPosition);
        Asura_Corona_System::s_xHandler.SetDirection(m_iCoronaHandle, m_xDirection);
        Asura_Corona_System::s_xHandler.SetRadius(m_iCoronaHandle, m_fRadius);
        Asura_Corona_System::s_xHandler.SetTextureIndex(m_iCoronaHandle, m_iTextureID);
        Asura_Corona_System::s_xHandler.SetColour(m_iCoronaHandle, m_fRed, m_fGreen, m_fBlue);
        Asura_Corona_System::s_xHandler.SetFlag_UseDirectionEffect(m_iCoronaHandle, m_bUseDirectionEffect);
        Asura_Corona_System::s_xHandler.SetFlag_DontFadeWithDistance(m_iCoronaHandle, m_bDontFadeWithDistance);
        Asura_Corona_System::s_xHandler.SetFlag_DontFadeNear(m_iCoronaHandle, m_bDontFadeNear);
        Asura_Corona_System::s_xHandler.SetFlag_UseModuleLinking(m_iCoronaHandle, m_bUseModuleLinking);
        Asura_Corona_System::s_xHandler.SetVolumetricDepthScale(m_iCoronaHandle, m_fVolumetricDepthScale);
    } else {
        DeleteCorona();
    }
}
