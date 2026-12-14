#ifndef SIMP_CORE_COMBINED_UPDATE_VIEWS_H
#define SIMP_CORE_COMBINED_UPDATE_VIEWS_H

// Declarations the game core's update needs, after the shared core ones.
inline float Asura_Maths::Min(float a, float b) { return a < b ? a : b; }
inline float Asura_Maths::Max(float a, float b) { return a > b ? a : b; }

#include "Simp_CameraMode.h"
#include "Simp_Lisa_Message.h"
// NOTE: the camera volume data's copy ctor is defined after the update in Simp_Game_Core.cpp.
#include "Simp_ClientEntity_CameraVolume.h"
#include "Asura_Sound_Event_System.h"
#include "Simp_Player_HUD.h"
#include "Asura_ControlManager.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Dialogue_System.h"
#include "Asura_Physics_System.h"
#include "Simp_PlayerProfileLoadAndSave.h"
#include "Simp_DebugInfo_System.h"

// Layout checks
typedef char CombinedControlDataSize[sizeof(Simp_Player_ControlData) == 60 ? 1 : -1];
typedef char CombinedHashIterationSize[sizeof(Asura_Hashed_List_It<Simp_Player>) == 12 ? 1 : -1];
typedef char CombinedConstIterationSize[sizeof(Asura_Hashed_List_ConstIt<Simp_Player>) == 12 ? 1 : -1];
typedef char CombinedClassifiedIterationSize[sizeof(Asura_Classified_List_It<Asura_Entity_Renderable>) == 12 ? 1 : -1];
#endif
