#ifndef SIMP_CORE_INITIALISE_VIEWS_H
#define SIMP_CORE_INITIALISE_VIEWS_H

// Declarations needed by the game core's initialisation.
#include "Asura_StringView.h"
#include "Simp_TransitionData.h"

#include "Asura_ClassifiedList.h"

#include "Simp_PlayerProfile.h"   // initialisation clears m_fLevelActualTime directly
typedef char CoreTransitionSize[sizeof(Simp_TransitionData) == 220 ? 1 : -1];
#include "Asura_Thread_System.h"
#include "Asura_Input.h"
#include "Simp_Rumble_System.h"
#include "Simp_ServerEntity_StartPoint.h"
#include "Simp_LoadAndSave.h"
#include "Simp_Material_Sound_System.h"
#include "Simp_ClientEntity_HandOfBuddha.h"
// Character headers whose console commands the core registers.
#include "Simp_Homer_Message.h"
#include "Simp_Bart_Message.h"
#include "Simp_Marge_Message.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_Homer_Homerball.h"
#include "Axon_Project_Sense_Vision.h"
#endif
