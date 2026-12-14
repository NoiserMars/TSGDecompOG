#ifndef SIMP_THOUGHTBUBBLE_H
#define SIMP_THOUGHTBUBBLE_H

// Thought bubble over a player: chain of three bubbles leading to an image. Grows in, shrinks out.
#include "Asura_Vector_2.h"
#include "Asura_Timers.h"

// Allocator front end: operator new / delete forward to malloc / free.
extern "C" void *malloc(unsigned long);
extern "C" void free(void *);
#include "Asura_Platform_MemoryManagement.h"

#define SIMP_THOUGHTBUBBLE_NUM_BUBBLES 3
#define SIMP_THOUGHTBUBBLE_NUM_IMAGES 19

#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_CommandConsole.h"
#include "Simp_PlayerEntityViews.h"

// One bubble in the chain (40 bytes).
class Simp_Bubble {
public:
    Simp_Bubble() {}
    Asura_Vector_2 m_xPosition;   // 0x00
    Asura_Vector_2 m_xSize;   // 0x08
    Asura_Vector_2 m_xHomeOffset;   // 0x10 the offset from the head of the chain
    float m_fHomeOffsetLength;   // 0x18
    Asura_Vector_2 m_xTransitionSize;   // 0x1C
    bool m_bRender;   // 0x24 drawn or not
};
typedef char ThoughtBubbleBubbleSize[sizeof(Simp_Bubble) == 40 ? 1 : -1];

// Per-player thought bubble. Enable/disable over a transition; bubble chain tracks the player's pos; draws the
// chosen image.
class Simp_ThoughtBubble {
public:
    enum Simp_ThoughtBubble_State {
        SIMP_THOUGHTBUBBLE_ENABLING = 0,
        SIMP_THOUGHTBUBBLE_DISABLING = 1,
        SIMP_THOUGHTBUBBLE_ENABLED = 2,
        SIMP_THOUGHTBUBBLE_DISABLED = 3
    };
    Simp_ThoughtBubble();
    ~Simp_ThoughtBubble();
    static void InitialiseImageDimensions();
    void SetRender(bool bRender, const Simp_ClientEntity_Player *pxPlayer);
    static void SetupStatics();
    void UpdateBubblePositions(Asura_Vector_2 xPos);
    int GetBubbleTextureIndex(unsigned int uOwnerGuid) const;
    void Update(Asura_Vector_2 xPos, const Simp_ClientEntity_Player *pxCurrentActor);
    void SetState(Simp_ThoughtBubble_State eState, const Simp_ClientEntity_Player *pxPlayer);
    void Render(const Simp_ClientEntity_Player *pxPlayer);
    void SetBubbleTextureIndex(int iIndex, const Simp_ClientEntity_Player *pxPlayer);
    Simp_ThoughtBubble_State GetState() const { return m_eState; }

    static Asura_Vector_2 s_xThoughtBubble_Image_Sizes[SIMP_THOUGHTBUBBLE_NUM_IMAGES * 2];
    static int s_iBubbleTextureIndices[2];
    static int s_iBubbleCount[2];
    static bool s_bHidden;                       // hides every thought bubble
    static bool s_bImageDimensionsSet;

private:
    void ResetBubbles(int iPlayerIndex);

    Simp_ThoughtBubble_State m_eState;   // 0x00
    Asura_Vector_2 m_xPosition;   // 0x04
    Simp_Bubble *m_pxBubbleChain;   // 0x0C
    float m_UpdateTimer;   // 0x10
    float m_TransitionTimer;   // 0x14
};
typedef char ThoughtBubbleSize[sizeof(Simp_ThoughtBubble) == 24 ? 1 : -1];

#endif
