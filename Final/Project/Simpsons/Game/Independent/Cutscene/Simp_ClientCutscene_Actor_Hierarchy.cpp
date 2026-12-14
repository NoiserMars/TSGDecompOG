// TSG cutscene hierarchy actor: the engine's client hierarchy actor + the on-model (eye/face) anim and particle
// attachments the in-game characters get (Lisa's necklace; Marge's three hair effects and necklace or hair band),
// picked by skin hash.
// Render draws the model twice (once with hierarchy flag bit 1 set, once after updating the on-model anims), then
// plays a footstep material sound for the frame's footstep anim flags.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new (malloc)

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: it is defined before the particle data headers so that it is constructed before their tables.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Lisa_PFXData.h"
#include "Simp_Marge_PFXData.h"
#include "Simp_SpecialFX.h"

// Outline and darken colours from Simp_SpecialFX.h. Each including file gets its own copy.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

#include "Simp_Cutscene.h"
#include "Asura_Cutscene_Attachment.h"
#include "Simp_OnModelAnimation_System.h"
#include "Simp_PFX_ParticleObject.h"
#include "Simp_AnimationAttachment.h"
#include "Simp_Material_System.h"
#include "Simp_Material_Sound_System.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hash.h"

Simp_ClientCutscene_Actor_Hierarchy::Simp_ClientCutscene_Actor_Hierarchy(Asura_Cutscene *pxCutscene,
                                                                         Asura_Cutscene_Actor_Type eType)
    : Asura_ClientCutscene_Actor_Hierarchy(pxCutscene, eType)
{
    m_uOnModelAnimHash = 0;
    m_iHairAttachID = -1;
    m_bHasOnModelAnim = false;
    m_bOnModelInitialised = false;
}

// Engine Finish, then the ctor's values again.
void Simp_ClientCutscene_Actor_Hierarchy::Finish()
{
    Asura_ClientCutscene_Actor_Hierarchy::Finish();

    m_uOnModelAnimHash = 0;
    m_iHairAttachID = -1;
    m_bHasOnModelAnim = false;
    m_bOnModelInitialised = false;
}

void Simp_ClientCutscene_Actor_Hierarchy::Render()
{
    if (m_bOnModelInitialised && !m_bHasOnModelAnim) {
        Asura_ClientCutscene_Actor_Hierarchy::Render();
        return;
    }

    // Engine Render's own guards, repeated.
    if (!m_bAttached && NumberOfTracks && !DontRender && Animation) {
        bool bFlagWasSet = (m_uHierarchyFlags & 2) != 0;
        m_uHierarchyFlags |= 2;
        Asura_ClientCutscene_Actor_Hierarchy::Render();
        if (!m_bOnModelInitialised)
            InitialiseOnModelAndAttachments();
        if (bFlagWasSet)
            return;

        m_uHierarchyFlags &= ~2;
        if (m_bHasOnModelAnim) {
            Simp_OnModelAnimation_System::UpdateOnModelAnim(Animation, m_uOnModelAnimHash, 0, m_iHairAttachID, 0);
            for (int i = 0; i < m_iNumberOfAttachments; ++i) {
                Asura_Animation *pxAttached = m_ppxAttachments[i]->GetAnimation();
                if (pxAttached && pxAttached->Skin && pxAttached->Skin->m_uNameHashID == 0xbf878590)    // "maggie"
                    Simp_OnModelAnimation_System::UpdateOnModelAnim(
                        pxAttached, 0, 0, Animation->Skin->m_uNameHashID == 0x0e7fd626 ? -1 : 50022, 0);    // "marge_nq"
            }
        }
        Asura_ClientCutscene_Actor_Hierarchy::Render();

        int iFlags = Animation->GetFlagsForAllAnimsLastFrame();
        if ((iFlags & 1) || (iFlags & 2)) {
            SIMP_MATERIAL_TYPE eMaterial =
                Simp_Material_System::GetMaterialTypeFromMaterialID(Animation->GetGroundMaterialID());
            Asura_Vector_3 xPosition;
            GetSoundPosition(xPosition);
            if (iFlags & 1)
                Simp_Material_Sound_System::PlayEvent(eMaterial, SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP, &xPosition, 999,
                                                      1.0f);
            else if (iFlags & 2)
                Simp_Material_Sound_System::PlayEvent(eMaterial, SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP, &xPosition, 999,
                                                      1.0f);
        }
    }
}

