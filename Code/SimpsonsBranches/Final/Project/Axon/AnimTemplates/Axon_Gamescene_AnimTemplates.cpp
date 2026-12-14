// Gamescene anim templates. A template is a list of entries (anim, death anim, flags) read from the chunk stream.
// Static / looping entries may give their own duration; a rigid template accumulates its entries' movement offsets;
// a fidget template picks a weighted random entry.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Gamescene_AnimTemplate_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Animation_System.h"
#include "Asura_Hierarchy.h"
#include "Asura_Maths.h"
#include "Asura_Random.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

inline void Axon_Gamescene_AnimTemplate_Entry::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion == 0)
    {
        xStream >> m_uAnimTemplateFlags;
        xStream >> m_uAnimHashID;
        xStream >> m_uAnimFilenameHashID;
        xStream >> m_uDeathAnimHashID;
        xStream >> m_uDeathAnimFilenameHashID;
    }
}

inline Axon_Gamescene_RigidAnimTemplate_Entry::Axon_Gamescene_RigidAnimTemplate_Entry()
    : m_xOrientationOffset(Asura_Maths::IdentityMatrix3x3), m_xPositionOffset(Asura_Maths::ZeroVector3)
{
}

Axon_Gamescene_StaticAnimTemplate_Entry::~Axon_Gamescene_StaticAnimTemplate_Entry()
{
}

void Axon_Gamescene_StaticAnimTemplate_Entry::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Axon_Gamescene_AnimTemplate_Entry::ReadFromChunkStream(xStream);
    if (iVersion == 0)
    {
        xStream >> m_fDuration;
        xStream >> m_uFidgetBehaviourID;
    }
}

unsigned int Axon_Gamescene_StaticAnimTemplate_Entry::GetFidgetBehaviourID() const
{
    if (m_fDuration == 0.0f)
    {
        return m_uFidgetBehaviourID;
    }
    return -1;
}

Axon_Gamescene_LoopingAnimTemplate_Entry::~Axon_Gamescene_LoopingAnimTemplate_Entry()
{
}

void Axon_Gamescene_LoopingAnimTemplate_Entry::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Axon_Gamescene_AnimTemplate_Entry::ReadFromChunkStream(xStream);
    if (iVersion == 0)
    {
        xStream >> m_fDuration;
    }
}

Axon_Gamescene_RigidAnimTemplate_Entry::~Axon_Gamescene_RigidAnimTemplate_Entry()
{
}

void Axon_Gamescene_RigidAnimTemplate_Entry::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Axon_Gamescene_AnimTemplate_Entry::ReadFromChunkStream(xStream);
    if (iVersion == 0)
    {
        xStream >> m_xOrientationOffset;
        xStream >> m_xPositionOffset;
    }
}

Axon_Gamescene_FidgetAnimTemplate_Entry::~Axon_Gamescene_FidgetAnimTemplate_Entry()
{
}

void Axon_Gamescene_FidgetAnimTemplate_Entry::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Axon_Gamescene_AnimTemplate_Entry::ReadFromChunkStream(xStream);
    if (iVersion == 0)
    {
        xStream >> m_fFidgetWeight;
    }
}

inline void Axon_Gamescene_AnimTemplate::Empty()
{
    while (m_pxFirstEntry)
    {
        Axon_Gamescene_AnimTemplate_Entry *pxEntry = m_pxFirstEntry;
        m_pxFirstEntry = pxEntry->m_pxNextEntry;
        delete pxEntry;
    }
}

Axon_Gamescene_AnimTemplate::~Axon_Gamescene_AnimTemplate()
{
    Empty();
}

