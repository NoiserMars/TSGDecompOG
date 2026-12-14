// Thought bubble, one per player: chain of bubbles leading to an image, shown/hidden bubble by bubble via the
// enabling and disabling states.
#include "Asura_MemoryManagement_System.h"
#if defined(__MWERKS__)
#endif
// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif
#include "Simp_ThoughtBubble.h"
#include "Simp_Platform_HUD_IDs.h"   // HUD-ID statics

// Bubble image sizes, each player's bubble texture and count, and the hidden / image-sizes-set flags.
Asura_Vector_2 Simp_ThoughtBubble::s_xThoughtBubble_Image_Sizes[SIMP_THOUGHTBUBBLE_NUM_IMAGES * 2];
int Simp_ThoughtBubble::s_iBubbleTextureIndices[2];
int Simp_ThoughtBubble::s_iBubbleCount[2];
bool Simp_ThoughtBubble::s_bHidden;
bool Simp_ThoughtBubble::s_bImageDimensionsSet;

// Player one (owner GUID 1000) or player two (1001). Anything else counts as player one.
static inline int GetThoughtBubblePlayerIndex(const Simp_ClientEntity_Player *pxPlayer)
{
    if (pxPlayer && pxPlayer->GetOwnerGuid() == 1000) return 0;
    if (pxPlayer && pxPlayer->GetOwnerGuid() == 1001) return 1;
    return 0;
}

inline void Simp_ThoughtBubble::ResetBubbles(int iPlayerIndex)
{
    for (int i = 0; i < SIMP_THOUGHTBUBBLE_NUM_BUBBLES; ++i) {
        m_pxBubbleChain[i].m_xPosition = Asura_Vector_2(0.0f, 0.0f);
        m_pxBubbleChain[i].m_xTransitionSize = Asura_Vector_2(0.0f, 0.0f);
        m_pxBubbleChain[i].m_bRender = true;
    }
    s_iBubbleCount[iPlayerIndex] = 0;
}

Simp_ThoughtBubble::Simp_ThoughtBubble()
    : m_xPosition(0.0f, 0.0f), m_TransitionTimer(0.0f)
{
    m_pxBubbleChain = new Simp_Bubble[SIMP_THOUGHTBUBBLE_NUM_BUBBLES];
    for (int i = 0; i < SIMP_THOUGHTBUBBLE_NUM_BUBBLES; ++i) {
        m_pxBubbleChain[i].m_xSize = xTHOUGHTBUBBLESIZES[i];
    }
    ResetBubbles(0);
    ResetBubbles(1);
    m_pxBubbleChain[0].m_xHomeOffset = Asura_Vector_2(0.0f, 0.0f);
    for (unsigned int i = 1; i < SIMP_THOUGHTBUBBLE_NUM_BUBBLES; ++i) {
        m_pxBubbleChain[i].m_xHomeOffset = Asura_Vector_2(m_pxBubbleChain[i - 1].m_xPosition.x + 0.5f * m_pxBubbleChain[i - 1].m_xSize.x,
                                                          m_pxBubbleChain[i - 1].m_xPosition.y - 1.5f * m_pxBubbleChain[i - 1].m_xSize.y);
        m_pxBubbleChain[i].m_fHomeOffsetLength = m_pxBubbleChain[i].m_xHomeOffset.Magnitude();
    }
    m_UpdateTimer = 0.0f;
    m_eState = SIMP_THOUGHTBUBBLE_DISABLED;
}

void Simp_ThoughtBubble::InitialiseImageDimensions()
{
    if (s_bImageDimensionsSet) return;
    s_bImageDimensionsSet = true;
    for (unsigned int i = 0; i < SIMP_THOUGHTBUBBLE_NUM_IMAGES * 2; ++i) {
        Asura_GUIMenu_Element_Image *pxImage = 0;
        if (uTHOUGHTBUBBLES_IMAGE_IDS[i].m_uHash1) {
            pxImage = (Asura_GUIMenu_Element_Image *)Asura_GUIMenu_System::FindRootObjectByID(uTHOUGHTBUBBLES_IMAGE_IDS[i].m_uHash1);
        }
        if (pxImage) {
            s_xThoughtBubble_Image_Sizes[i].x = pxImage->GetDims().width;
            s_xThoughtBubble_Image_Sizes[i].y = pxImage->GetDims().height;
        } else {
            s_xThoughtBubble_Image_Sizes[i].y = 0.0f;
            s_xThoughtBubble_Image_Sizes[i].x = 0.0f;
        }
    }
}

