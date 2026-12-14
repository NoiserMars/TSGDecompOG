// TSG debug info system. Debug lines, boxes and text in the world, timed or for one frame. Entries with an ID go
// in a hash tree, the rest in a plain list. Update, draw and final delete are all tree traversals.
#include "Simp_DebugInfo_System_Prototype.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Camera.h"
#include "Asura_CommandConsole.h"
#include "Asura_Font_System.h"
#include "Asura_Maths.h"
#include "Asura_RoundToInt.h"
#include "Asura_String.h"
#include "Asura_Timers.h"

// Packs a colour into a word, alpha first, each channel clamped to 0..1.
static inline unsigned int PackClampedColour(const Asura_RGBA &xColour)
{
    unsigned int uPacked = RoundToInt(255.0f * Asura_Maths::ClampToRange(xColour.m_fA, 0.0f, 1.0f)) << 8;
    uPacked += RoundToInt(255.0f * Asura_Maths::ClampToRange(xColour.m_fR, 0.0f, 1.0f));
    uPacked <<= 8;
    uPacked += RoundToInt(255.0f * Asura_Maths::ClampToRange(xColour.m_fG, 0.0f, 1.0f));
    uPacked <<= 8;
    uPacked += RoundToInt(255.0f * Asura_Maths::ClampToRange(xColour.m_fB, 0.0f, 1.0f));
    return uPacked;
}

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

const float Simp_DebugInfo::s_fDefaultRenderTime = 5.0f;

Asura_TemplateHashTree<Simp_DebugInfo *> Simp_DebugInfo_System::s_xHashedInfoTree;
Asura_List<Simp_DebugInfo> Simp_DebugInfo_System::s_xUnhashedInfoList;
bool Simp_DebugInfo_System::s_bRenderingEnabled;
bool Simp_DebugInfo_System::s_bAIRenderingEnabled;

// Entry with this ID, or 0.
inline Simp_DebugInfo *Simp_DebugInfo_System::GetInfo(unsigned int uID)
{
    if (!uID)
        return 0;
    Simp_DebugInfo **ppxInfo = s_xHashedInfoTree.GetDataByHash(uID, true);
    return ppxInfo ? *ppxInfo : 0;
}

// No ID -> list, else tree under its ID. If the ID's already taken, the entry is deleted.
inline void Simp_DebugInfo_System::AddInfo(Simp_DebugInfo *pxInfo)
{
    if (!pxInfo->m_uID) {
        ListPushHead(s_xUnhashedInfoList, pxInfo);
    } else if (s_xHashedInfoTree.GetDataByHash(pxInfo->m_uID, true)) {
        delete pxInfo;
    } else {
        Simp_DebugInfo **ppxData = s_xHashedInfoTree.AddNode(pxInfo->m_uID);
        if (ppxData)
            *ppxData = pxInfo;
        else
            delete pxInfo;
    }
}

Simp_DebugInfo::Simp_DebugInfo(unsigned int uID, INFO_TYPE eType, float fRenderTime)
    : m_uID(uID), m_eType(eType), m_fRenderTime(fRenderTime), m_bSingleFrame(0.0f == fRenderTime)
{
    m_xRenderColour.m_fR = m_xRenderColour.m_fG = m_xRenderColour.m_fB = m_xRenderColour.m_fA = m_xBaseColour.m_fR =
        m_xBaseColour.m_fG = m_xBaseColour.m_fB = m_xBaseColour.m_fA = 0.0f;
    Simp_DebugInfo_System::AddInfo(this);
}

Simp_DebugInfo::~Simp_DebugInfo()
{
    if (!m_uID)
        Simp_DebugInfo_System::s_xUnhashedInfoList.RemoveFromList(this);
    else
        HashTreeDeleteNodeByHash(Simp_DebugInfo_System::s_xHashedInfoTree, m_uID);
}

// Counts time down by game time, fades alpha over the last second, deletes the entry when it runs out. Time -1 =
// keep for ever.
void Simp_DebugInfo::Update()
{
    if (m_fRenderTime == -1.0f)
        return;
    if (m_fRenderTime < 0.0f) {
        delete this;
        return;
    }
    m_fRenderTime -= Asura_Timers::s_fGameTime;
    if (m_bSingleFrame)
        return;
    m_xRenderColour.m_fA = m_xBaseColour.m_fA * Asura_Maths::Min(1.0f, m_fRenderTime);
}

