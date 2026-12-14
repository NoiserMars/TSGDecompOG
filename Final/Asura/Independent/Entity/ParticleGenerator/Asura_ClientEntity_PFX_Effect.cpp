// Client particle-effect entity. Reads the server's chunk record (orientation as a compressed quaternion); starts its
// effect while active, retriggering on a random or immediate timer when it ends. Messages: 3 / 4 on / off, 2 destroy,
// 127 on with the server's elapsed time. Position, orientation and module linking go through to the running effect.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_PFX_Effect.h"
#include "Asura_ServerEntity_PFX_Effect.h"
#include "Asura_Comp_Quat_Fast.h"
#include "Asura_Entity_Server.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Message.h"
#include "MSL_math.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ClientEntity_PFX_Effect>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ClientEntity_PFX_Effect> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ClientEntity_PFX_Effect>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The effect list has 32 buckets.
Asura_Hashed_List<Asura_ClientEntity_PFX_Effect> Asura_ClientEntity_PFX_Effect::s_xList(5);

Asura_ClientEntity_PFX_Effect::Asura_ClientEntity_PFX_Effect(const char *&pcChunkBuffer)
    : m_iEffectID(0), m_uFlags(0), m_fMinRetriggerTime(0.0f), m_fMaxRetriggerTime(0.0f), m_fTriggerTimer(0.0f)
{
    Classification = AsuraEntityClass_PFX_Effect;

    int iChunkVersion;
    iChunkVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);

    if (iChunkVersion >= 9) {
        Asura_Entity_Server::SkipDataInChunkBuffer(pcChunkBuffer);
    }

    if (iChunkVersion >= 8 && iChunkVersion <= 9) {
        Asura_Entity_PFX_Effect_ChunkData xChunkData;
        xChunkData = *(const Asura_Entity_PFX_Effect_ChunkData *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Entity_PFX_Effect_ChunkData);

        m_xCurrentPosition = xChunkData.m_xPosition;

        Asura_Quat xTempQuat;
        xChunkData.m_xOrientation.ToQuat(xTempQuat);
        xTempQuat.ToMatrix(m_xCurrentOrientation);

        m_uEffectTemplateHash = xChunkData.m_uEffectTemplateHash;

        m_xCollisionPosition = xChunkData.m_xCollisionPosition;
        m_xCollisionDirection = xChunkData.m_xCollisionDirection;

        if (xChunkData.m_bActive) {
            m_bEffectActive = true;
            m_bStartsActive = true;
        }

        m_fStartTime = xChunkData.m_fTimeSinceLastActivateMessage;

        if (xChunkData.m_bIgnoreModuleLinking) {
            m_bIgnoreModuleLinking = true;
        }
        if (xChunkData.m_bSkyboxEffect) {
            m_bSkyboxEffect = true;
        }
        if (xChunkData.m_bWaterDistorterEffect) {
            m_bWaterDistorterEffect = true;
        }

        m_fMinRetriggerTime = xChunkData.m_fMinRetriggerTime;
        m_fMaxRetriggerTime = xChunkData.m_fMaxRetriggerTime;

        m_xSourceVolume.ProcessFromChunkBuffer(pcChunkBuffer);
    } else if (iChunkVersion == 7) {
        Asura_Entity_PFX_Effect_ChunkData_V7 xChunkData;
        xChunkData = *(const Asura_Entity_PFX_Effect_ChunkData_V7 *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Entity_PFX_Effect_ChunkData_V7);

        m_xCurrentPosition = xChunkData.m_xPosition;

        Asura_Quat xTempQuat;
        xChunkData.m_xOrientation.ToQuat(xTempQuat);
        xTempQuat.ToMatrix(m_xCurrentOrientation);

        m_uEffectTemplateHash = xChunkData.m_uEffectTemplateHash;

        m_xCollisionPosition = xChunkData.m_xCollisionPosition;
        m_xCollisionDirection = xChunkData.m_xCollisionDirection;

        if (xChunkData.m_bActive) {
            m_bEffectActive = true;
            m_bStartsActive = true;
        }

        m_fStartTime = xChunkData.m_fTimeSinceLastActivateMessage;

        if (xChunkData.m_bIgnoreModuleLinking) {
            m_bIgnoreModuleLinking = true;
        }
        if (xChunkData.m_bSkyboxEffect) {
            m_bSkyboxEffect = true;
        }

        m_xSourceVolume.ProcessFromChunkBuffer(pcChunkBuffer);
    }

    s_xList.AddToList(this);
}

Asura_ClientEntity_PFX_Effect::~Asura_ClientEntity_PFX_Effect()
{
    StopEffect(true);
    s_xList.RemoveFromList(this);
}

