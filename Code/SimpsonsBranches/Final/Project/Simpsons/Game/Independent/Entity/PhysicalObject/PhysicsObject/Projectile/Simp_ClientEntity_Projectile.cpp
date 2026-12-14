// Client projectile: client physics object with a projectile type. Destroy -> its effect (some types add a sound,
// rumble or camera shake). Create -> trail effects attached. Client update carries the impact sound volumes. Hit on a
// person or surface plays the projectile's impact sound (Bart's alternate ammo has its own); a hard enough hit adds
// an impact effect.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_Projectile.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_PhysicalObject_Message.h"
#include "Simp_Rumble_System.h"
#include "Simp_Material_Sound_System.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Simp_ClientEntity_Projectile::Simp_ClientEntity_Projectile()
{
    Classification = SIMP_ENTITYCLASS_PROJECTILE;
    m_eType = SIMP_PROJECTILE_STONE;
}

// Plays a sound event at the projectile.
#define PROJECTILE_PLAY_SOUND(uHash, fVol)                                                                  \
    {                                                                                                       \
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(uHash, false); \
        if (pxEvent)                                                                                        \
        {                                                                                                   \
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), fVol);                    \
        }                                                                                                   \
    }

// Plays an effect at the projectile, pointing along the direction.
inline void Simp_ClientEntity_Projectile::PlayEffect(unsigned int uPFXHash, const Asura_Vector_3 &xDirection)
{
    Asura_PFX_Entity_Effect::Create(*GetCurrentPosition(), xDirection, uPFXHash, 0, 15);
}

bool Simp_ClientEntity_Projectile::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->GetMsgID())
    {
    case ASURA_MSG_DESTRUCT:
        switch (m_eType)
        {
        case SIMP_PROJECTILE_M80:
            PlayEffect(0x084ad3a7, Asura_Vector_3(0.0f, -1.0f, 0.0f));    // "Gen_grenade_explode_E"
            PROJECTILE_PLAY_SOUND(0x214cbeac, 1.0f);    // "exp_slgnsht_grenade"
            Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_WORLD_MEDIUM_LONG, *GetCurrentPosition());
            break;
        case SIMP_PROJECTILE_SKULL:
            PlayEffect(0x084ad3a7, Asura_Vector_3(0.0f, -1.0f, 0.0f));    // "Gen_grenade_explode_E"
            break;
        case SIMP_PROJECTILE_GUMMI:
            PlayEffect(0xfc832184, Asura_Vector_3(0.0f, -1.0f, 0.0f));    // "Gen_Gummy_explode_E"
            Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_WORLD_HEAVY_LONG, *GetCurrentPosition());
            break;
        case SIMP_PROJECTILE_SELMATTY_PROJECTILE:
            Simp_ClientEntity_Player::StartShakeForAllPlayers(0.075f, 15.0f, 0.5f, *GetCurrentPosition(), 20.0f);
            PlayEffect(0x3c0d4029, Asura_Vector_3(0.0f, 0.0f, 1.0f));    // "NEVQ_Selmatty_attack_HIT_E"
            break;
        case SIMP_PROJECTILE_SELMATTY_FIRE:
            Simp_ClientEntity_Player::StartShakeForAllPlayers(0.075f, 15.0f, 0.5f, *GetCurrentPosition(), 20.0f);
            PlayEffect(0x9830595d, Asura_Vector_3(0.0f, 0.0f, 1.0f));    // "dustpuff_E"
            break;
        case SIMP_PROJECTILE_LARDLAD_LASER:
            Simp_ClientEntity_Player::StartShakeForAllPlayers(0.05f, 20.0f, 0.5f, *GetCurrentPosition(), 10.0f);
            PlayEffect(0x8813af9c, Asura_Vector_3(0.0f, 0.0f, 1.0f));    // "LardLad_Laser_explode_E"
            break;
        case SIMP_PROJECTILE_BARREL:
            PlayEffect(0xa3635d75, Asura_Vector_3(0.0f, -1.0f, 0.0f));    // "Wood_explode_E"
            break;
        case SIMP_PROJECTILE_MARTIALARTS_FIREBALL:
        case SIMP_PROJECTILE_SUMO_FIREBALL:
        case SIMP_PROJECTILE_SUMO_ICEBALL:
        case SIMP_PROJECTILE_SUMO_RAINBOW:
            PlayEffect(0x3265221e, Asura_Vector_3(0.0f, -1.0f, 0.0f));    // "Gen_explosionfx_E"
            break;
        case SIMP_PROJECTILE_LIGHTNING_BOLT:
            PlayEffect(0xb93174b3, Asura_Vector_3(0.0f, -1.0f, 0.0f));    // "GEN_Lightningstrike_E"
            break;
        }
        break;

    case ASURA_MSG_CLIENTUPDATE:
        ProcessProjectileUpdate((const Simp_MsgData_Projectile_ClientUpdate *)pxMsg->GetData(), pxMsg->GetSentTime());
        return true;
    }

    return Simp_ClientEntity_PhysicsObject::HandleMessage(pxMsg);
}

