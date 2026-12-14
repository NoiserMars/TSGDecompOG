#ifndef SIMP_CORE_ENTITY_VIEWS_H
#define SIMP_CORE_ENTITY_VIEWS_H

// Entity declarations the game core needs: game camera, client/server player chains, control map,
// Simp_Player.
#include "Asura_Attractor_EntityViews.h"
#include "Simp_Player_ControlData.h"
#include "Asura_Entity_Player.h"
#include "Asura_ControlMap.h"

class Simp_ClientEntity_Player;
class Simp_Player_ControlData;
class Simp_CameraMode;
class Asura_Message;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;
class Asura_Animation;
class Asura_AnimationController_Animation;
class Asura_Euler_3;
#include "Simp_GameCamera.h"
#include "Simp_PlayerEntityViews.h"

#include "Simp_ServerEntity_Player.h"

// Layout checks
typedef char CoreControlMapControllerOffset[(unsigned long)&((Asura_ControlMap *)0)->m_uControllerIndex == 0 ? 1 : -1];
typedef char CoreControlMapActiveOffset[(unsigned long)&((Asura_ControlMap *)0)->m_bActive == 4 ? 1 : -1];
typedef char CoreControlMapCountOffset[(unsigned long)&((Asura_ControlMap *)0)->m_uNumberOfMappings == 8 ? 1 : -1];
typedef char CoreControlMapScalesOffset[(unsigned long)&((Asura_ControlMap *)0)->m_pfScales == 16 ? 1 : -1];
typedef char CoreControlMapValuesOffset[(unsigned long)&((Asura_ControlMap *)0)->m_pfValues == 20 ? 1 : -1];
typedef char CoreControlMapHUDValuesOffset[(unsigned long)&((Asura_ControlMap *)0)->m_pfHUDValues == 24 ? 1 : -1];
typedef char CoreControlMapSize[sizeof(Asura_ControlMap) == 28 ? 1 : -1];
typedef char CoreControlDataSize[sizeof(Simp_Player_ControlData) == 60 ? 1 : -1];
#include "Simp_Player.h"

#endif
