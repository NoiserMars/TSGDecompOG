#ifndef SIMP_DEBUGINFO_SYSTEM_PROTOTYPE_H
#define SIMP_DEBUGINFO_SYSTEM_PROTOTYPE_H

// Prototype debug info system. Timed debug lines, boxes and text in the world, plus the hash tree and list
// helpers it uses.
#include "Asura_Bounding_Box.h"
#include "Asura_ClientEntity_CameraVolume.h"   // Asura_OrientedVolume
#include "Asura_List.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_RGBA.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_Vector_3.h"

// The two render calls used here (lines and oriented boxes).
class Asura_Render {
public:
    static void RenderLine(const Asura_Vector_3 &xStart, const Asura_Vector_3 &xEnd, unsigned int uColour);
    static void RenderBB(const Asura_Bounding_Box &xBB, const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                         unsigned int uColour);
};

// The kinds of debug info.
enum INFO_TYPE {
    INFO_TYPE_LINE = 0,
    INFO_TYPE_ARROW = 1,
    INFO_TYPE_BOX = 2,
    INFO_TYPE_TEXT = 3,
    INFO_TYPE_DEBUGTEXT = 4,
    INFO_TYPE_SPHERE = 5,
    NUM_TYPES = 6
};

class Simp_DebugInfo;

// Holds every debug info entry, in a hash tree by ID, or in a plain list if it has no ID.
class Simp_DebugInfo_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Update();
    static void Render();
    // Adds an entry (deleting it if its ID is taken), and finds one by ID.
    static void AddInfo(Simp_DebugInfo *pxInfo);
    static Simp_DebugInfo *GetInfo(unsigned int uID);

    static Asura_TemplateHashTree<Simp_DebugInfo *> s_xHashedInfoTree;   // entries with an ID
    static Asura_List<Simp_DebugInfo> s_xUnhashedInfoList;              // entries without one
    static bool s_bRenderingEnabled;                                     // the Rendering.Simp_DebugInfo_System switch
    static bool s_bAIRenderingEnabled;
};

// One debug info entry: ID, kind, time left, colour. Fades over its last second, deletes itself when time runs
// out.
class Simp_DebugInfo {
public:
    Simp_DebugInfo(unsigned int uID, INFO_TYPE eType, float fRenderTime);
    virtual ~Simp_DebugInfo();
    virtual void Update();
    virtual void Render() {}

    static const float s_fDefaultRenderTime;        // how long an entry shows by default

    unsigned int m_uID;                             // 0x04 ID (0: none)
    INFO_TYPE m_eType;                              // 0x08 kind
    float m_fRenderTime;                            // 0x0C time left (-1: for ever)
    Asura_RGBA m_xRenderColour;                     // 0x10 colour drawn
    Asura_RGBA m_xBaseColour;                       // 0x20 colour before fading
    bool m_bSingleFrame;                            // 0x30 shown for one frame only
};

// Debug line.
class Simp_DebugInfo_Line : public Simp_DebugInfo {
public:
    Simp_DebugInfo_Line(const Asura_Vector_3 &xStartPos, const Asura_Vector_3 &xEndPos, const Asura_RGBA &xColour,
                        float fRenderTime, unsigned int uID)
        : Simp_DebugInfo(uID, INFO_TYPE_LINE, fRenderTime)
    {
        m_xStartPos = xStartPos;
        m_xEndPos = xEndPos;
        m_xBaseColour = xColour;
        m_xRenderColour = xColour;
    }
    static Simp_DebugInfo_Line *Create(const Asura_Vector_3 &xStartPos, const Asura_Vector_3 &xEndPos,
                                       const Asura_RGBA &xColour, float fRenderTime, unsigned int uID);
    virtual void Render();

    Asura_Vector_3 m_xStartPos;                     // 0x34 start point
    Asura_Vector_3 m_xEndPos;                       // 0x40 end point
};

// Debug box (an oriented volume at a position).
class Simp_DebugInfo_Box : public Simp_DebugInfo {
public:
    Simp_DebugInfo_Box(const Asura_OrientedVolume &xOBB, const Asura_Vector_3 &xPosition, const Asura_RGBA &xColour,
                       float fRenderTime, unsigned int uID)
        : Simp_DebugInfo(uID, INFO_TYPE_BOX, fRenderTime), m_xOBB(xOBB)
    {
        m_xPosition = xPosition;
        m_xBaseColour = xColour;
        m_xRenderColour = xColour;
    }
    virtual void Render();
    static Simp_DebugInfo_Box *Create(const Asura_OrientedVolume &xOBB, const Asura_Vector_3 &xPosition,
                                      const Asura_RGBA &xColour, float fRenderTime, unsigned int uID);
    static Simp_DebugInfo_Box *Create(const Asura_Bounding_Box &xBB, const Asura_Vector_3 &xPosition,
                                      const Asura_RGBA &xColour, float fRenderTime, unsigned int uID);

    Asura_OrientedVolume m_xOBB;                    // 0x34 the box
    Asura_Vector_3 m_xPosition;                     // 0x5C position
};