// Plays the surface hit's impact sound (the surface's, or the alternate ammo's), then the person hit's. Either one
// above quarter volume adds the impact effect.
void Simp_ClientEntity_Projectile::ProcessProjectileUpdate(const Simp_MsgData_Projectile_ClientUpdate *pxMsgData,
                                                           float fServerTime)
{
    ProcessPhysicsUpdate(pxMsgData, fServerTime);

    SIMP_PROJECTILE eType = pxMsgData->m_eType;
    bool bPlayImpactEffect = false;

    if (pxMsgData->m_fImpactMaterialSoundVolume > 0.0f)
    {
        if (Simp_ClientEntity_Bart::IsAlternateAmmo(eType))
        {
            float fAmmoVolume = pxMsgData->m_fImpactMaterialSoundVolume;
            PlayAlternateAmmoImpactSound(pxMsgData->m_eType, fAmmoVolume);
        }
        else
        {
            PlayProjectileImpactSound(pxMsgData, false);
        }

        if (pxMsgData->m_fImpactMaterialSoundVolume > 0.25f)
        {
            bPlayImpactEffect = true;
        }
    }

    if (pxMsgData->m_fImpactPersonSoundVolume > 0.0f)
    {
        if (Simp_ClientEntity_Bart::IsAlternateAmmo(eType))
        {
            float fAmmoVolume = pxMsgData->m_fImpactPersonSoundVolume;
            PlayAlternateAmmoImpactSound(pxMsgData->m_eType, fAmmoVolume);
        }
        else
        {
            PlayProjectileImpactSound(pxMsgData, true);
        }

        if (pxMsgData->m_fImpactPersonSoundVolume > 0.25f)
        {
            bPlayImpactEffect = true;
        }
    }

    if (bPlayImpactEffect)
    {
        PlayEffect(0xb9aeebbb, Asura_Vector_3(0.0f, -1.0f, 0.0f));    // "Gen_impact_E"
    }

    m_eType = pxMsgData->m_eType;
}

