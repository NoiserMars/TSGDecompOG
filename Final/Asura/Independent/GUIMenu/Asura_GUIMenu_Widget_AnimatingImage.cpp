// GUI animating image. Up to eight frames (each a texture of one of its image elements, with a screen rect and UVs)
// and up to four sequences of frame indices, each with its own rate. Update steps the current frame of the current
// sequence (one shot, loop or ping-pong, with a repeat count); Render draws it as one overlay quad at the widget's
// world position. GUI notifications start the animation (forwards or backwards) and stop it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_AnimatingImage.h"
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_RGBA_Packing.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_Texture_Management.h"
#include "Asura_Chunk_Stream.h"

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Frames start with no texture and the full texture; sequences start empty.
Asura_GUIMenu_Widget_AnimatingImage::Asura_GUIMenu_Widget_AnimatingImage()
    : m_fFPSScale(1.0f), m_fTimeLapse(0.0f), m_uFrameCount(0), m_uCurrentFrame(0), m_uAnimMode(ASURA_GUIMENU_ANIMMODE_NONE),
      m_iPingPongDir(0), m_uStoredRepeatCount(0), m_uCurrentRepeatCount(0), m_iAnimDirection(1),
      m_iCurrentAnimSequence(-1)
{
    unsigned int i;

    m_uType = 2007;

    for (i = 0; i < 8; i++)
    {
        m_axFrameInfo[i].uTexureID = 0xFFFFFFFF;

        m_axFrameInfo[i].axUV[0].u = m_axFrameInfo[i].axUV[0].v = 0.0f;
        m_axFrameInfo[i].axUV[1].u = m_axFrameInfo[i].axUV[1].v = 1.0f;

        m_axFrameInfo[i].uHashTextureName = 0;
    }

    for (i = 0; i < 4; i++)
    {
        m_axAnimSequence[i].fFPS = 0.0f;
        m_axAnimSequence[i].puSequenceFrameId = 0;
        m_axAnimSequence[i].uMaxNumberFrames = 0;
        m_axAnimSequence[i].uCurrentNumFrames = 0;
    }
}

// Frees every sequence's frame list.
Asura_GUIMenu_Widget_AnimatingImage::~Asura_GUIMenu_Widget_AnimatingImage()
{
    unsigned int i;

    for (i = 0; i < 4; i++)
    {
        DestroySequence(i);
    }
}

// Draws the current frame as one overlay quad in the widget's colour at its world position.
void Asura_GUIMenu_Widget_AnimatingImage::Render(unsigned int uState)
{
    Asura_Overlay_Quad xQuad;

    if (IsValidAnimSequence(m_iCurrentAnimSequence) == true)
    {
        ANIMIMAGE_FRAME *pxFrame = &m_axFrameInfo[m_uCurrentFrame];

        Asura_Vector_3 xPos = GetWorldPos();
        Asura_RGBA col = GetColour();
        xQuad.Colour = PackColour(col);

        xQuad.m_bNonRotated = true;
        xQuad.m_bGouraudShaded = false;
        xQuad.TextureIndex = pxFrame->uTexureID;
        xQuad.TranslucencyMode = GetTranslucencyMode();

        xQuad.SetRectXY(xPos.x + pxFrame->xRect.MinX - 0.5f, xPos.y + pxFrame->xRect.MinY - 0.5f, pxFrame->xRect.MaxX,
                        pxFrame->xRect.MaxY);

        xQuad.U[0] = pxFrame->axUV[0].u;
        xQuad.V[0] = pxFrame->axUV[0].v;

        xQuad.U[1] = pxFrame->axUV[1].u;
        xQuad.V[1] = pxFrame->axUV[0].v;

        xQuad.U[2] = pxFrame->axUV[1].u;
        xQuad.V[2] = pxFrame->axUV[1].v;

        xQuad.U[3] = pxFrame->axUV[0].u;
        xQuad.V[3] = pxFrame->axUV[1].v;

        xQuad.Render(true);
    }
}

