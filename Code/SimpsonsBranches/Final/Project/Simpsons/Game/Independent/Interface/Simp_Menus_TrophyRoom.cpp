// Trophy room: per-character trophy carousel, same scheme as the cliche screen. Trophy unlocks when every
// collectible in its level is collected (or the collectibles cheat is on); description shown once unlocked.
// NOTE: the memory-management object is defined first, so it's constructed before the HUD ID tables.
#include "Asura_MemoryManagement_System.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Menus.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_Audio.h"
#include "Simp_Settings.h"
#include "Asura_CommandConsole.h"
#include "Simp_Bart_HUD.h"
#include "Simp_Homer_HUD.h"
#include "Simp_Lisa_HUD.h"
#include "Simp_Marge_HUD.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Timers.h"
#include "Asura_String.h"
#include "Asura_Hash.h"

// Per-character trophies: group, locked and unlocked image IDs, and the level whose collectibles unlock it.
static Simp_Trophy_Item g_auHomerTrophyID[10] = {
    {0x483ac214u, 0xce386113u, 0x2a7bcca7u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0, 0},
    {0x483ac215u, 0xb0162ab2u, 0x7b25aaa8u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 1, 0},
    {0x483ac216u, 0x91f3f451u, 0xcbcf88a9u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 2, 0},
    {0x483ac217u, 0x73d1bdf0u, 0x1c7966aau, 0, 0, 0, 0.0f, 0.0f, 0.0f, 3, 0},
    {0x483ac218u, 0x55af878fu, 0x6d2344abu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 4, 0},
    {0x483ac219u, 0x378d512eu, 0xbdcd22acu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 5, 0},
    {0x483ac21au, 0x196b1acdu, 0x0e7700adu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 6, 0},
    {0x483ac21bu, 0xfb48e46cu, 0x5f20deaeu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 7, 0},
    {0x483ac21cu, 0xdd26ae0bu, 0xafcabcafu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 8, 0},
    {0xbf1d809cu, 0xb00d7f8bu, 0x8a607b2fu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 9, 0}
};
static Simp_Trophy_Item g_auBartTrophyID[11] = {
    {0xf4d35fdbu, 0x08920233u, 0xa0295ff5u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0, 0},
    {0xf4d35fdcu, 0xea6fcbd2u, 0xf0d33df6u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 1, 0},
    {0xf4d35fddu, 0xcc4d9571u, 0x417d1bf7u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 2, 0},
    {0xf4d35fdeu, 0xae2b5f10u, 0x9226f9f8u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 3, 0},
    {0xf4d35fdfu, 0x900928afu, 0xe2d0d7f9u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 4, 0},
    {0xf4d35fe0u, 0x71e6f24eu, 0x337ab5fau, 0, 0, 0, 0.0f, 0.0f, 0.0f, 5, 0},
    {0xf4d35fe1u, 0x53c4bbedu, 0x842493fbu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 6, 0},
    {0xf4d35fe2u, 0x35a2858cu, 0xd4ce71fcu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 7, 0},
    {0xf4d35fe3u, 0x17804f2bu, 0x25784ffdu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 8, 0},
    {0xa5989bb5u, 0xf4425899u, 0xfdbfa7cfu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 9, 0},
    {0xa5989bb6u, 0xd6202238u, 0x4e6985d0u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 10, 0}
};
static Simp_Trophy_Item g_auLisaTrophyID[7] = {
    {0x9e3ed559u, 0x4130f973u, 0x7b2910f1u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0, 0},
    {0x9e3ed55au, 0x48e29ed2u, 0xd5047b32u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 1, 0},
    {0x9e3ed55bu, 0x50944431u, 0x2edfe573u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 2, 0},
    {0x9e3ed55cu, 0x5845e990u, 0x88bb4fb4u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 3, 0},
    {0x9e3ed55du, 0x5ff78eefu, 0xe296b9f5u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 4, 0},
    {0x9e3ed55eu, 0x67a9344eu, 0x3c722436u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 5, 0},
    {0x9e3ed55fu, 0x6f5ad9adu, 0x964d8e77u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 6, 0}
};
static Simp_Trophy_Item g_auMargeTrophyID[3] = {
    {0xa44ba830u, 0x6b8066d3u, 0x70a63c1fu, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0, 0},
    {0xa44ba831u, 0x73320c32u, 0xca81a660u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 1, 0},
    {0xa44ba832u, 0x7ae3b191u, 0x245d10a1u, 0, 0, 0, 0.0f, 0.0f, 0.0f, 2, 0}
};
// Each trophy's description text, by character.
static unsigned int g_auHomerTrophyDesc[10] = {
    Asura_GetHashID("FE_Trophy_Homer_LAND_OF_CHOCOLATE_XEN"),
    Asura_GetHashID("FE_Trophy_Homer_BARTMAN_BEGINS_XEN"),
    Asura_GetHashID("FE_Trophy_Homer_EIGHTY_BITES_XEN"),
    Asura_GetHashID("FE_Trophy_Homer_COLOSSAL_DONUT_XEN"),
    Asura_GetHashID("FE_Trophy_Homer_SPRINGFIELD_STOOD_STILL_XEN"),
    Asura_GetHashID("FE_Trophy_Homer_BARGAIN_BIN_XEN"),
    Asura_GetHashID("FE_Trophy_Homer_NEVERQUEST_XEN"),
    Asura_GetHashID("FE_Trophy_Homer_MEDAL_OF_HOMER_XEN"),
    Asura_GetHashID("FE_Trophy_Homer_BIG_SUPER_XEN"),
    Asura_GetHashID("FE_Trophy_Homer_MEET_THY_PLAYER_XEN")
};
static unsigned int g_auBartTrophyDesc[11] = {
    Asura_GetHashID("FE_Trophy_Bart_BARTMAN_BEGINS_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_EIGHTY_BITES_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_TREEHUGGER_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_CHEATER_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_DOLPHINS_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_COLOSSAL_DONUT_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_SPRINGFIELD_STOOD_STILL_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_BARGAIN_BIN_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_MEDAL_OF_HOMER_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_RHYMES_WITH_COMPLAINING_XEN"),
    Asura_GetHashID("FE_Trophy_Bart_MEET_THY_PLAYER_XEN")
};
static unsigned int g_auLisaTrophyDesc[7] = {
    Asura_GetHashID("FE_Trophy_Lisa_TREEHUGGER_XEN"),
    Asura_GetHashID("FE_Trophy_Lisa_MOB_RULES_XEN"),
    Asura_GetHashID("FE_Trophy_Lisa_CHEATER_XEN"),
    Asura_GetHashID("FE_Trophy_Lisa_DOLPHINS_XEN"),
    Asura_GetHashID("FE_Trophy_Lisa_GRAND_THEFT_SCRATCHY_XEN"),
    Asura_GetHashID("FE_Trophy_Lisa_BIG_SUPER_XEN"),
    Asura_GetHashID("FE_Trophy_Lisa_MEET_THY_PLAYER_XEN")
};
static unsigned int g_auMargeTrophyDesc[11] = {
    Asura_GetHashID("FE_Trophy_Marge_MOB_RULES_XEN"),
    Asura_GetHashID("FE_Trophy_Marge_NEVERQUEST_XEN"),
    Asura_GetHashID("FE_Trophy_Marge_GRAND_THEFT_SCRATCHY_XEN")
};