// Impact sound for each projectile type. bPerson picks the person sound (and its volume) over the surface sound.
// Types with no sound of their own play the material's impact sound on a surface.
void Simp_ClientEntity_Projectile::PlayProjectileImpactSound(const Simp_MsgData_Projectile_ClientUpdate *pxMsgData,
                                                             bool bPerson)
{
    SIMP_PROJECTILE eType = pxMsgData->m_eType;
    float fVolume;
    SIMP_MATERIAL_TYPE eSurface;
    if (bPerson)
    {
        fVolume = pxMsgData->m_fImpactPersonSoundVolume;
    }
    else
    {
        fVolume = pxMsgData->m_fImpactMaterialSoundVolume;
    }

    switch (eType)
    {
    case SIMP_PROJECTILE_FOOTBALL:
        if (bPerson)
        {
            PROJECTILE_PLAY_SOUND(0x0e21f3b9, fVolume);    // "imp_football_trso"
        }
        else
        {
            PROJECTILE_PLAY_SOUND(0x0e1ecbcd, fVolume);    // "imp_football_mtls"
        }
        break;
    case SIMP_PROJECTILE_MOB_GUN:
    case SIMP_PROJECTILE_SHOTGUN:
    case SIMP_PROJECTILE_LOGGERBULLET:
    case SIMP_PROJECTILE_GUNBULLET:
        if (bPerson)
        {
            PROJECTILE_PLAY_SOUND(0x52263209, fVolume);    // "imp_bullet_torso"
        }
        else
        {
            PROJECTILE_PLAY_SOUND(0x51bf071d, fVolume);    // "imp_bullet_metal"
        }
        break;
    case SIMP_PROJECTILE_MARTIALARTS_FIREBALL:
    case SIMP_PROJECTILE_SUMO_FIREBALL:
    case SIMP_PROJECTILE_SUMO_ICEBALL:
    case SIMP_PROJECTILE_SUMO_RAINBOW:
        PROJECTILE_PLAY_SOUND(0x7ca83250, fVolume);    // "imp_fireball_small"
        break;
    case SIMP_PROJECTILE_STARFISH:
        if (bPerson)
        {
            PROJECTILE_PLAY_SOUND(0xb84599f1, fVolume);    // "imp_starfish_torso"
        }
        else
        {
            PROJECTILE_PLAY_SOUND(0xb8376aa9, fVolume);    // "imp_starfish_solid"
        }
        break;
    case SIMP_PROJECTILE_BARREL:
        PROJECTILE_PLAY_SOUND(0x882aa442, fVolume);    // "imp_ape_barrel"
        break;
    case SIMP_PROJECTILE_LAWYERBRIEF:
        PROJECTILE_PLAY_SOUND(0x99cef524, fVolume);    // "imp_lawyer_paper"
        break;
    case SIMP_PROJECTILE_INK_SQUIRT:
        PROJECTILE_PLAY_SOUND(0x9cc1814a, fVolume);    // "imp_zoid_ink"
        break;
    case SIMP_PROJECTILE_QUILL:
        PROJECTILE_PLAY_SOUND(0xd83718d2, fVolume);    // "imp_quill"
        break;
    case SIMP_PROJECTILE_SKULL:
        PROJECTILE_PLAY_SOUND(0xd84ee92a, fVolume);    // "imp_skull"
        break;
    case SIMP_PROJECTILE_MOB_ROCK:
        PROJECTILE_PLAY_SOUND(0x4a229057, fVolume);    // "imp_mob_rock"
        break;
    case SIMP_PROJECTILE_CROSSBOWBOLT:
        PROJECTILE_PLAY_SOUND(0x7016d5c3, fVolume);    // "imp_morc_crossbow"
        break;
    case SIMP_PROJECTILE_ALIENBOLT:
        PROJECTILE_PLAY_SOUND(0x28592b99, fVolume);    // "imp_alien_ammo"
        break;
    default:
        if (bPerson)
        {
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x202659df, false);    // "code_slingshot_bullet_impact_person"
            if (pxEvent)
            {
                float fPersonVolume = pxMsgData->m_fImpactPersonSoundVolume;
                Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), fPersonVolume);
            }
        }
        else
        {
            float fMaterialVolume = pxMsgData->m_fImpactMaterialSoundVolume;
            eSurface = pxMsgData->m_eImpactSurface;
            Simp_Material_Sound_System::PlayEvent(eSurface, SIMP_MATERIAL_SOUND_SLINGSHOT_BULLET_IMPACT, GetCurrentPosition(),
                                                  pxMsgData->m_uFirer, fMaterialVolume);
        }
        break;
    }
}

// Impact sound for each of Bart's alternate ammo types.
void Simp_ClientEntity_Projectile::PlayAlternateAmmoImpactSound(SIMP_PROJECTILE eType, float fVolume)
{
    switch (eType)
    {
    case SIMP_PROJECTILE_GEODE:
        PROJECTILE_PLAY_SOUND(0x2e48a14b, fVolume);    // "imp_slgnsht_geode_hard"
        break;
    case SIMP_PROJECTILE_PILL:
        PROJECTILE_PLAY_SOUND(0x2b48a35b, fVolume);    // "imp_slgnsht_krusty_pill"
        break;
    case SIMP_PROJECTILE_PINECONE:
        PROJECTILE_PLAY_SOUND(0xaa309926, fVolume);    // "imp_slgnsht_pinecone"
        break;
    case SIMP_PROJECTILE_ARCADEBULLET:
        PROJECTILE_PLAY_SOUND(0x8a50afa6, fVolume);    // "imp_slgnsht_coin_hard"
        break;
    case SIMP_PROJECTILE_ATOM:
        PROJECTILE_PLAY_SOUND(0x522ebb64, fVolume);    // "imp_slgnsht_atom"
        break;
    case SIMP_PROJECTILE_TUNATIN:
        PROJECTILE_PLAY_SOUND(0x04cf8332, fVolume);    // "imp_slgnsht_tuna_can_hard"
        break;
    case SIMP_PROJECTILE_BASEBALL:
        PROJECTILE_PLAY_SOUND(0x8edb32c7, fVolume);    // "imp_slgnsht_baseball_hard"
        break;
    case SIMP_PROJECTILE_M80:
        PROJECTILE_PLAY_SOUND(0xe5b18e5b, fVolume);    // "imp_slgnsht_grenade"
        break;
    case SIMP_PROJECTILE_GOLDBRICK:
        PROJECTILE_PLAY_SOUND(0x5ee154c1, fVolume);    // "imp_slgnsht_gbrick_torso"
        break;
    case SIMP_PROJECTILE_GUMMI:
        PROJECTILE_PLAY_SOUND(0x56a88799, fVolume);    // "imp_gummi_bomb"
        break;
    case SIMP_PROJECTILE_HALO:
        PROJECTILE_PLAY_SOUND(0x5231a24f, fVolume);
        break;
    default:
        PROJECTILE_PLAY_SOUND(0x6928e8f7, fVolume);    // "code_slingshot_bullet_impact_default"
        break;
    }
}