// Steps the current sequence by the elapsed time, one frame per frame time. At the end, by mode: one-shot stops, loop
// restarts, ping-pong turns round. Each pass uses up one repeat.
void Asura_GUIMenu_Widget_AnimatingImage::Update(float fElapsedTime)
{
    bool bLooped = false;
    ANIMIMAGE_SEQUENCE *pxSeq;
    float fFPSScale = m_fFPSScale;

    Asura_GUIMenu_Widget_Base::Update(fElapsedTime);

    if (fFPSScale > 0.0f && IsValidAnimSequence(m_iCurrentAnimSequence) == true)
    {
        pxSeq = &m_axAnimSequence[m_iCurrentAnimSequence];

        float fTimeSwap = 1.0f / (pxSeq->fFPS * fFPSScale);

        m_fTimeLapse += fElapsedTime;

        while (m_fTimeLapse > fTimeSwap)
        {
            m_fTimeLapse -= fTimeSwap;

            switch (m_uAnimMode)
            {
            case ASURA_GUIMENU_ANIMMODE_ONESHOT:
                m_uCurrentFrame += m_iAnimDirection;

                if (m_iAnimDirection > 0)
                {
                    if (m_uCurrentFrame >= pxSeq->uCurrentNumFrames)
                    {
                        m_uCurrentFrame = pxSeq->uCurrentNumFrames - 1;
                        m_uAnimMode = ASURA_GUIMENU_ANIMMODE_NONE;
                    }
                }
                else
                {
                    if (m_uCurrentFrame == 0)
                    {
                        m_uCurrentFrame = 0;
                        m_uAnimMode = ASURA_GUIMENU_ANIMMODE_NONE;
                    }
                }
                break;

            case ASURA_GUIMENU_ANIMMODE_LOOP:
                if (m_uCurrentRepeatCount != 0)
                {
                    m_uCurrentFrame += m_iAnimDirection;

                    if (m_uCurrentFrame >= pxSeq->uCurrentNumFrames) bLooped = true;

                    if (m_uCurrentRepeatCount != 0xFFFF && bLooped == true)
                    {
                        m_uCurrentRepeatCount--;
                        if (m_uCurrentRepeatCount == 0)
                        {
                            m_uAnimMode = ASURA_GUIMENU_ANIMMODE_NONE;

                            if (m_iAnimDirection > 0)
                            {
                                m_uCurrentFrame = pxSeq->uCurrentNumFrames - 1;
                            }
                            else
                            {
                                m_uCurrentFrame = 0;
                            }

                            break;
                        }
                    }

                    m_uCurrentFrame %= pxSeq->uCurrentNumFrames;
                }
                break;

            case ASURA_GUIMENU_ANIMMODE_PINGPONG:
                if (m_uCurrentRepeatCount != 0)
                {
                    m_uCurrentFrame += m_iPingPongDir * m_iAnimDirection;

                    if (m_uCurrentFrame == pxSeq->uCurrentNumFrames - 1)
                    {
                        m_iPingPongDir *= -1;

                        if (m_iAnimDirection == -1) bLooped = true;
                    }

                    if (m_uCurrentFrame == 0)
                    {
                        m_iPingPongDir *= -1;

                        if (m_iAnimDirection == 1) bLooped = true;
                    }

                    if (m_uCurrentRepeatCount != 0xFFFF && bLooped == true)
                    {
                        m_uCurrentRepeatCount--;
                        if (m_uCurrentRepeatCount == 0)
                            m_uAnimMode = ASURA_GUIMENU_ANIMMODE_NONE;
                    }
                }
                break;
            }
        }
    }
}

void Asura_GUIMenu_Widget_AnimatingImage::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Widget_Base::Copy(pxSource);
}

bool Asura_GUIMenu_Widget_AnimatingImage::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_Base::OnInit(pxMessage);

    return true;
}

bool Asura_GUIMenu_Widget_AnimatingImage::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

// Play / play-backwards / stop notification sent to this widget. Data word: sequence (low byte), mode (next byte),
// repeat count (high half).
bool Asura_GUIMenu_Widget_AnimatingImage::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    unsigned short uSequence;
    unsigned short uType;
    unsigned short uRepeat;

    if (pxMessage->uFromID != m_uHashID)
    {
        if (pxMessage->WidgetType == 2007)
        {
            uSequence = pxMessage->uData & 0xFF;
            uType = (pxMessage->uData >> 8) & 0xFF;
            uRepeat = pxMessage->uData >> 16;

            switch (pxMessage->uActionType >> 16)
            {
            case ASURA_GUIMENU_ANIMIMAGE_PLAY:
                StartAnim(uSequence, uType, uRepeat);
                break;

            case ASURA_GUIMENU_ANIMIMAGE_PLAY_BACKWARDS:
                StartAnimReversed(uSequence, uType, uRepeat);
                break;

            case ASURA_GUIMENU_ANIMIMAGE_STOP:
                StopAnim();
                break;
            }
        }
    }

    return true;
}

bool Asura_GUIMenu_Widget_AnimatingImage::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_AnimatingImage::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_AnimatingImage::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_AnimatingImage::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_AnimatingImage::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

