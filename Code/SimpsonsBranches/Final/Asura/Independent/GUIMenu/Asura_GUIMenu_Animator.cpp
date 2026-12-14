// GUI menu animators. The sequence store holds keyframed sequences read from the menu chunks, found by hash. An
// animator plays one sequence on a menu object and gives the interpolated frame data at its current time.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_Animator.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Hash.h"
#include "Asura_Mem.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Every sequence, by the hash of its name.
static Asura_TemplateHashTree<Asura_GUIMenu_Animator_Sequence *> g_xSequenceTree;
// Set while the store deletes its sequences, so they don't unlink themselves from the tree.
static bool g_bShuttingDown;

// Reads a run of values from the stream.
template <class T> static inline void ReadFrames(Asura_Chunk_Stream &xStream, T *pData, unsigned int uCount)
{
    for (unsigned int i = 0; i < uCount; i++)
        xStream >> pData[i];
}

inline void *Asura_GUIMenu_Animator_Sequence::AllocateFrameData(unsigned int uNumberOfFrames,
                                                               ASURA_GUIMENU_ANIMATOR_DATA_TYPE eType)
{
    unsigned int uDataSize = GetFrameDataSize(eType);
    if (uDataSize == 0)
        return 0;
    void *pData;
    unsigned int uBytes = uDataSize * uNumberOfFrames;
    pData = new char[uBytes];
    memset(pData, 0, uBytes);
    return pData;
}

Asura_GUIMenu_Animator_Sequence::Asura_GUIMenu_Animator_Sequence(const char *pcName)
    : m_uStateFlags(0), m_uModifyType(0), m_eDataType(ASURA_GUIMENU_ANIMATOR_DATA_TYPE_INVALID), m_uNumberOfFrames(0),
      m_pfFrameTimes(0), m_pFrameData(0), m_fDuration(0.0f), m_uFlags(0)
{
    m_uHashID = Asura_GetHashID(pcName);
    g_xSequenceTree.AddNode(m_uHashID, this);
}

bool Asura_GUIMenu_Animator_Sequence::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion != 0) {
        return false;
    }

    xStream >> m_uStateFlags;
    xStream >> m_uModifyType;
    xStream.Read(4, &m_eDataType);
    xStream >> m_uNumberOfFrames;

    m_pfFrameTimes = new float[m_uNumberOfFrames];
    m_pFrameData = AllocateFrameData(m_uNumberOfFrames, m_eDataType);

    {
        ReadFrames(xStream, m_pfFrameTimes, m_uNumberOfFrames);
    }

    switch (m_eDataType) {
    case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_FLOAT: {
        ReadFrames(xStream, (float *)m_pFrameData, m_uNumberOfFrames);
        break;
    }
    case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_INT: {
        ReadFrames(xStream, (int *)m_pFrameData, m_uNumberOfFrames);
        break;
    }
    case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_VECTOR2: {
        ReadFrames(xStream, (Asura_Vector_2 *)m_pFrameData, m_uNumberOfFrames);
        break;
    }
    case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_UVSET: {
        ReadFrames(xStream, (float *)m_pFrameData, 4 * m_uNumberOfFrames);
        break;
    }
    case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_RGBA: {
        ReadFrames(xStream, (float *)m_pFrameData, 4 * m_uNumberOfFrames);
        break;
    }
    }

    xStream >> m_fDuration;
    xStream >> m_uFlags;

    return true;
}

// Reads past a sequence that is already stored.
bool Asura_GUIMenu_Animator_Sequence::SkipChunkData(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion != 0) {
        return false;
    }

    unsigned int uStateFlags;
    unsigned int uDataToModify;
    ASURA_GUIMENU_ANIMATOR_DATA_TYPE eDataType;
    unsigned int uNumberOfFrames;
    float fDuration;
    unsigned int uFlags;

    xStream >> uStateFlags;
    xStream >> uDataToModify;
    xStream.Read(4, &eDataType);
    xStream >> uNumberOfFrames;

    xStream.Skip(4 * uNumberOfFrames);
    xStream.Skip(uNumberOfFrames * GetFrameDataSize(eDataType));

    xStream >> fDuration;
    xStream >> uFlags;

    return true;
}