void Axon_Gamescene_AnimTemplate::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion == 0)
    {
        xStream >> m_uUniqueID;
        xStream.ReadString(&m_xTemplateName);

        int iNumberOfEntries;
        xStream >> iNumberOfEntries;
        if (iNumberOfEntries)
        {
            Axon_Gamescene_AnimTemplate_Entry **ppxFirstEntry = &m_pxFirstEntry;
            while (iNumberOfEntries--)
            {
                switch (m_uTemplateType)
                {
                case 0:
                    *ppxFirstEntry = new Axon_Gamescene_StaticAnimTemplate_Entry;
                    break;
                case 1:
                    *ppxFirstEntry = new Axon_Gamescene_LoopingAnimTemplate_Entry;
                    break;
                case 2:
                    *ppxFirstEntry = new Axon_Gamescene_RigidAnimTemplate_Entry;
                    break;
                case 3:
                    *ppxFirstEntry = new Axon_Gamescene_FidgetAnimTemplate_Entry;
                    break;
                }
                (*ppxFirstEntry)->ReadFromChunkStream(xStream);
                ppxFirstEntry = &(*ppxFirstEntry)->m_pxNextEntry;
            }
        }
    }
}

Axon_Gamescene_AnimTemplate_Entry *Axon_Gamescene_AnimTemplate::GetCurrentEntry(float fTime) const
{
    Axon_Gamescene_AnimTemplate_Entry *pxCurrent = m_pxFirstEntry;
    while (pxCurrent)
    {
        if (pxCurrent->m_bTween)
        {
            fTime -= 0.2f;
            if (fTime <= 0.0f)
            {
                return pxCurrent;
            }
        }

        if (pxCurrent->m_bLoop)
        {
            float fDuration = 0.0f;
            if (m_uTemplateType == 0)
            {
                fDuration = static_cast<Axon_Gamescene_StaticAnimTemplate_Entry *>(pxCurrent)->m_fDuration;
            }
            else if (m_uTemplateType == 1)
            {
                fDuration = static_cast<Axon_Gamescene_LoopingAnimTemplate_Entry *>(pxCurrent)->m_fDuration;
            }

            if (fDuration == 0.0f)
            {
                return pxCurrent;
            }

            if (pxCurrent->m_bLoopTimeInSeconds)
            {
                fTime -= fDuration;
            }
            else
            {
                Asura_Hierarchy_Anim *pxAnim = Asura_Animation_System::s_xHandler.GetAnimByHash(pxCurrent->m_uAnimHashID);
                if (pxAnim)
                {
                    fTime -= fDuration * pxAnim->Duration;
                }
            }

            if (fTime <= 0.0f)
            {
                return pxCurrent;
            }
        }
        else
        {
            Asura_Hierarchy_Anim *pxAnim = Asura_Animation_System::s_xHandler.GetAnimByHash(pxCurrent->m_uAnimHashID);
            if (pxAnim)
            {
                fTime -= pxAnim->Duration;
            }

            if (fTime <= 0.0f)
            {
                return pxCurrent;
            }
        }

        pxCurrent = pxCurrent->m_pxNextEntry;
    }
    return 0;
}

void Axon_Gamescene_AnimTemplate::GetMovementOffset(float fTime, Asura_Vector_3 &xPosOffset, Asura_Matrix_3x3 &xOriOffset) const
{
    xPosOffset.Zero();
    xOriOffset.Identity();
}

Axon_Gamescene_StaticAnimTemplate::Axon_Gamescene_StaticAnimTemplate() : Axon_Gamescene_AnimTemplate(0)
{
}

Axon_Gamescene_StaticAnimTemplate::~Axon_Gamescene_StaticAnimTemplate()
{
}

void Axon_Gamescene_StaticAnimTemplate::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Axon_Gamescene_AnimTemplate::ReadFromChunkStream(xStream);
}

Axon_Gamescene_LoopingAnimTemplate::Axon_Gamescene_LoopingAnimTemplate() : Axon_Gamescene_AnimTemplate(1)
{
}

Axon_Gamescene_LoopingAnimTemplate::~Axon_Gamescene_LoopingAnimTemplate()
{
}