// A character's trophy set: the character, trophy count, the trophies and their descriptions.
struct Simp_Trophy_Info {
    int iCharacter;
    int iCount;
    Simp_Trophy_Item *pxItems;
    unsigned int *puDescIDs;
};
static Simp_Trophy_Info g_axTrophyInfo[4] = {
    {0, 11, g_auBartTrophyID, g_auBartTrophyDesc},
    {1, 7, g_auLisaTrophyID, g_auLisaTrophyDesc},
    {2, 10, g_auHomerTrophyID, g_auHomerTrophyDesc},
    {3, 3, g_auMargeTrophyID, g_auMargeTrophyDesc}
};

// Shows the current trophy's description, or none while it's locked.
static inline void Trophy_UpdateTextDetails()
{
    Asura_GUIMenu_Menu_Page *pxPage = Asura_GUIMenu_System::GetMenuPageByID(0xda053c73u);   // "WII_TrophyRoom"
    if (pxPage) {
        Asura_GUIMenu_Element_Text *pxText = (Asura_GUIMenu_Element_Text *)pxPage->FindContainerItemByID(0xcae2e2adu);
        if (pxText) {
            if (Simp_Menus::s_bTrophyUnlocked[Simp_Menus::s_iTrophyCurrent]) {
                pxText->SetTextID(g_axTrophyInfo[Simp_Menus::s_eTrophyCharacter].puDescIDs[Simp_Menus::s_iTrophyCurrent]);
            }
            else {
                pxText->SetTextID(0);
            }
        }
    }
}