Asura_GUIMenu_Animator::Asura_GUIMenu_Animator()
{
    m_pxSequence = 0;
    m_fTimer = 0.0f;
    m_fSpeed = 1.0f;
    m_uFrameStamp = 0xFFFFFFFF;
}

// Takes the other animator's sequence and speed; restarts from the beginning.
Asura_GUIMenu_Animator &Asura_GUIMenu_Animator::operator=(const Asura_GUIMenu_Animator &xOther)
{
    if (this != &xOther) {
        m_pxSequence = xOther.m_pxSequence;
        m_fTimer = 0.0f;
        m_fSpeed = xOther.m_fSpeed;
        m_uFrameStamp = 0xFFFFFFFF;
    }
    return *this;
}

bool Asura_GUIMenu_Animator::ShouldUseAnimator(unsigned int uStateFlags) const
{
    return (uStateFlags & GetStateFlags()) != 0;
}

unsigned int Asura_GUIMenu_Animator::GetStateFlags() const
{
    if (m_pxSequence)
        return m_pxSequence->GetStateFlags();
    return 0;
}

unsigned int Asura_GUIMenu_Animator::GetModifyType() const
{
    if (m_pxSequence)
        return m_pxSequence->GetModifyType();
    return 0;
}

bool Asura_GUIMenu_Animator::IsLooping() const
{
    if (m_pxSequence)
        return m_pxSequence->GetLoop() || m_pxSequence->GetLoopBackAndForth();
    return false;
}

// The time one play takes at the animator's speed.
float Asura_GUIMenu_Animator::GetDuration() const
{
    if (m_pxSequence && m_fSpeed != 0.0f)
        return Asura_Maths::Abs(m_pxSequence->GetDuration() / m_fSpeed);
    return 0.0f;
}

Asura_Vector_2 Asura_GUIMenu_Animator::GetVector2Data()
{
    unsigned int uFrame;
    unsigned int uNextFrame;
    float fLerp;

    if (Update(uFrame, uNextFrame, fLerp)) {
        const void *pFrame = m_pxSequence->GetFrameData(uFrame);
        if (fLerp != 0.0f) {
            const void *pNextFrame = m_pxSequence->GetFrameData(uNextFrame);
            return (*(const Asura_Vector_2 *)pFrame) + ((*(const Asura_Vector_2 *)pNextFrame) - (*(const Asura_Vector_2 *)pFrame)) * fLerp;
        } else {
            return *(const Asura_Vector_2 *)pFrame;
        }
    }
    return Asura_Maths::ZeroVector2;
}

float Asura_GUIMenu_Animator::GetFloatData()
{
    unsigned int uFrame;
    unsigned int uNextFrame;
    float fLerp;

    if (Update(uFrame, uNextFrame, fLerp)) {
        const float *pfFrame = (const float *)m_pxSequence->GetFrameData(uFrame);
        if (fLerp != 0.0f) {
            const float *pfNextFrame = (const float *)m_pxSequence->GetFrameData(uNextFrame);
            return *pfFrame + fLerp * (*pfNextFrame - *pfFrame);
        } else {
            return *pfFrame;
        }
    }
    return 0.0f;
}