// Debug text at a position in the world.
class Simp_DebugInfo_Text : public Simp_DebugInfo {
public:
    Simp_DebugInfo_Text(const char *szText, const Asura_Vector_3 &xPosition, const Asura_RGBA &xColour, float fRenderTime,
                        unsigned int uID);
    virtual void Render();
    static Simp_DebugInfo_Text *Create(const char *szText, const Asura_Vector_3 &xPosition, const Asura_RGBA &xColour,
                                       float fRenderTime, unsigned int uID);

    char m_szText[255];                             // 0x31 the text
    Asura_Vector_3 m_xPosition;                     // 0x130 position
};


// Unlinks the node with this hash and returns it (0 if not found). With two children, the node count's parity
// picks whether the lower or higher subtree takes its place; the other gets hung back underneath.
template <class T> inline Asura_TemplateHashTree_Node<T> *HashTreeUnlinkNodeByHash(Asura_TemplateHashTree<T> &xTree,
                                                                                    unsigned int uHash)
{
    if (!xTree.m_pxFirstRoot)
        return 0;
    Asura_TemplateHashTree_Node<T> **ppxNode = &xTree.m_pxFirstRoot;
    while (*ppxNode) {
        if ((*ppxNode)->m_uHash == uHash)
            break;
        ppxNode = uHash < (*ppxNode)->m_uHash ? &(*ppxNode)->m_pxLower : &(*ppxNode)->m_pxHigher;
    }
    Asura_TemplateHashTree_Node<T> *pxNode = *ppxNode;
    if (!pxNode)
        return 0;
    if (pxNode->m_pxLower && pxNode->m_pxHigher) {
        Asura_TemplateHashTree_Node<T> *pxOrphan;
        if (xTree.m_iNumberOfNodes % 2) {
            *ppxNode = pxNode->m_pxLower;
            pxOrphan = pxNode->m_pxHigher;
        } else {
            *ppxNode = pxNode->m_pxHigher;
            pxOrphan = pxNode->m_pxLower;
        }
        Asura_TemplateHashTree_Node<T> *pxAt = *ppxNode;
        unsigned int uOrphanHash = pxOrphan->m_uHash;
        for (;;) {
            if (pxAt->m_uHash < uOrphanHash) {
                if (pxAt->m_pxHigher) {
                    pxAt = pxAt->m_pxHigher;
                } else {
                    pxAt->m_pxHigher = pxOrphan;
                    break;
                }
            } else {
                if (pxAt->m_pxLower) {
                    pxAt = pxAt->m_pxLower;
                } else {
                    pxAt->m_pxLower = pxOrphan;
                    break;
                }
            }
        }
    } else if (pxNode->m_pxLower) {
        *ppxNode = pxNode->m_pxLower;
    } else {
        *ppxNode = pxNode->m_pxHigher;
    }
    pxNode->m_pxLower = 0;
    pxNode->m_pxHigher = 0;
    xTree.m_iNumberOfNodes--;
    return pxNode;
}

// Puts an object at the head of a list.
// NOTE: the supply hook is tested the other way round from the retail list header, as the build needs.
template <class T> inline void ListPushHead(Asura_List<T> &xList, T *pxObject)
{
    Asura_List_Node<T> *pxNode = !xList.m_pMemSupplyFuncPtr ? (Asura_List_Node<T> *)malloc(sizeof(Asura_List_Node<T>))
                                                            : (Asura_List_Node<T> *)xList.m_pMemSupplyFuncPtr();
    pxNode->m_pxObject = pxObject;
    pxNode->m_pxNext = xList.m_pxHead;
    pxNode->m_pxPrev = 0;
    if (pxNode->m_pxNext)
        pxNode->m_pxNext->m_pxPrev = pxNode;
    else
        xList.m_pxTail = pxNode;
    xList.m_pxHead = pxNode;
    xList.m_iNumEntries++;
}

// Deletes the node with this hash. Mid-traversal, the hash is queued instead and Traverse removes it afterwards.
template <class T> inline void HashTreeDeleteNodeByHash(Asura_TemplateHashTree<T> &xTree, unsigned int uHash)
{
    if (xTree.m_bTraversalInProgress) {
        if (!xTree.m_pxDeletionHashList)
            xTree.m_pxDeletionHashList = new unsigned int[xTree.m_iNumberOfNodes];
        xTree.m_pxDeletionHashList[xTree.m_uNumberOfNodesToDelete++] = uHash;
        return;
    }
    delete HashTreeUnlinkNodeByHash(xTree, uHash);
}

// Visits every node, then removes the queued hashes.
template <class T> inline void HashTreeTraverse(Asura_TemplateHashTree<T> &xTree, void (*pfnFunc)(unsigned int, T *))
{
    xTree.m_bTraversalInProgress = true;
    if (xTree.m_pxFirstRoot)
        xTree.TraverseRecursive(xTree.m_pxFirstRoot, pfnFunc);
    if (xTree.m_pxDeletionHashList) {
        for (unsigned int i = 0; i < xTree.m_uNumberOfNodesToDelete; i++)
            delete HashTreeUnlinkNodeByHash(xTree, xTree.m_pxDeletionHashList[i]);
        delete[] xTree.m_pxDeletionHashList;
        xTree.m_pxDeletionHashList = 0;
        xTree.m_uNumberOfNodesToDelete = 0;
    }
    xTree.m_bTraversalInProgress = false;
}

#endif