// Locks the trophy unless every collectible of its level is collected.
static inline void Trophy_CheckCollectibles(unsigned int u, Simp_PlayerProfile *pxProfile)
{
    for(unsigned int v=0;v<16;v++) {
        int iBit;
        switch(Simp_Menus::s_eTrophyCharacter) {
        case 2:
            iBit=Simp_Homer_HUD::GetCollectibleBitIndex(g_auHomerTrophyID[u].iLevelIndex,v);
            if(iBit==-1) v=16;
            else if(!Simp_PlayerProfile::IsBitSet(pxProfile->m_aucHomer,iBit,72)) Simp_Menus::s_bTrophyUnlocked[u]=false;
            break;
        case 3:
            iBit=Simp_Marge_HUD::GetCollectibleBitIndex(g_auMargeTrophyID[u].iLevelIndex,v);
            if(iBit==-1) v=16;
            else if(!Simp_PlayerProfile::IsBitSet(pxProfile->m_aucMarge,iBit,32)) Simp_Menus::s_bTrophyUnlocked[u]=false;
            break;
        case 1:
            iBit=Simp_Lisa_HUD::GetCollectibleBitIndex(g_auLisaTrophyID[u].iLevelIndex,v);
            if(iBit==-1) v=16;
            else if(!Simp_PlayerProfile::IsBitSet(pxProfile->m_aucLisa,iBit,56)) Simp_Menus::s_bTrophyUnlocked[u]=false;
            break;
        case 0:
            iBit=Simp_Bart_HUD::GetCollectibleBitIndex(g_auBartTrophyID[u].iLevelIndex,v);
            if(iBit==-1) v=16;
            else if(!Simp_PlayerProfile::IsBitSet(pxProfile->m_aucBart,iBit,80)) Simp_Menus::s_bTrophyUnlocked[u]=false;
            break;
        }
    }
}