Asura_GUIMenu_UV_Set Asura_GUIMenu_Animator::GetUVSetData()
{
    unsigned int uFrame;
    unsigned int uNextFrame;
    float fLerp;

    if (Update(uFrame, uNextFrame, fLerp)) {
        const void *pFrame = m_pxSequence->GetFrameData(uFrame);
        if (fLerp != 0.0f) {
            const void *pNextFrame = m_pxSequence->GetFrameData(uNextFrame);
            Asura_GUIMenu_UV_Set xUVSet;
            xUVSet.xUV0.u = ((const Asura_GUIMenu_UV_Set *)pFrame)->xUV0.u + fLerp * (((const Asura_GUIMenu_UV_Set *)pNextFrame)->xUV0.u - ((const Asura_GUIMenu_UV_Set *)pFrame)->xUV0.u);
            xUVSet.xUV0.v = ((const Asura_GUIMenu_UV_Set *)pFrame)->xUV0.v + fLerp * (((const Asura_GUIMenu_UV_Set *)pNextFrame)->xUV0.v - ((const Asura_GUIMenu_UV_Set *)pFrame)->xUV0.v);
            xUVSet.xUV1.u = ((const Asura_GUIMenu_UV_Set *)pFrame)->xUV1.u + fLerp * (((const Asura_GUIMenu_UV_Set *)pNextFrame)->xUV1.u - ((const Asura_GUIMenu_UV_Set *)pFrame)->xUV1.u);
            xUVSet.xUV1.v = ((const Asura_GUIMenu_UV_Set *)pFrame)->xUV1.v + fLerp * (((const Asura_GUIMenu_UV_Set *)pNextFrame)->xUV1.v - ((const Asura_GUIMenu_UV_Set *)pFrame)->xUV1.v);
            return xUVSet;
        } else {
            return (*(const Asura_GUIMenu_UV_Set *)pFrame);
        }
    }
    Asura_GUIMenu_UV_Set xZero;
    xZero.xUV0.u = 0.0f;
    xZero.xUV0.v = 0.0f;
    xZero.xUV1.u = 0.0f;
    xZero.xUV1.v = 0.0f;
    return xZero;
}

Asura_RGBA Asura_GUIMenu_Animator::GetRGBAData()
{
    unsigned int uFrame;
    unsigned int uNextFrame;
    float fLerp;

    if (Update(uFrame, uNextFrame, fLerp)) {
        const void *pFrame = m_pxSequence->GetFrameData(uFrame);
        if (fLerp != 0.0f) {
            const void *pNextFrame = m_pxSequence->GetFrameData(uNextFrame);
            Asura_RGBA xColour;
            xColour.m_fR = (*(const Asura_RGBA *)pFrame).m_fR + fLerp * ((*(const Asura_RGBA *)pNextFrame).m_fR - (*(const Asura_RGBA *)pFrame).m_fR);
            xColour.m_fG = (*(const Asura_RGBA *)pFrame).m_fG + fLerp * ((*(const Asura_RGBA *)pNextFrame).m_fG - (*(const Asura_RGBA *)pFrame).m_fG);
            xColour.m_fB = (*(const Asura_RGBA *)pFrame).m_fB + fLerp * ((*(const Asura_RGBA *)pNextFrame).m_fB - (*(const Asura_RGBA *)pFrame).m_fB);
            xColour.m_fA = (*(const Asura_RGBA *)pFrame).m_fA + fLerp * ((*(const Asura_RGBA *)pNextFrame).m_fA - (*(const Asura_RGBA *)pFrame).m_fA);
            return xColour;
        } else {
            return (*(const Asura_RGBA *)pFrame);
        }
    }
    return Asura_RGBA(1.0f, 1.0f, 1.0f, 1.0f);
}