bool Asura_ClientEntity_PFX_Effect::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_ACTIVATE:
            m_bEffectActive = true;
            m_fStartTime = 0.0f;
            m_fTriggerTimer = 0.0f;
            return true;

        case ASURA_MSG_DEACTIVATE:
            m_bEffectActive = false;
            return true;

        case ASURA_MSG_DESTRUCT:
            StopEffect(true);
            SetAsDestroyed();
            return true;

        case ASURA_MSG_PFX_START: {
            float *pfStartTime = (float *)pxMessage->m_pData;
            if (pfStartTime) {
                m_fStartTime = *pfStartTime;
            } else {
                m_fStartTime = 0.0f;
            }
            m_bEffectActive = true;
            m_fTriggerTimer = 0.0f;
            return true;
        }
        }
    }

    return false;
}

void Asura_ClientEntity_PFX_Effect::Render()
{
    PerFrameUpdate();
}

void Asura_ClientEntity_PFX_Effect::PerFrameUpdate()
{
    if (m_bEffectActive) {
        if (!m_iEffectID || m_bEffectStopping) {
            m_fTriggerTimer -= Asura_Timers::GetGameTimeSlice();
            if (m_fTriggerTimer <= 0.0f) {
                StartEffect();
            }
        } else {
            Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
            if (!pxEffect) {
                if (IsRandomRetrigger()) {
                    m_fTriggerTimer = Asura_Random::GetFloat(m_fMinRetriggerTime, m_fMaxRetriggerTime);
                } else if (!m_bDeactivateOnEffectLost) {
                    m_fTriggerTimer = 0.0f;
                } else {
                    m_bEffectActive = false;
                }
                m_iEffectID = 0;
            }
        }
    } else {
        if (m_iEffectID && !m_bEffectStopping) {
            StopEffect(false);
        }
    }
}

unsigned int Asura_ClientEntity_PFX_Effect::CreateEffect(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                                                         unsigned int uTemplate, const Asura_PFX_Volume *pxVolumeOverride)
{
    return Asura_PFX_Entity_Effect::Create(xPosition, xDirection, uTemplate, pxVolumeOverride, 15);
}

void Asura_ClientEntity_PFX_Effect::StartEffect()
{
    if (m_iEffectID) {
        StopEffect(true);
    }

    m_bEffectStopping = false;
    m_fTriggerTimer = 0.0f;

    Asura_PFX_Effect_Template *pxEffectTemplate = Asura_PFX_System::GetEffectTempByHash(m_uEffectTemplateHash);
    if (m_fStartTime > 0.0f && !IsRandomRetrigger()) {
        if (pxEffectTemplate) {
            if (pxEffectTemplate->m_bLooping) {
                m_fStartTime = fmod(m_fStartTime, pxEffectTemplate->m_fLifeTime);
            } else if (m_fStartTime >= pxEffectTemplate->m_fLifeTime) {
                m_bEffectActive = false;
                return;
            }
        }
    }

    if (m_xSourceVolume.m_eType) {
        m_iEffectID = CreateEffect(m_xCurrentPosition, m_xCurrentOrientation, m_uEffectTemplateHash, &m_xSourceVolume);
    } else {
        m_iEffectID = CreateEffect(m_xCurrentPosition, m_xCurrentOrientation, m_uEffectTemplateHash, 0);
    }

    m_bEffectActive = true;

    Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
    if (pxEffect) {
        pxEffect->SetCollisionPlane(m_xCollisionPosition, m_xCollisionDirection);
        pxEffect->SetIgnoreModuleLinking(m_bIgnoreModuleLinking);
        pxEffect->SetSkyboxEffect(m_bSkyboxEffect);
        pxEffect->SetWaterDistorterEffect(m_bWaterDistorterEffect);

        if (pxEffectTemplate) {
            if (m_fStartTime > 0.0f) {
                pxEffect->SetAge(m_fStartTime / pxEffectTemplate->m_fLifeTime);
            }
            m_bDeactivateOnEffectLost = !pxEffectTemplate->m_bLooping;
        }
    }
}

void Asura_ClientEntity_PFX_Effect::SetPositionAndOrientation(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                                                              bool bTeleport)
{
    m_xCurrentPosition = xPosition;
    m_xCurrentOrientation = xOrient;

    Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
    if (pxEffect) {
        pxEffect->SetPosition(xPosition, xOrient, bTeleport);
    }
}

void Asura_ClientEntity_PFX_Effect::Activate(bool bActive)
{
    m_bEffectActive = bActive;
    m_fStartTime = 0.0f;
    m_fTriggerTimer = 0.0f;

    if (bActive) {
        if (m_iEffectID || m_bEffectStopping) {
            StartEffect();
        }
    } else {
        StopEffect(false);
    }
}

void Asura_ClientEntity_PFX_Effect::SetIgnoreModuleLinking(bool bIgnore)
{
    m_bIgnoreModuleLinking = bIgnore;

    if (m_iEffectID) {
        Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
        if (pxEffect) {
            pxEffect->SetIgnoreModuleLinking(bIgnore);
        }
    }
}