Simp_DebugInfo_Line *Simp_DebugInfo_Line::Create(const Asura_Vector_3 &xStartPos, const Asura_Vector_3 &xEndPos,
                                                 const Asura_RGBA &xColour, float fRenderTime, unsigned int uID)
{
    if (!Simp_DebugInfo_System::s_bRenderingEnabled)
        return 0;
    Simp_DebugInfo *pxInfo = Simp_DebugInfo_System::GetInfo(uID);
    if (pxInfo && pxInfo->m_eType != INFO_TYPE_LINE)
        return 0;
    Simp_DebugInfo_Line *pxLineInfo = (Simp_DebugInfo_Line *)Simp_DebugInfo_System::GetInfo(uID);
    if (pxLineInfo) {
        pxLineInfo->m_fRenderTime = fRenderTime;
        pxLineInfo->m_xStartPos = xStartPos;
        pxLineInfo->m_xEndPos = xEndPos;
        pxLineInfo->m_xBaseColour = xColour;
    } else {
        pxLineInfo = new Simp_DebugInfo_Line(xStartPos, xEndPos, xColour, fRenderTime, uID);
    }
    return pxLineInfo;
}

void Simp_DebugInfo_Line::Render()
{
    Asura_Render::RenderLine(m_xStartPos, m_xEndPos, PackClampedColour(m_xRenderColour));
}

void Simp_DebugInfo_Box::Render()
{
    Asura_Matrix_3x3 xOrientation;
    m_xOBB.m_xOrient.ToMatrix(xOrientation);
    Asura_Render::RenderBB(m_xOBB.m_xBox, m_xPosition, xOrientation, PackClampedColour(m_xRenderColour));
}

Simp_DebugInfo_Box *Simp_DebugInfo_Box::Create(const Asura_OrientedVolume &xOBB, const Asura_Vector_3 &xPosition,
                                               const Asura_RGBA &xColour, float fRenderTime, unsigned int uID)
{
    if (!Simp_DebugInfo_System::s_bRenderingEnabled)
        return 0;
    Simp_DebugInfo_Box *pxBoxInfo = (Simp_DebugInfo_Box *)Simp_DebugInfo_System::GetInfo(uID);
    if (pxBoxInfo && pxBoxInfo->m_eType != INFO_TYPE_BOX)
        return 0;
    if (pxBoxInfo) {
        pxBoxInfo->m_fRenderTime = fRenderTime;
        pxBoxInfo->m_xOBB = xOBB;
        pxBoxInfo->m_xPosition = xPosition;
        pxBoxInfo->m_xBaseColour = xColour;
    } else {
        pxBoxInfo = new Simp_DebugInfo_Box(xOBB, xPosition, xColour, fRenderTime, uID);
    }
    return pxBoxInfo;
}

Simp_DebugInfo_Box *Simp_DebugInfo_Box::Create(const Asura_Bounding_Box &xBB, const Asura_Vector_3 &xPosition,
                                               const Asura_RGBA &xColour, float fRenderTime, unsigned int uID)
{
    if (!Simp_DebugInfo_System::s_bRenderingEnabled)
        return 0;
    Asura_OrientedVolume xOBB;
    xOBB.m_xOrient.Identity();
    xOBB.m_xBox = xBB;
    return Create(xOBB, xPosition, xColour, fRenderTime, uID);
}

void Simp_DebugInfo_Text::Render()
{
    Asura_Vector_3 xRenderPosition = m_xPosition;
    Asura_Camera::ProjectWorldCoordsToScreenSpace(xRenderPosition, false);
    if (xRenderPosition.z > 0.0f) {
        float fScale = 10.0f / xRenderPosition.z;
        Asura_Font_System::Print(xRenderPosition.x, xRenderPosition.y, fScale, PackClampedColour(m_xRenderColour), 5,
                                 m_szText);
    }
}