// Adds a frame for the given texture, which one of the widget's image elements must show. Returns the frame's slot,
// or 0xFFFF when the frames are full or no element shows the texture.
unsigned int Asura_GUIMenu_Widget_AnimatingImage::AddFrame(unsigned int uTexID, float u0, float v0, float u1, float v1,
                                                           Asura_Bounding_Rectangle xRect)
{
    unsigned int i;
    bool bTextureContained = false;
    Asura_GUIMenu_Element_Base *pxObj;
    unsigned int uRetSlot = 0xFFFF;
    Asura_GUIMenu_Element_Image *pxImageUsed = 0;

    if (m_uFrameCount < 8)
    {
        for (i = 0; i < m_uContainerPartsCount; i++)
        {
            pxObj = (Asura_GUIMenu_Element_Base *)m_ppxContainerParts[i];
            if (pxObj->GetType() == 1001)
            {
                Asura_GUIMenu_Element_Image *pxImage = (Asura_GUIMenu_Element_Image *)pxObj;
                if (uTexID == pxImage->GetTexture())
                {
                    bTextureContained = true;
                    pxImageUsed = pxImage;
                    break;
                }
            }
        }

        if (bTextureContained == true)
        {
            m_axFrameInfo[m_uFrameCount].uTexureID = uTexID;

            m_axFrameInfo[m_uFrameCount].uHashTextureName = pxImageUsed->GetTextureNameHash();
            m_axFrameInfo[m_uFrameCount].xTextureName = pxImageUsed->GetTextureName().Buffer;

            m_axFrameInfo[m_uFrameCount].axUV[0].u = u0;
            m_axFrameInfo[m_uFrameCount].axUV[0].v = v0;

            m_axFrameInfo[m_uFrameCount].axUV[1].u = u1;
            m_axFrameInfo[m_uFrameCount].axUV[1].v = v1;

            m_axFrameInfo[m_uFrameCount].xRect = xRect;

            uRetSlot = m_uFrameCount;

            m_uFrameCount++;
        }
    }

    return uRetSlot;
}

// Creates a sequence in the first free slot with room for the given number of frame ids, at the given rate. Returns
// the slot, or 0xFFFFFFFF when every slot is in use.
unsigned int Asura_GUIMenu_Widget_AnimatingImage::CreateSequence(unsigned short uMaxNumFrames, float fFPS)
{
    unsigned int uRetSeq = 0xFFFFFFFF;
    unsigned int i, j;

    for (i = 0; i < 4; i++)
    {
        if (m_axAnimSequence[i].puSequenceFrameId == 0)
        {
            m_axAnimSequence[i].fFPS = fFPS;

            m_axAnimSequence[i].puSequenceFrameId = new unsigned int[uMaxNumFrames];

            m_axAnimSequence[i].uMaxNumberFrames = uMaxNumFrames;

            for (j = 0; j < uMaxNumFrames; j++)
                m_axAnimSequence[i].puSequenceFrameId[j] = 0xFFFFFFFF;

            m_axAnimSequence[i].uCurrentNumFrames = 0;

            uRetSeq = i;
            break;
        }
    }

    return uRetSeq;
}

// Sequence helpers used by the destructor, Render, Update, OnDataChange and the chunk reader.

// Frees a sequence's frame ids and clears its slot.
inline bool Asura_GUIMenu_Widget_AnimatingImage::DestroySequence(unsigned int uSequence)
{
    bool bRet = false;

    if (uSequence < 4 && m_axAnimSequence[uSequence].puSequenceFrameId)
    {
        delete[] m_axAnimSequence[uSequence].puSequenceFrameId;
        m_axAnimSequence[uSequence].puSequenceFrameId = 0;
        m_axAnimSequence[uSequence].fFPS = 0.0f;
        m_axAnimSequence[uSequence].uCurrentNumFrames = 0;
        m_axAnimSequence[uSequence].uMaxNumberFrames = 0;
        bRet = true;
    }

    return bRet;
}

// Appends a frame id to a sequence that still has room.
inline bool Asura_GUIMenu_Widget_AnimatingImage::AddFrameToSequence(unsigned int uSequence, unsigned int uFrameID)
{
    bool bRet = false;

    if (uSequence < 4 &&
        m_axAnimSequence[uSequence].uCurrentNumFrames < m_axAnimSequence[uSequence].uMaxNumberFrames)
    {
        m_axAnimSequence[uSequence].puSequenceFrameId[m_axAnimSequence[uSequence].uCurrentNumFrames++] = uFrameID;
        bRet = true;
    }

    return bRet;
}

