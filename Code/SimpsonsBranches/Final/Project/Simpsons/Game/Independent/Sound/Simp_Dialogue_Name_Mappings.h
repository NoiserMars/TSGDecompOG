#ifndef SIMP_DIALOGUE_NAME_MAPPINGS_H
#define SIMP_DIALOGUE_NAME_MAPPINGS_H
// Declarations Simp_Dialogue_Name_Mappings.cpp needs: dialogue manager, dialogue system, client player chain,
// string and hash helpers.

extern "C" char *strrchr(const char *, int);
extern "C" int strcmp(const char *, const char *);

#include "Simp_Dialogue_Manager.h"
#include "Asura_TemplateHashTree.h"
typedef char DialogueActionCount[SIMP_DIALOGUE_NUMACTIONNAMES == 85 ? 1 : -1];

#include "Asura_Dialogue.h"
#include "Asura_Dialogue_System.h"
#include "Asura_StringUtil.h"
#include "Simp_Settings.h"
extern const char *DefaultFileToLoad;
#include "Asura_String.h"   // Asura_PrintfToBfr
#include "Asura_Hash.h"     // Asura_GetHashID

#include "Asura_HashedList.h"
#include "Simp_PlayerEntityViews.h"

// The SDK's paired-single vector helpers (PSVECSubtract, PSVECSquareMag).
#include "RVL_Mtx.h"

#endif