// Advances the timer once a frame at the animator's speed (wraps when looping, or runs back and forth). Gives the frame
// at the timer, the next frame and the blend between them.
bool Asura_GUIMenu_Animator::Update(unsigned int &uFrameOut, unsigned int &uNextFrameOut, float &fLerpOut)
{
    const Asura_GUIMenu_Animator_Sequence *pxSeq = m_pxSequence;

    if (!pxSeq) {
        return false;
    }

    float fTimer;
    float fDuration = pxSeq->GetDuration();

    fTimer = m_fTimer;

    if (m_fSpeed != 0.0f && m_uFrameStamp != Asura_Timers::GetFrameNumber()) {
        fTimer += m_fSpeed * Asura_Timers::GetFrameTime();
        m_uFrameStamp = Asura_Timers::GetFrameNumber();
    }

    float fModifiedDuration = pxSeq->GetLoopBackAndForth() ? 2.0f * fDuration : fDuration;

    if (fTimer > fModifiedDuration) {
        if (pxSeq->GetLoop() || pxSeq->GetLoopBackAndForth()) {
            if (fModifiedDuration) {
                fTimer -= fModifiedDuration * (float)(int)(fTimer / fModifiedDuration);
                fTimer = Asura_Maths::ClampToRange(fTimer, 0.0f, fModifiedDuration);
            } else {
                fTimer = 0.0f;
            }
        } else {
            fTimer = fModifiedDuration;
        }
    } else if (fTimer < 0.0f) {
        if (pxSeq->GetLoop() || pxSeq->GetLoopBackAndForth()) {
            if (fModifiedDuration) {
                fTimer -= fModifiedDuration * ((float)(int)(fTimer / fModifiedDuration) - 1.0f);
                fTimer = Asura_Maths::ClampToRange(fTimer, 0.0f, fModifiedDuration);
            } else {
                fTimer = 0.0f;
            }
        } else {
            fTimer = 0.0f;
        }
    }

    m_fTimer = fTimer;

    if (pxSeq->GetLoopBackAndForth() && fTimer > fDuration) {
        fTimer = Asura_Maths::ClampToRange(fModifiedDuration - fTimer, 0.0f, fDuration);
    }

    float fProportionalTime = fTimer / fDuration;

    unsigned int uFrame;
    for (uFrame = pxSeq->GetNumberOfFrames() - 1; uFrame > 0; uFrame--) {
        if (pxSeq->GetFrameTime(uFrame) <= fProportionalTime)
            break;
    }

    if (pxSeq->GetInterpolate()) {
        if (uFrame != pxSeq->GetNumberOfFrames() - 1) {
            float fFrameTime = pxSeq->GetFrameTime(uFrame);
            float fNextFrameTime = pxSeq->GetFrameTime(uFrame + 1);
            float fFrameDuration = fNextFrameTime - fFrameTime;
            float fLerp = (fProportionalTime - fFrameTime) / fFrameDuration;
            fLerpOut = Asura_Maths::ClampToRange(fLerp, 0.0f, 1.0f);
            uFrameOut = uFrame;
            uNextFrameOut = uFrame + 1;
        } else {
            fLerpOut = 0.0f;
            uFrameOut = uFrame;
            uNextFrameOut = uFrame;
        }
    } else {
        fLerpOut = 0.0f;
        uFrameOut = uFrame;
        uNextFrameOut = uFrame;
    }

    return true;
}

bool Asura_GUIMenu_Animator::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion > 1) {
        return false;
    }

    char acSequenceName[128];
    xStream.ReadString(acSequenceName, 128);
    m_pxSequence = Asura_GUIMenu_Animator_Storage::FindSequence(Asura_GetHashID(acSequenceName));
    xStream >> m_fSpeed;
    if (uVersion >= 1)
        xStream.Skip(4);

    return true;
}

void Asura_GUIMenu_Animator_Storage::Initialise()
{
}

void Asura_GUIMenu_Animator_Storage::Reset()
{
    Shutdown();
}

void Asura_GUIMenu_Animator_Storage::Shutdown()
{
    g_bShuttingDown = true;
    g_xSequenceTree.Traverse(DeleteSequence);
    g_xSequenceTree.Reset();
    g_bShuttingDown = false;
}

const Asura_GUIMenu_Animator_Sequence *Asura_GUIMenu_Animator_Storage::FindSequence(unsigned int uHash)
{
    Asura_GUIMenu_Animator_Sequence **ppxSeq = g_xSequenceTree.GetDataByHash(uHash, true);
    if (ppxSeq)
        return *ppxSeq;
    return 0;
}

void Asura_GUIMenu_Animator_Storage::DeleteSequence(unsigned int uHash, Asura_GUIMenu_Animator_Sequence **ppxSeq)
{
    Asura_GUIMenu_Animator_Sequence *pxSeq = *ppxSeq;
    if (!pxSeq)
        return;
    if (!g_bShuttingDown)
        g_xSequenceTree.DeleteNodeByHash(pxSeq->GetHashID());
    delete[] pxSeq->m_pfFrameTimes;
    delete[] (char *)pxSeq->m_pFrameData;
    delete pxSeq;
}