void Axon_Gamescene_LoopingAnimTemplate::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Axon_Gamescene_AnimTemplate::ReadFromChunkStream(xStream);
}

Axon_Gamescene_RigidAnimTemplate::Axon_Gamescene_RigidAnimTemplate() : Axon_Gamescene_AnimTemplate(2)
{
}

Axon_Gamescene_RigidAnimTemplate::~Axon_Gamescene_RigidAnimTemplate()
{
}

void Axon_Gamescene_RigidAnimTemplate::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Axon_Gamescene_AnimTemplate::ReadFromChunkStream(xStream);
}

void Axon_Gamescene_RigidAnimTemplate::GetMovementOffset(float fTime, Asura_Vector_3 &xPosOffset,
                                                         Asura_Matrix_3x3 &xOriOffset) const
{
    Axon_Gamescene_AnimTemplate::GetMovementOffset(fTime, xPosOffset, xOriOffset);

    Axon_Gamescene_AnimTemplate_Entry *pxCurrent = m_pxFirstEntry;
    while (pxCurrent)
    {
        if (pxCurrent->m_bTween)
        {
            fTime -= 0.2f;
        }
        if (fTime <= 0.0f)
        {
            return;
        }

        Asura_Hierarchy_Anim *pxAnim = Asura_Animation_System::s_xHandler.GetAnimByHash(pxCurrent->m_uAnimHashID);
        if (pxAnim)
        {
            float fProportion = Asura_Maths::ClampToRange(fTime / pxAnim->Duration, 0.0f, 1.0f);
            Asura_Vector_3 xMovementPos;
            Asura_Quat xMovementQuat;
            if (pxAnim->GetMovementOffset(0, fProportion, &xMovementPos, &xMovementQuat, false))
            {
                Asura_Matrix_3x3 xMovementMatrix;
                xMovementQuat.ToMatrix(xMovementMatrix);
                xPosOffset += xMovementPos * xOriOffset;
                xOriOffset = xOriOffset * xMovementMatrix;
            }

            fTime -= pxAnim->Duration;
            if (fTime < 0.0f)
            {
                return;
            }
        }

        pxCurrent = pxCurrent->m_pxNextEntry;
    }
}

Axon_Gamescene_FidgetAnimTemplate::Axon_Gamescene_FidgetAnimTemplate()
    : Axon_Gamescene_AnimTemplate(3), m_fMaxFidgetDelay(30.0f), m_fMinFidgetDelay(10.0f), m_fTotalWeighting(0.0f)
{
}

Axon_Gamescene_FidgetAnimTemplate::~Axon_Gamescene_FidgetAnimTemplate()
{
}

void Axon_Gamescene_FidgetAnimTemplate::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Axon_Gamescene_AnimTemplate::ReadFromChunkStream(xStream);
    if (iVersion == 0)
    {
        xStream >> m_fMaxFidgetDelay;
        xStream >> m_fMinFidgetDelay;
        xStream >> m_fTotalWeighting;
    }
}

Axon_Gamescene_FidgetAnimTemplate_Entry *Axon_Gamescene_FidgetAnimTemplate::ChooseFidget()
{
    float fRandom = m_fTotalWeighting * Asura_Random::GetFloat(0.0f, 1.0f);
    Axon_Gamescene_FidgetAnimTemplate_Entry *pxEntry = static_cast<Axon_Gamescene_FidgetAnimTemplate_Entry *>(m_pxFirstEntry);
    while (pxEntry)
    {
        fRandom -= pxEntry->m_fFidgetWeight;
        if (fRandom < 0.0f)
        {
            return pxEntry;
        }
        if (pxEntry->m_pxNextEntry)
        {
            pxEntry = static_cast<Axon_Gamescene_FidgetAnimTemplate_Entry *>(pxEntry->m_pxNextEntry);
        }
        else
        {
            return pxEntry;
        }
    }
    return 0;
}