void Simp_ThoughtBubble::SetRender(bool bRender, const Simp_ClientEntity_Player *pxPlayer)
{
    if ((bRender && m_eState == SIMP_THOUGHTBUBBLE_ENABLED) || (!bRender && m_eState == SIMP_THOUGHTBUBBLE_DISABLED)) return;
    if (m_eState == SIMP_THOUGHTBUBBLE_DISABLED && bRender) {
        SetState(SIMP_THOUGHTBUBBLE_ENABLING, pxPlayer);
    } else if (m_eState != SIMP_THOUGHTBUBBLE_DISABLED && !bRender) {
        SetState(SIMP_THOUGHTBUBBLE_DISABLING, pxPlayer);
    }
}

Simp_ThoughtBubble::~Simp_ThoughtBubble()
{
    if (m_pxBubbleChain) {
        delete[] m_pxBubbleChain;
    }
}

void Simp_ThoughtBubble::SetupStatics()
{
    Asura_CommandConsole::AddVar(L"HUD.ThoughtBubble.TextureID", &s_iBubbleTextureIndices[0], 0,
                                 SIMP_THOUGHTBUBBLE_NUM_IMAGES * 2, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.ThoughtBubble.VisibleBubbles", &s_iBubbleCount[0], 0,
                                 SIMP_THOUGHTBUBBLE_NUM_BUBBLES, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.ThoughtBubble.TextureIDPlayer2", &s_iBubbleTextureIndices[1], 0,
                                 SIMP_THOUGHTBUBBLE_NUM_IMAGES * 2, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"HUD.ThoughtBubble.VisibleBubblesPlayer2", &s_iBubbleCount[1], 0,
                                 SIMP_THOUGHTBUBBLE_NUM_BUBBLES, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

void Simp_ThoughtBubble::UpdateBubblePositions(Asura_Vector_2 xPos)
{
    m_pxBubbleChain[0].m_xPosition = xPos;
    for (unsigned int i = 1; i < SIMP_THOUGHTBUBBLE_NUM_BUBBLES; ++i) {
        float fMaxDist = m_pxBubbleChain[i].m_fHomeOffsetLength;
        if ((m_pxBubbleChain[i].m_xPosition - m_pxBubbleChain[i - 1].m_xPosition).MagnitudeSquared() > fMaxDist * fMaxDist ||
            (m_pxBubbleChain[i - 1].m_xPosition - m_pxBubbleChain[i].m_xPosition).MagnitudeSquared() > fMaxDist * fMaxDist) {
            Asura_Vector_2 toFollowee = m_pxBubbleChain[i - 1].m_xPosition - m_pxBubbleChain[i].m_xPosition;
            toFollowee.Normalise();
            m_pxBubbleChain[i].m_xPosition = m_pxBubbleChain[i - 1].m_xPosition - toFollowee * fMaxDist;
        }
        if (m_pxBubbleChain[i].m_xPosition.y > m_pxBubbleChain[i - 1].m_xPosition.y - m_pxBubbleChain[i - 1].m_xSize.y) {
            m_pxBubbleChain[i].m_xPosition.y = m_pxBubbleChain[i - 1].m_xPosition.y - m_pxBubbleChain[i - 1].m_xSize.y;
        }
        m_UpdateTimer += Asura_Timers::GetGameTimeSlice();
        Asura_Vector_2 toHomePos = (m_pxBubbleChain[i - 1].m_xPosition + m_pxBubbleChain[i].m_xHomeOffset) - m_pxBubbleChain[i].m_xPosition;
        if (m_UpdateTimer >= 0.05f && toHomePos.MagnitudeSquared() > 1.0f) {
            toHomePos.Normalise();
            m_pxBubbleChain[i].m_xPosition += toHomePos * 1.0f;
            m_UpdateTimer = 0.0f;
        }
    }
}

int Simp_ThoughtBubble::GetBubbleTextureIndex(unsigned int uOwnerGuid) const
{
    return s_iBubbleTextureIndices[uOwnerGuid != 1000];
}

void Simp_ThoughtBubble::Update(Asura_Vector_2 xPos, const Simp_ClientEntity_Player *pxCurrentActor)
{
    int iPlayerIndex = GetThoughtBubblePlayerIndex(pxCurrentActor);
    m_xPosition = xPos;
    if (m_eState == SIMP_THOUGHTBUBBLE_ENABLING) {
        m_TransitionTimer += Asura_Timers::GetGameTimeSlice();
        float fPercent = 2.0f * m_TransitionTimer;
        if (fPercent <= 1.0f) {
            for (int i = 0; i < SIMP_THOUGHTBUBBLE_NUM_BUBBLES; ++i) {
                m_pxBubbleChain[i].m_xTransitionSize.x = fPercent * m_pxBubbleChain[i].m_xSize.x;
                m_pxBubbleChain[i].m_xTransitionSize.y = fPercent * m_pxBubbleChain[i].m_xSize.y;
            }
            UpdateBubblePositions(xPos);
        } else {
            SetState(SIMP_THOUGHTBUBBLE_ENABLED, pxCurrentActor);
        }
    }
    if (m_eState == SIMP_THOUGHTBUBBLE_DISABLING) {
        m_TransitionTimer += Asura_Timers::GetGameTimeSlice();
        float fPercent = m_TransitionTimer / 0.6f;
        if (fPercent <= 1.0f) {
            for (unsigned int i = 0; i < SIMP_THOUGHTBUBBLE_NUM_BUBBLES; ++i) {
                // Bubble i hides once its third of the transition has passed.
                if (fPercent >= (float)(i + 1) / 3.0f) m_pxBubbleChain[i].m_bRender = false;
            }
            UpdateBubblePositions(xPos);
        } else {
            s_iBubbleCount[iPlayerIndex] = 0;
            SetState(SIMP_THOUGHTBUBBLE_DISABLED, pxCurrentActor);
        }
    }
    if (m_eState == SIMP_THOUGHTBUBBLE_ENABLED) {
        UpdateBubblePositions(xPos);
    }
}

void Simp_ThoughtBubble::SetState(Simp_ThoughtBubble_State eState, const Simp_ClientEntity_Player *pxPlayer)
{
    if (eState == m_eState) return;
    int iPlayerIndex = GetThoughtBubblePlayerIndex(pxPlayer);
    m_eState = eState;
    switch (m_eState) {
    case SIMP_THOUGHTBUBBLE_DISABLED:
        s_iBubbleCount[iPlayerIndex] = 0;
        break;
    case SIMP_THOUGHTBUBBLE_ENABLING:
        ResetBubbles(iPlayerIndex);
        m_TransitionTimer = 0.0f;
        break;
    case SIMP_THOUGHTBUBBLE_DISABLING:
        m_TransitionTimer = 0.0f;
        break;
    }
}

// Draws the bubble chain and its image for a player.
void Simp_ThoughtBubble::Render(const Simp_ClientEntity_Player *pxPlayer)
{
    int iPlayerIndex = GetThoughtBubblePlayerIndex(pxPlayer);
    if (m_eState == SIMP_THOUGHTBUBBLE_DISABLED || s_bHidden) {
        s_iBubbleCount[iPlayerIndex] = 0;
        return;
    }
    if ((unsigned int)m_eState > SIMP_THOUGHTBUBBLE_ENABLED) return;
    Asura_Vector_2 xPosition;
    Asura_Vector_2 xSize;
    s_iBubbleCount[iPlayerIndex] = 0;
    for (unsigned int i = 0; i < SIMP_THOUGHTBUBBLE_NUM_BUBBLES; ++i) {
        if (m_pxBubbleChain[i].m_bRender) {
            ++s_iBubbleCount[iPlayerIndex];
            xPosition = m_xPosition + (m_pxBubbleChain[i].m_xPosition - m_xPosition);
            if (m_eState == SIMP_THOUGHTBUBBLE_ENABLED) {
                xSize = m_pxBubbleChain[i].m_xSize;
            } else if ((unsigned int)m_eState <= SIMP_THOUGHTBUBBLE_DISABLING) {
                xSize = m_pxBubbleChain[i].m_xTransitionSize;
            }
            Asura_GUIMenu_Element_Image *pxBubble = (Asura_GUIMenu_Element_Image *)Asura_GUIMenu_System::FindRootObjectByID(
                iPlayerIndex == 0 ? uTHOUGHTBUBBLES_BUBBLE_IDS[i].m_uHash1 : uTHOUGHTBUBBLES_BUBBLE_IDS[i].m_uHash2);
            if (pxBubble) {
                pxBubble->SetLocalPos(xPosition.x, xPosition.y - xSize.y, 0.0f);
                pxBubble->SetDims(xSize.x, xSize.y);
            }
        }
    }
    if (!m_pxBubbleChain[SIMP_THOUGHTBUBBLE_NUM_BUBBLES - 1].m_bRender) return;
    if ((unsigned int)s_iBubbleTextureIndices[iPlayerIndex] > SIMP_THOUGHTBUBBLE_NUM_IMAGES - 1) return;
    Simp_ThoughtBubble_State eState = m_eState;
    xPosition = m_xPosition + (m_pxBubbleChain[SIMP_THOUGHTBUBBLE_NUM_BUBBLES - 1].m_xPosition - m_xPosition);
    if (eState == SIMP_THOUGHTBUBBLE_ENABLED) {
        xSize = m_pxBubbleChain[SIMP_THOUGHTBUBBLE_NUM_BUBBLES - 1].m_xSize;
    } else if ((unsigned int)eState <= SIMP_THOUGHTBUBBLE_DISABLING) {
        xSize = m_pxBubbleChain[SIMP_THOUGHTBUBBLE_NUM_BUBBLES - 1].m_xTransitionSize;
    }
    Asura_GUIMenu_Element_Image *pxImage = (Asura_GUIMenu_Element_Image *)Asura_GUIMenu_System::FindRootObjectByID(
        iPlayerIndex == 0 ? uTHOUGHTBUBBLES_IMAGE_IDS[s_iBubbleTextureIndices[iPlayerIndex]].m_uHash1
                          : uTHOUGHTBUBBLES_IMAGE_IDS[s_iBubbleTextureIndices[iPlayerIndex]].m_uHash2);
    if (!pxImage) return;
    float fImageWidth = s_xThoughtBubble_Image_Sizes[s_iBubbleTextureIndices[iPlayerIndex]].x;
    float fImageHeight = s_xThoughtBubble_Image_Sizes[s_iBubbleTextureIndices[iPlayerIndex]].y;
    if (fImageWidth > xSize.x) {
        fImageHeight = fImageHeight * (xSize.x / fImageWidth);
        fImageWidth = xSize.x;
    }
    if (fImageHeight > xSize.y) {
        fImageWidth = fImageWidth * (xSize.y / fImageHeight);
        fImageHeight = xSize.y;
    }
    fImageWidth *= 0.8f;
    fImageHeight *= 0.8f;
    pxImage->SetDims(fImageWidth, fImageHeight);
    pxImage->SetLocalPos(xPosition.x + (xSize.x - fImageWidth) / 2.0f,
                         (xPosition.y - (xSize.y - fImageHeight) / 2.0f) - fImageHeight, 0.0f);
}

void Simp_ThoughtBubble::SetBubbleTextureIndex(int iIndex, const Simp_ClientEntity_Player *pxPlayer)
{
    s_iBubbleTextureIndices[GetThoughtBubblePlayerIndex(pxPlayer)] = iIndex;
}