// Runs once (Render keeps calling it until m_bOnModelInitialised is set). Picks the on-model animation and particle
// attachments by skin, then gives marker attachments 0x27a109e9 / 0x96e81723 the actor's line ID.
void Simp_ClientCutscene_Actor_Hierarchy::InitialiseOnModelAndAttachments()
{
    if (!Animation || !Animation->Skin)
        return;

    // NOTE: the skin hash is switched on as a signed int, as in the original.
    switch ((int)Animation->Skin->m_uNameHashID) {
    default:
        m_bOnModelInitialised = true;
        break;
    case 0x05eda773:    // "homer"
    case (int)0xe312b12e:   // "homer_gi"
    case (int)0xbc60ec3a:   // "homer_japan"
    case 0x692d7146:    // "homer_link"
        m_uOnModelAnimHash = 0x1b1c278b;    // "homer_onmodel_turnaround"
        m_bHasOnModelAnim = true;
        m_bOnModelInitialised = Simp_OnModelAnimation_System::InitOnModelAnim(Animation, m_uOnModelAnimHash, 0, 999, 0);
        break;
    case (int)0xec256720:   // "bart_Gi"
    case 0x002e06c1:    // "Bart"; "bart"
        m_uOnModelAnimHash = 0x1ab8b97d;    // "bart_onmodel_turnaround"
        m_bHasOnModelAnim = true;
        m_bOnModelInitialised = Simp_OnModelAnimation_System::InitOnModelAnim(Animation, m_uOnModelAnimHash, 0, 999, 0);
        break;
    case 0x0032b08b:    // "lisa"
    case 0x3c90c352:    // "lisa_japan"; "Lisa_Japan"
        // Lisa (the same id and necklace data as the buddy Lisa).
        m_iHairAttachID = 50015;
        m_bHasOnModelAnim = true;
        m_bOnModelInitialised = Simp_OnModelAnimation_System::InitLisaOnModelAnim(Animation, 999, 0);
        if (m_bOnModelInitialised) {
            Simp_OnModelAnimation_System::AttachEyelashes(Animation, 0xd9203f75, 50008);    // "lisa_eyelashes"
            int iLisaNecklacePFXID = Simp_PFX_ParticleObject::Create(axLISA_NECKLACE_PFX_POSITIONS, 13, 0xe766e360, 15);    // "LisaPearls2_E"
            Simp_AnimationAttachment_PFX *pxNecklace = new Simp_AnimationAttachment_PFX(iLisaNecklacePFXID, true);
            pxNecklace->LinkAttachment(Animation, 0x6fb5beaa, true);    // "lisa_necklace"
        }
        break;
    case 0x0e7fd626:    // "marge_nq"
    case 0x062dd2bc:    // "marge"
        // Marge.
        m_uOnModelAnimHash = 0xef043da2;    // "marge_onmodel_turnaround"
        m_bHasOnModelAnim = true;
        m_bOnModelInitialised = Simp_OnModelAnimation_System::InitOnModelAnim(Animation, m_uOnModelAnimHash, 0, 999, 0);
        if (m_bOnModelInitialised) {
            Simp_OnModelAnimation_System::AttachEyelashes(Animation, 0xc0df1866, 50008);    // "marge_eyelashes"
            unsigned int uOutlineID = (Simp_SpecialFX::GetLineID(Animation) << 8) | 93;
            int iHair1PFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIR1_PFX_POSITIONS, 2, 0x69f8ce38, 15);    // "MargeHairBlobby_E"
            int iHair2PFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIR2_PFX_POSITIONS, 3, 0x69f8ce38, 15);    // "MargeHairBlobby_E"
            int iHair3PFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIR3_PFX_POSITIONS, 1, 0x69f8ce38, 15);    // "MargeHairBlobby_E"
            ((Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(iHair1PFXID))->m_uOutlineID = uOutlineID;
            ((Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(iHair2PFXID))->m_uOutlineID = uOutlineID;
            ((Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(iHair3PFXID))->m_uOutlineID = uOutlineID;
            Simp_AnimationAttachment_PFX *pxHair1 = new Simp_AnimationAttachment_PFX(iHair1PFXID, true);
            Simp_AnimationAttachment_PFX *pxHair2 = new Simp_AnimationAttachment_PFX(iHair2PFXID, true);
            Simp_AnimationAttachment_PFX *pxHair3 = new Simp_AnimationAttachment_PFX(iHair3PFXID, true);
            pxHair1->LinkAttachment(Animation, 0x05e73c8f, true);    // "hair1"
            pxHair2->LinkAttachment(Animation, 0x05e73c90, true);    // "hair2"
            pxHair3->LinkAttachment(Animation, 0x05e73c91, true);    // "hair3"

            // Hair band on the NeverQuest Marge skin 0x0e7fd626 (linked to the first hair bone), necklace otherwise.
            // NOTE: the bone hash is declared first, as the original build needs.
            unsigned int uBoneHash;
            int iPFXID;
            if (Animation->Skin && Animation->Skin->m_uNameHashID == 0x0e7fd626) {    // "marge_nq"
                iPFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIRBAND_PFX_POSITIONS, 13, 0xeee0a84f, 15);    // "MargePearls2_E"
                uBoneHash = 0x05e73c8f;    // "hair1"
            } else {
                iPFXID = Simp_PFX_ParticleObject::Create(axMARGE_NECKLACE_PFX_POSITIONS, 12, 0xeee0a84f, 15);    // "MargePearls2_E"
                uBoneHash = 0x309cd176;    // "necklace"
            }
            Simp_AnimationAttachment_PFX *pxAttachment = new Simp_AnimationAttachment_PFX(iPFXID, true);
            if (pxAttachment->LinkAttachment(Animation, uBoneHash, true))
                pxAttachment->SetID(50019);

            // Maggie (skin 0xbf878590) attached to Marge gets her hair.
            for (int i = 0; i < m_iNumberOfAttachments; ++i) {
                Asura_Animation *pxAttached = m_ppxAttachments[i]->GetAnimation();
                if (pxAttached && pxAttached->Skin && pxAttached->Skin->m_uNameHashID == 0xbf878590)    // "maggie"
                    Simp_OnModelAnimation_System::AttachMaggieHair(pxAttached);
            }
        }
        break;
    }

    for (int i = 0; i < m_iNumberOfAttachments; ++i) {
        unsigned int uMarkerHash = Asura_GetHashID(m_ppxAttachments[i]->m_xMarkerName.Buffer);
        if (uMarkerHash == 0x27a109e9 || uMarkerHash == 0x96e81723) {    // "l_eyelid", "r_eyelid"
            Asura_Animation *pxAttached = m_ppxAttachments[i]->GetAnimation();
            if (pxAttached)
                Simp_SpecialFX::CopyLineID(pxAttached, Animation);
        }
    }
}