void Simp_Menus::Trophy_RegisterConsoleVars()
{
    for (unsigned int u = 0; u < 11; u++) {
        wchar_t awszBuffer[32];
        Asura_PrintfToBfr(awszBuffer, L"Trophy.Got_%d", 32, true, u + 1);
        Asura_CommandConsole::AddVar(awszBuffer, &s_bTrophyUnlocked[u], Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    }
    Asura_CommandConsole::AddVar(L"Trophy.Index", &s_iTrophyDisplayCurrent, 1, 12, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Trophy.CharIndex", (unsigned int *)&s_eTrophyCharacter, 0, 3,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Trophy.Init", ConsoleCmd_InitTrophyScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Trophy.DeInit", ConsoleCmd_DeInitTrophyScreen, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

// Trophy carousel scroll. Left/right starts a scroll (sound 3, or 4 at either end) and updates the description;
// pause button goes back to the pause menu. Five visible slots from the current trophy; positions tween between
// carousel stops, trophies fade over the outer 50 units, incoming/outgoing ones scale.
void Simp_Menus::Trophy_Update()
{
    bool bScrolledRight;
    Simp_Trophy_Item *pxItem;
    Asura_Vector_3 xPos(-512.0f,0.0f,0.0f);
    bool bScrolledLeft=false;
    bScrolledRight = false;
    if(s_bTrophyRoomActive==true) {
        int iCurrent=s_iTrophyCurrent;
        unsigned int u=Asura_GUIMenu_System::s_uButtonInput;
        s_iTrophyDisplayCurrent=s_iTrophyCurrent+1;
        if(0.0f==s_fScrollDir) {
            if(u & 8) {
                s_iTrophyCurrent=iCurrent+1;
                s_fScrollDir=-1.0f;
                s_fScroll=1.0f;
                if(s_iTrophyCurrent>=g_axTrophyInfo[s_eTrophyCharacter].iCount) {
                    s_iTrophyCurrent=g_axTrophyInfo[s_eTrophyCharacter].iCount-1;
                    s_fScrollDir=0.0f;
                    s_fScroll=0.0f;
                    Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
                }
                else Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_VALUE_CHANGE);
                Trophy_UpdateTextDetails();
            }
            else if(u & 4) {
                s_fScrollDir=1.0f;
                s_iTrophyCurrent=iCurrent-1;
                s_fScroll=0.0f;
                if(s_iTrophyCurrent<0) {
                    s_iTrophyCurrent=0;
                    s_fScrollDir=0.0f;
                    s_fScroll=0.0f;
                    Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
                }
                else Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_VALUE_CHANGE);
                Trophy_UpdateTextDetails();
            }
            else if(u & 0x20) {
                s_bPausedWhileTrophyScreenOn=true;
                Asura_GUIMenu_System::CloseMenuPage(0xda053c73u);   // "WII_TrophyRoom"
                BeginPauseSequence(Asura_GUIMenu_System::s_uControlMapIndexInUse);
                Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_CANCEL);
            }
        }
        int i;
        int iSlot=s_iTrophyCurrent==1 ? 1 : 2;
        int iFirst=s_iTrophyCurrent-2;
        iSlot=s_iTrophyCurrent>=2 ? 0 : iSlot;
        iFirst=s_iTrophyCurrent==0 ? 0 : iFirst;
        if(s_iTrophyCurrent==1) iFirst=s_iTrophyCurrent-1;
        for(int i=0;i<5;i++) {
            s_apxTrophyItems[i]=0;
            s_axTrophyScrollPos[i].x=-512.0f;
            s_axTrophyScrollPos[i].y=-512.0f;
        }
        Asura_RGBA xHidden(1.0f,1.0f,1.0f,0.0f);
        for(i=0;i<g_axTrophyInfo[s_eTrophyCharacter].iCount;i++) {
            Simp_Trophy_Item *pxTrophy=&g_axTrophyInfo[s_eTrophyCharacter].pxItems[i];
            pxTrophy->pxGroup->SetLocalPos(xPos);
            pxTrophy->pxLocked->SetColour(&xHidden);
            pxTrophy->pxUnlocked->SetColour(&xHidden);
            if(i>=iFirst) {
                s_apxTrophyItems[iSlot]=pxTrophy;
                iSlot++;
                if(iSlot>4) break;
            }
        }
        if(s_fScrollDir<0.0f) {
            for(int i=0;i<4;i++) Movies_PosTween(&s_axTrophyScrollPos[i],&s_axTrophyPos[i+1],&s_axTrophyPos[i],s_fScroll);
            s_fTrophyIncommingScaleAdd=(1.0f-s_fScroll)*s_fTrophyScaleMax;
            s_fTrophyOutgoingScaleAdd=s_fScroll*s_fTrophyScaleMax;
            s_fScroll+=5.0f*(Asura_Timers::GetFrameTime()*s_fScrollDir);
            if(s_fScroll<0.0f) {
                s_fScroll=0.0f;
                bScrolledLeft=true;
                s_fScrollDir=0.0f;
                s_fTrophyIncommingScaleAdd=s_fTrophyScaleMax;
                s_fTrophyOutgoingScaleAdd=0.0f;
            }
        }
        else if(s_fScrollDir>0.0f) {
            for(int i=1;i<5;i++) Movies_PosTween(&s_axTrophyScrollPos[i],&s_axTrophyPos[i],&s_axTrophyPos[i-1],s_fScroll);
            s_fTrophyIncommingScaleAdd=s_fScroll*s_fTrophyScaleMax;
            s_fTrophyOutgoingScaleAdd=(1.0f-s_fScroll)*s_fTrophyScaleMax;
            s_fScroll+=5.0f*(Asura_Timers::GetFrameTime()*s_fScrollDir);
            if(s_fScroll>1.0f) {
                s_fScroll=1.0f;
                bScrolledRight=true;
                s_fScrollDir=0.0f;
                s_fTrophyIncommingScaleAdd=s_fTrophyScaleMax;
                s_fTrophyOutgoingScaleAdd=0.0f;
            }
        }
        Asura_Vector_3 *pxPos=0.0f!=s_fScrollDir ? s_axTrophyScrollPos : s_axTrophyPos;
        Asura_RGBA xColour(1.0f,1.0f,1.0f,0.0f);
        float fLeft=s_axTrophyPos[1].x-50.0f;
        float fRight=50.0f+s_axTrophyPos[3].x;
        for(int i=0;i<5;i++,pxPos++) {
            pxItem=s_apxTrophyItems[i];
            if(pxItem) {
                pxItem->pxGroup->SetLocalPos(*pxPos);
                if(pxPos->x<fLeft || pxPos->x>fRight) xColour.m_fA=0.0f;
                else if(pxPos->x>=fLeft && pxPos->x<=s_axTrophyPos[1].x) xColour.m_fA=(pxPos->x-fLeft)/50.0f;
                else if(pxPos->x>=s_axTrophyPos[3].x && pxPos->x<=fRight) xColour.m_fA=(fRight-pxPos->x)/50.0f;
                else xColour.m_fA=1.0f;
                pxItem->pxLocked->SetColour(&xColour);
                pxItem->pxUnlocked->SetColour(&xColour);
            }
        }
        if(s_fScrollDir<0.0f || bScrolledLeft==true) {
            Asura_GUIMenu_Dims xDims;
            if(s_apxTrophyItems[2]) {
                xDims.width=s_apxTrophyItems[2]->fWidth*(1.0f+s_fTrophyIncommingScaleAdd);
                xDims.height=s_apxTrophyItems[2]->fHeight*(1.0f+s_fTrophyIncommingScaleAdd);
                s_apxTrophyItems[2]->pxLocked->SetDims(&xDims);
                s_apxTrophyItems[2]->pxUnlocked->SetDims(&xDims);
            }
            if(s_apxTrophyItems[1]) {
                xDims.width=s_apxTrophyItems[1]->fWidth*(1.0f+s_fTrophyOutgoingScaleAdd);
                xDims.height=s_apxTrophyItems[1]->fHeight*(1.0f+s_fTrophyOutgoingScaleAdd);
                s_apxTrophyItems[1]->pxLocked->SetDims(&xDims);
                s_apxTrophyItems[1]->pxUnlocked->SetDims(&xDims);
            }
        }
        else if(s_fScrollDir>0.0f || bScrolledRight==true) {
            Asura_GUIMenu_Dims xDims;
            if(s_apxTrophyItems[2]) {
                xDims.width=s_apxTrophyItems[2]->fWidth*(1.0f+s_fTrophyIncommingScaleAdd);
                xDims.height=s_apxTrophyItems[2]->fHeight*(1.0f+s_fTrophyIncommingScaleAdd);
                s_apxTrophyItems[2]->pxLocked->SetDims(&xDims);
                s_apxTrophyItems[2]->pxUnlocked->SetDims(&xDims);
            }
            if(s_apxTrophyItems[3]) {
                xDims.width=s_apxTrophyItems[3]->fWidth*(1.0f+s_fTrophyOutgoingScaleAdd);
                xDims.height=s_apxTrophyItems[3]->fHeight*(1.0f+s_fTrophyOutgoingScaleAdd);
                s_apxTrophyItems[3]->pxLocked->SetDims(&xDims);
                s_apxTrophyItems[3]->pxUnlocked->SetDims(&xDims);
            }
        }
    }
}