inline Simp_DebugInfo_Text::Simp_DebugInfo_Text(const char *szText, const Asura_Vector_3 &xPosition, const Asura_RGBA &xColour,
                                                float fRenderTime, unsigned int uID)
    : Simp_DebugInfo(uID, INFO_TYPE_TEXT, fRenderTime)
{
    m_xPosition = xPosition;
    Asura_PrintfToBfr(m_szText, szText, 255, true);
    m_xBaseColour = xColour;
    m_xRenderColour = xColour;
}

Simp_DebugInfo_Text *Simp_DebugInfo_Text::Create(const char *szText, const Asura_Vector_3 &xPosition,
                                                 const Asura_RGBA &xColour, float fRenderTime, unsigned int uID)
{
    if (!Simp_DebugInfo_System::s_bRenderingEnabled && !Simp_DebugInfo_System::s_bAIRenderingEnabled)
        return 0;
    Simp_DebugInfo_Text *pxTextInfo = (Simp_DebugInfo_Text *)Simp_DebugInfo_System::GetInfo(uID);
    if (pxTextInfo && pxTextInfo->m_eType != INFO_TYPE_TEXT)
        return 0;
    if (pxTextInfo) {
        Asura_PrintfToBfr(pxTextInfo->m_szText, szText, 255, true);
        pxTextInfo->m_fRenderTime = fRenderTime;
        pxTextInfo->m_xPosition = xPosition;
        pxTextInfo->m_xBaseColour = xColour;
    } else {
        pxTextInfo = new Simp_DebugInfo_Text(szText, xPosition, xColour, fRenderTime, uID);
    }
    return pxTextInfo;
}

void Traverse_Update(unsigned int uHash, Simp_DebugInfo **ppxData)
{
    (*ppxData)->Update();
}

void Traverse_Delete(unsigned int uHash, Simp_DebugInfo **ppxData);

// Registers the console variable and deletes every entry.
void Simp_DebugInfo_System::Initialise()
{
    Asura_CommandConsole::AddVar(L"Rendering.Simp_DebugInfo_System", &s_bRenderingEnabled, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    HashTreeTraverse(s_xHashedInfoTree, Traverse_Delete);
    Asura_List_It<Simp_DebugInfo> xIt(s_xUnhashedInfoList);
    while (!xIt.Done()) {
        Simp_DebugInfo *pxInfo = xIt.GetCurrent();
        xIt.Next();
        if (pxInfo)
            delete pxInfo;
    }
}

void Traverse_Delete(unsigned int uHash, Simp_DebugInfo **ppxData)
{
    delete *ppxData;
    *ppxData = 0;
}

void Simp_DebugInfo_System::Shutdown()
{
    HashTreeTraverse(s_xHashedInfoTree, Traverse_Delete);
    Asura_List_It<Simp_DebugInfo> xIt(s_xUnhashedInfoList);
    while (!xIt.Done()) {
        Simp_DebugInfo *pxInfo = xIt.GetCurrent();
        xIt.Next();
        if (pxInfo)
            delete pxInfo;
    }
}

void Simp_DebugInfo_System::Update()
{
    HashTreeTraverse(s_xHashedInfoTree, Traverse_Update);
    Asura_List_It<Simp_DebugInfo> xIt(s_xUnhashedInfoList);
    while (!xIt.Done()) {
        Simp_DebugInfo *pxInfo = xIt.GetCurrent();
        xIt.Next();
        if (pxInfo)
            pxInfo->Update();
    }
}

void Traverse_Render(unsigned int uHash, Simp_DebugInfo **ppxData)
{
    (*ppxData)->Render();
}

void Simp_DebugInfo_System::Render()
{
    if (!s_bRenderingEnabled && !s_bAIRenderingEnabled)
        return;
    HashTreeTraverse(s_xHashedInfoTree, Traverse_Render);
    Asura_List_It<Simp_DebugInfo> xIt(s_xUnhashedInfoList);
    while (!xIt.Done()) {
        Simp_DebugInfo *pxInfo = xIt.GetCurrent();
        xIt.Next();
        if (pxInfo)
            pxInfo->Render();
    }
}
