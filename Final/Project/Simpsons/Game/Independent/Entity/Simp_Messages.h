#ifndef SIMP_MESSAGES_H
#define SIMP_MESSAGES_H

// Project message IDs, starting at the engine's ASURA_MSG_PROJECT_SPECIFIC. Each comment says what the message
// carries or what its handlers do. IDs with no name here stay as numbers where they're used.
enum SIMP_MSGID {
    // carries Axon_Msg_Create_Movement_Behaviour
    SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR = 0x8001,
    // Simp_Server: Simp_Game_Core::RequestWin
    SIMP_MSGID_REQUEST_WIN = 0x8003,
    // Simp_Server: Simp_Game_Core::RequestFail (or a checkpoint load)
    SIMP_MSGID_REQUEST_FAIL = 0x8004,
    // carries Simp_Msg_UsableSimpsonNeeded
    SIMP_MSGID_USABLE_SIMPSON_NEEDED = 0x8005,
    // carries Simp_Msg_SwitchAllegiance
    SIMP_MSGID_SWITCH_ALLEGIANCE = 0x8006,
    // carries Simp_MsgData_CheckpointSave
    SIMP_MSGID_CHECKPOINT_SAVE = 0x8007,
    // hand of Buddha: takes Lisa's guid and starts when inactive
    SIMP_MSGID_ACTIVATE_HANDOFBUDDHA = 0x8008,
    // carries Simp_Msg_ChangeNumMaxSpawnees
    SIMP_MSGID_CHANGE_NUM_MAX_SPAWNEES = 0x8009,
    // carries Simp_Msg_ChangeSpawnTimers
    SIMP_MSGID_CHANGE_SPAWN_TIMERS = 0x800a,
    // hand of Buddha: m_bObjectDropEnabled from the payload
    SIMP_MSGID_SET_OBJECT_DROP_ENABLED = 0x800b,
    // Axon_Project_Brain: m_uCurrentGuardZone from the carries (spawners pass it on)
    SIMP_MSGID_SET_GUARD_ZONE = 0x800c,
    // carries Simp_MsgData_HomerballControls
    SIMP_MSGID_HOMERBALL_CONTROLS = 0x800d,
    // carries Axon_Msg_Set_Moveable
    SIMP_MSGID_SET_MOVEABLE = 0x800e,
    // Simp_Server: every Homer to full Helium Homer
    SIMP_MSGID_HOMER_FULL_HELIUM = 0x800f,
    // physical object: SetBlockWaypointLinksFlag(true), BlockLinks
    SIMP_MSGID_BLOCK_WAYPOINT_LINKS = 0x8010,
    // physical object: SetBlockWaypointLinksFlag(false), BlockLinks(false)
    SIMP_MSGID_UNBLOCK_WAYPOINT_LINKS = 0x8011,
    // actor / destructible object: m_bIsTargetable from the payload
    SIMP_MSGID_SET_TARGETABLE = 0x8012,
    // carries Simp_MsgData_SeeSaw_OrientScale
    SIMP_MSGID_SEESAW_ORIENTSCALE = 0x8013,
    // carries Asura_Message_PhysicalObject_LinkToParent
    SIMP_MSGID_LINK_TO_PARENT = 0x8014,
    // carries Simp_MsgData_PlayerUpgrades
    SIMP_MSGID_PLAYER_UPGRADES = 0x8015,
    // physical object: UnlinkFromParent
    SIMP_MSGID_UNLINK_FROM_PARENT = 0x8016,
    // Marge: Maggie deploying (client), Maggie start guid (server)
    SIMP_MSGID_DEPLOY_MAGGIE = 0x8017,
    // client Marge: FetchMaggie
    SIMP_MSGID_FETCH_MAGGIE = 0x8018,
    // Simp_Server: the profile records the cliche
    SIMP_MSGID_CLICHE_COLLECTED = 0x8019,
    // carries Simp_Msg_SetSelectedTarget
    SIMP_MSGID_SET_SELECTED_TARGET = 0x801a,
    // objective: state COMPLETE
    SIMP_MSGID_OBJECTIVE_COMPLETE = 0x801b,
    // objective: state FAILED
    SIMP_MSGID_OBJECTIVE_FAILED = 0x801c,
    // Simp_Server: the destructible object recalls its mob members
    SIMP_MSGID_RECALL_MOB_MEMBERS = 0x801d,
    // sent by a destructible object that revives on death; actors respawn, physical objects restore health
    SIMP_MSGID_REVIVE = 0x801e,
    // carries Simp_MsgData_AddHelium
    SIMP_MSGID_ADD_HELIUM = 0x801f,
    // carries Axon_Msg_Create_Behaviour_WithGuid; the brain creates the behaviour
    SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID = 0x8020,
    // actor: m_bIsInvulnerable from the payload
    SIMP_MSGID_SET_INVULNERABLE = 0x8021,
    // carries Simp_MsgData_PlayPFX
    SIMP_MSGID_PLAY_PFX = 0x8022,
    // carries Simp_MsgData_PlayDialogueEvent (AvP: AVP_MSGID_PLAY_DIALOGUE_EVENT)
    SIMP_MSGID_PLAY_DIALOGUE_EVENT = 0x8023,
    // carries Simp_Msg_ApplyDamage
    SIMP_MSGID_APPLY_DAMAGE = 0x8024,
    // carries Simp_MsgData_StartCameraShake
    SIMP_MSGID_START_CAMERA_SHAKE = 0x8025,
    // Simp_Server: Simp_Score_System::AddScoreToActivePlayer
    SIMP_MSGID_ADD_SCORE_TO_ACTIVE_PLAYER = 0x8026,
    // carries Simp_Msg_Add_Score
    SIMP_MSGID_ADD_SCORE = 0x8027,
    // client player: SetInDDRMode(true)
    SIMP_MSGID_START_DDR_MODE = 0x8028,
    // the senses add every player as knowledge; spawners pass it to their live actors
    SIMP_MSGID_ALERT_TO_PLAYERS = 0x8029,
    // Bart: damage from the payload; the client shows the flak hit
    SIMP_MSGID_FLAK_HIT = 0x802a,
    // carries Simp_MsgData_SetupHUDTrigger
    SIMP_MSGID_SETUP_HUD_TRIGGER = 0x802b,
    // Simp_Server: the profile completes the level
    SIMP_MSGID_COMPLETE_LEVEL = 0x802c,
    // Simp_Server: the profile completes the tutorial
    SIMP_MSGID_COMPLETE_TUTORIAL = 0x802d,
    // Axon_Project_Brain: m_bIgnoreAttractors from Axon_Msg_Set_Brain_Flag
    SIMP_MSGID_SET_IGNORE_ATTRACTORS = 0x802e,
    // carries Simp_MsgData_DisplayTutorialText
    SIMP_MSGID_DISPLAY_TUTORIAL_TEXT = 0x802f,
    // Simp_Server: OpenTrophyRoomMenu(MENU_CHARACTER_2)
    SIMP_MSGID_OPEN_TROPHY_ROOM_CHARACTER_2 = 0x8030,
    // carries Simp_MsgData_RegisterHousesWithHUD
    SIMP_MSGID_REGISTER_HOUSES_WITH_HUD = 0x8031,
    // carries Simp_Msg_HomerDrain
    SIMP_MSGID_HOMER_DRAIN = 0x8032,
    // Simp_Server: every Marge recruits the carries NPC
    SIMP_MSGID_FORCE_MOB_RECRUIT = 0x8033,
    // Simp_Server: OpenTrophyRoomMenu(MENU_CHARACTER_0)
    SIMP_MSGID_OPEN_TROPHY_ROOM_CHARACTER_0 = 0x8034,
    // Simp_Server: OpenTrophyRoomMenu(MENU_CHARACTER_1)
    SIMP_MSGID_OPEN_TROPHY_ROOM_CHARACTER_1 = 0x8035,
    // Simp_Server: OpenTrophyRoomMenu(MENU_CHARACTER_3)
    SIMP_MSGID_OPEN_TROPHY_ROOM_CHARACTER_3 = 0x8036,
    // Simp_Server: SetLevelTimer(0)
    SIMP_MSGID_RESET_LEVEL_TIMER = 0x8037,
    // Simp_Server: the profile stores the level timer
    SIMP_MSGID_STORE_LEVEL_TIME = 0x8038,
    // hand of Buddha: m_bObjectPickupEnabled from the carries (Simp_Server ignores it)
    SIMP_MSGID_SET_OBJECT_PICKUP_ENABLED = 0x8039,
    // Simp_Server: Simp_Menus::EnableMoHFlagMap
    SIMP_MSGID_ENABLE_MOH_FLAG_MAP = 0x803a,
    // Axon_Project_Brain: m_bFollowMovementEnabled from Axon_Msg_Set_Brain_Flag
    SIMP_MSGID_SET_FOLLOW_MOVEMENT_ENABLED = 0x803b,
    // gamescene behaviour: m_uLookAtGuid from the payload
    SIMP_MSGID_SET_LOOK_AT = 0x803c,
    // carries Simp_Msg_Move_Start and its derived starts
    SIMP_MSGID_MOVE_START = 0x8040,
    // carries Simp_Msg_Move
    SIMP_MSGID_MOVE = 0x8041,
    // carries Simp_Msg_PlayerOwnership
    SIMP_MSGID_PLAYER_OWNERSHIP = 0x8042,
    // carries Axon_Msg_Create_GetToNewGP
    SIMP_MSGID_CREATE_GETTONEWGP = 0x8043,
    // carries Axon_Msg_Create_Investigate_Behaviour
    SIMP_MSGID_CREATE_INVESTIGATE_BEHAVIOUR = 0x8044,
    // carries Axon_Msg_Dodge
    SIMP_MSGID_DODGE = 0x8046,
    // carries Axon_Msg_Create_Behaviour_WithGuid: the player sends its mob members the actor to follow
    SIMP_MSGID_FOLLOW_ACTOR = 0x8047,
    // carries Simp_Msg_RegisterSound
    SIMP_MSGID_REGISTER_SOUND = 0x8048,
    // carries Axon_Msg_Cutscene
    SIMP_MSGID_CUTSCENE = 0x8049,
    // get-to-position behaviour: RefreshRoute
    SIMP_MSGID_REFRESH_ROUTE = 0x804a,
    // carries Axon_Msg_Inform_Allies_About_Target
    SIMP_MSGID_INFORM_ALLIES_ABOUT_TARGET = 0x804b,
    // the client actor sends its animation event flags (0x20 fires an NPC's ranged attack)
    SIMP_MSGID_ANIM_EVENT = 0x804c,
    // client Chocolate Bunny: the shatter animation
    SIMP_MSGID_BUNNY_SHATTER = 0x804d,
    // carries Simp_Msg_Damage
    SIMP_MSGID_DAMAGE = 0x804f,
    // carries Simp_Msg_Impulse
    SIMP_MSGID_IMPULSE = 0x8050,
    // carries Simp_ClientEntity_*_CommandMessage
    SIMP_MSGID_PLAYER_COMMAND = 0x8051,
    // carries Simp_Msg_FireProjectile
    SIMP_MSGID_FIRE_PROJECTILE = 0x8052,
    // carries Simp_HandOfBuddha_ClientToServer_Message
    SIMP_MSGID_HANDOFBUDDHA_CLIENT_TO_SERVER = 0x8053,
    // carries Simp_Msg_HomerGummiHit
    SIMP_MSGID_HOMER_GUMMI_HIT = 0x8055,
    // carries SIMP_INTERACTION (an interaction trigger's interaction)
    SIMP_MSGID_INTERACTION = 0x8056,
    // server Marge: IssueMobRecruit; an NPC joins the mob
    SIMP_MSGID_MOB_RECRUIT = 0x8058,
    // server Marge: IssueMobOrder at the carries target
    SIMP_MSGID_MOB_ORDER = 0x8059,
    // server actor respawn message; the client actor rejoins the updateable list
    SIMP_MSGID_RESPAWN = 0x805a,
    // client player: the game camera detaches
    SIMP_MSGID_DETACH_CAMERA = 0x805b,
    // carries (powerup type, index): the profile records the collectible
    SIMP_MSGID_COLLECTIBLE_COLLECTED = 0x805c,
    // carries Simp_MsgData_PlaySoundEvent
    SIMP_MSGID_PLAY_SOUND_EVENT = 0x805d,
    // NPC: SetPhysicsObjectType from the payload
    SIMP_MSGID_SET_PHYSICS_OBJECT_TYPE = 0x805e,
    // carries Simp_Msg_Dazed
    SIMP_MSGID_DAZED = 0x805f,
    // carries Simp_Message_Actor_BeginMeleeAttack
    SIMP_MSGID_BEGIN_MELEE_ATTACK = 0x8060,
    // actor: frees the stored melee data of BEGIN_MELEE_ATTACK
    SIMP_MSGID_END_MELEE_ATTACK = 0x8061,
    // NPC: m_eWeaponType from the payload
    SIMP_MSGID_SET_WEAPON_TYPE = 0x8062,
    // NPC: the brain stands still
    SIMP_MSGID_STAND_STILL = 0x8063,
    // carries Simp_MsgData_PlayPFXWithID
    SIMP_MSGID_PLAY_PFX_WITH_ID = 0x8064
};

#endif