// Trophy room setup for the current character. Carousel stops from the page's centre/left/right markers. Sets
// each trophy's elements and size, and the unlocked ones (every collectible of the trophy's level).
bool Simp_Menus::ConsoleCmd_InitTrophyScreen(bool help)
{
    unsigned int u;
    s_bTrophyRoomActive=true;
    Asura_GUIMenu_Menu_Page *pxPage=Asura_GUIMenu_System::FindMenuPageByID(0xda053c73u);   // "WII_TrophyRoom"
    Asura_GUIMenu_Element_Base *pxCentre;
    Asura_GUIMenu_Element_Base *pxLeft;
    Asura_GUIMenu_Element_Base *pxRight;
    if(s_eTrophyCharacter==0) {
        pxCentre=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x80e4ab5au);
        pxLeft=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x80e4ab5bu);
        pxRight=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x80e4ab5cu);
    }
    else {
        pxCentre=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x2ff4c634u);
        pxLeft=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x2ff4c635u);
        pxRight=(Asura_GUIMenu_Element_Base *)pxPage->FindContainerObject(0x2ff4c636u);
    }
    s_axTrophyPos[1]=pxCentre->GetWorldPos();
    s_axTrophyPos[2]=pxLeft->GetWorldPos();
    s_axTrophyPos[3]=pxRight->GetWorldPos();
    Asura_GUIMenu_Dims xSmall=pxCentre->GetDims();
    Asura_GUIMenu_Dims xLarge=pxLeft->GetDims();
    s_axTrophyPos[0].x=-xSmall.width;
    s_axTrophyPos[0].y=s_axTrophyPos[1].y;
    s_axTrophyPos[0].z=0.0f;
    s_axTrophyPos[4].x=s_axTrophyPos[3].x+Asura_Maths::Abs(s_axTrophyPos[1].x-s_axTrophyPos[0].x);
    s_axTrophyPos[4].y=s_axTrophyPos[3].y;
    s_axTrophyPos[4].z=0.0f;
    s_fTrophyScaleMax=xLarge.width/xSmall.width-1.0f;
    // NOTE: this off-screen position is unused, as in the original.
    Asura_Vector_3 xOffscreenPos(-512.0f,0.0f,0.0f);
    Simp_PlayerProfile *xProfile=Simp_Settings::GetPlayerProfile(0);
    float fHeight=xSmall.height;
    for(u=0;u<(unsigned int)g_axTrophyInfo[s_eTrophyCharacter].iCount;u++) {
        if(u<11 && pxPage && u<(unsigned int)g_axTrophyInfo[s_eTrophyCharacter].iCount) {
            Simp_Trophy_Item *pxTrophy=&g_axTrophyInfo[s_eTrophyCharacter].pxItems[u];
            pxTrophy->pxGroup=pxPage->FindContainerItemByID(pxTrophy->uID);
            pxTrophy->pxLocked=(Asura_GUIMenu_Element_Image *)pxPage->FindContainerItemByID(pxTrophy->uLockID);
            pxTrophy->pxUnlocked=(Asura_GUIMenu_Element_Image *)pxPage->FindContainerItemByID(pxTrophy->uUnlockID);
            pxTrophy->pxLocked->SetDims(xSmall.width,fHeight);
            pxTrophy->pxUnlocked->SetDims(xSmall.width,fHeight);
            pxTrophy->fWidth=xSmall.width;
            pxTrophy->fHeight=fHeight;
        }
        s_bTrophyUnlocked[u]=true;
        if(!IsCheatEnabled(2)) Trophy_CheckCollectibles(u,xProfile);
    }
    s_iTrophyCurrent=0;
    s_fTrophyOutgoingScaleAdd=1.0f;
    s_fTrophyIncommingScaleAdd=1.0f+s_fTrophyScaleMax;
    Simp_Trophy_Item *pxFirst=g_axTrophyInfo[s_eTrophyCharacter].pxItems;
    Asura_GUIMenu_Dims xDims={pxFirst->fWidth*(1.0f+s_fTrophyScaleMax),pxFirst->fHeight*(1.0f+s_fTrophyScaleMax)};
    pxFirst->pxLocked->SetDims(xDims);
    pxFirst->pxUnlocked->SetDims(xDims);
    s_fScroll=0.0f;
    s_fScrollDir=0.0f;
    Asura_Vector_3 xOffscreen(-512.0f,0.0f,0.0f);
    for(u=0;u<(unsigned int)g_axTrophyInfo[s_eTrophyCharacter].iCount;u++) {
        g_axTrophyInfo[s_eTrophyCharacter].pxItems[u].pxGroup->SetLocalPos(xOffscreen);
    }
    Trophy_UpdateTextDetails();
    return true;
}

bool Simp_Menus::ConsoleCmd_DeInitTrophyScreen(bool help)
{
    if(help) Asura_CommandConsole::Printf("Shutdown the trophy screen.");
    else {
        s_bTrophyRoomActive=false;
        Asura_GUIMenu_Dims xDims;
        Simp_Trophy_Item *pxTrophy;
        for(unsigned int u=0;u<(unsigned int)g_axTrophyInfo[s_eTrophyCharacter].iCount;u++) {
            pxTrophy=&g_axTrophyInfo[s_eTrophyCharacter].pxItems[u];
            xDims.width=pxTrophy->fWidth;
            xDims.height=pxTrophy->fHeight;
            pxTrophy->pxLocked->SetDims(xDims);
            pxTrophy->pxUnlocked->SetDims(xDims);
        }
    }
    return true;
}