// Whether the slot holds a sequence.
inline bool Asura_GUIMenu_Widget_AnimatingImage::IsValidAnimSequence(short iSequence) const
{
    bool bRet = false;

    if (iSequence != -1 && iSequence >= 0 && iSequence < 4 && m_axAnimSequence[iSequence].puSequenceFrameId)
        bRet = true;

    return bRet;
}

// Starts a sequence forwards with the given mode and repeat count.
inline void Asura_GUIMenu_Widget_AnimatingImage::StartAnim(unsigned int uSequence, unsigned short uMode,
                                                           unsigned short uRepeatCount)
{
    if (IsValidAnimSequence(uSequence) == true)
    {
        m_uAnimMode = uMode;
        m_uStoredRepeatCount = uRepeatCount;
        m_uCurrentRepeatCount = uRepeatCount;

        if (uMode == ASURA_GUIMENU_ANIMMODE_PINGPONG)
            m_iPingPongDir = 1;

        m_iCurrentAnimSequence = uSequence;
    }
}

// Starts a sequence backwards from the last frame.
inline void Asura_GUIMenu_Widget_AnimatingImage::StartAnimReversed(unsigned int uSequence, unsigned short uMode,
                                                                   unsigned short uRepeatCount)
{
    if (IsValidAnimSequence(uSequence) == true)
    {
        m_uAnimMode = uMode;
        m_uStoredRepeatCount = uRepeatCount;
        m_uCurrentRepeatCount = uRepeatCount;
        m_iAnimDirection = -1;
        m_uCurrentFrame = m_uFrameCount - 1;

        if (uMode == ASURA_GUIMENU_ANIMMODE_PINGPONG)
            m_iPingPongDir = 1;

        m_iCurrentAnimSequence = uSequence;
    }
}

// Stops the animation.
inline void Asura_GUIMenu_Widget_AnimatingImage::StopAnim()
{
    m_uAnimMode = ASURA_GUIMENU_ANIMMODE_NONE;
    m_uStoredRepeatCount = 0;
    m_uCurrentRepeatCount = 0;
}

// Reads the base widget, child elements, frames (texture hash and name, rect, UVs) and sequences (rate, capacity,
// frame ids).
void Asura_GUIMenu_Widget_AnimatingImage::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                              unsigned int uVersion)
{
    unsigned int i, j;
    Asura_String xTextureName;
    unsigned int uHashTextureName;
    Asura_Bounding_Rectangle xFrameRect;
    float u0, v0, u1, v1;
    char acName[256];

    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParent, 0xFFFFFFFF);

    ReadAllChildObjects(xStream, this);

    unsigned int uFrameCount;
    unsigned int uSeqCount;

    xStream >> uFrameCount;

    for (i = 0; i < uFrameCount; i++)
    {
        xStream >> uHashTextureName;
        xStream.ReadString(acName, 256);
        xTextureName = acName;

        xStream >> xFrameRect.MinX;
        xStream >> xFrameRect.MinY;
        xStream >> xFrameRect.MaxX;
        xStream >> xFrameRect.MaxY;

        xStream >> u0;
        xStream >> v0;
        xStream >> u1;
        xStream >> v1;

        int iTexIndex = Asura_Texture_Management::GetIndexFromHashID(uHashTextureName);
        AddFrame(iTexIndex, u0, v0, u1, v1, xFrameRect);
    }

    unsigned short uMaxFrames, uNumFrames;
    unsigned int uSeqFrame;
    unsigned int uSeqIndex;
    float fFPS;

    xStream >> uSeqCount;

    for (i = 0; i < uSeqCount; i++)
    {
        xStream >> fFPS;
        xStream >> uMaxFrames;
        xStream >> uNumFrames;

        uSeqIndex = CreateSequence(uMaxFrames, fFPS);

        for (j = 0; j < uNumFrames; j++)
        {
            xStream >> uSeqFrame;
            AddFrameToSequence(uSeqIndex, uSeqFrame);
        }
    }
}

void Asura_GUIMenu_Widget_AnimatingImage::SetupDefaultElements()
{
}

// Only image elements can be added to an animating image.
bool Asura_GUIMenu_Widget_AnimatingImage::AddToThisContainer(Asura_GUIMenu_Root *pxObject)
{
    bool bRet = false;

    if (pxObject->GetType() == 1001)
    {
        Asura_GUIMenu_Root::AddToThisContainer(pxObject);
        bRet = true;
    }

    return bRet;
}