// Sends this projectile a play-effect message that attaches an effect to a marker.
inline bool Simp_ClientEntity_Projectile::AttachEffect(unsigned int uPFXHash, unsigned int uMarkerHash)
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX, sizeof(Simp_MsgData_PlayPFX), GetClassification(), 0);
    if (!pxMsg)
    {
        return false;
    }

    Simp_MsgData_PlayPFX *pxData = (Simp_MsgData_PlayPFX *)pxMsg->GetData();
    pxData->m_uPFXEffectHash = uPFXHash;
    pxData->m_uMarkerHash = uMarkerHash;
    pxData->m_bAttach = true;
    Send(pxMsg, Guid);
    return true;
}

// Creates the projectile from the server's message and attaches its type's trail effects.
void Simp_ClientEntity_Projectile::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_Projectile *pxProjectile = new Simp_ClientEntity_Projectile;
    pxProjectile->HandleMessage(pxMsg);

    switch (pxProjectile->m_eType)
    {
    case SIMP_PROJECTILE_SELMATTY_PROJECTILE:
        pxProjectile->AttachEffect(0xcda9481f, 0x0001b142);    // "NEVQ_Selmatty_attack_projectile_E"; "pfx"
        break;
    case SIMP_PROJECTILE_SUMO_FIREBALL:
        pxProjectile->AttachEffect(0x32b6b96e, 0xbf8c943a);    // "BSH_Sumo_fireball_E", "marker"
        break;
    case SIMP_PROJECTILE_SUMO_ICEBALL:
        pxProjectile->AttachEffect(0x3932104c, 0xbf8c943a);    // "BSH_Sumo_Rainball_E", "marker"
        break;
    case SIMP_PROJECTILE_SUMO_RAINBOW:
        pxProjectile->AttachEffect(0x43ef5c29, 0xbf8c943a);    // "BSH_Sumo_rainbow_E", "marker"
        break;
    case SIMP_PROJECTILE_MARTIALARTS_FIREBALL:
        pxProjectile->AttachEffect(0x32b6b96e, 0);    // "BSH_Sumo_fireball_E"
        break;
    case SIMP_PROJECTILE_LARDLAD_LASER:
    case SIMP_PROJECTILE_SELMATTY_FIRE:
    {
        Asura_Message *pxPFXMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX, sizeof(Simp_MsgData_PlayPFX),
                                                               pxProjectile->GetClassification(), 0);
        if (!pxPFXMsg)
        {
            break;
        }
        Simp_MsgData_PlayPFX *pxData = (Simp_MsgData_PlayPFX *)pxPFXMsg->GetData();
        pxData->m_uPFXEffectHash = 0x77e18fcc;    // "Lardlad_laserfx_E"
        pxData->m_uMarkerHash = 0xbf8c943a;    // "marker"
        pxData->m_bAttach = true;
        pxProjectile->Send(pxPFXMsg, pxProjectile->Guid);

        pxPFXMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX, sizeof(Simp_MsgData_PlayPFX), pxProjectile->GetClassification(), 0);
        if (!pxPFXMsg)
        {
            break;
        }
        pxData = (Simp_MsgData_PlayPFX *)pxPFXMsg->GetData();
        pxData->m_uPFXEffectHash = 0xf6663305;    // "Laser_trail1_E"
        pxData->m_uMarkerHash = 0xbf8c943a;    // "marker"
        pxData->m_bAttach = true;
        pxProjectile->Send(pxPFXMsg, pxProjectile->Guid);
        break;
    }
    case SIMP_PROJECTILE_ALIENBOLT:
        pxProjectile->AttachEffect(0x0f929dc0, 0xbf8c943a);    // "Alien_laserfxCopy_E", "marker"
        break;
    case SIMP_PROJECTILE_LIGHTNING_BOLT:
        pxProjectile->AttachEffect(0x26d3cd96, 0x0001a7d2);    // "Gen_Lightningbolt_E"; "muz"
        break;
    }
}
