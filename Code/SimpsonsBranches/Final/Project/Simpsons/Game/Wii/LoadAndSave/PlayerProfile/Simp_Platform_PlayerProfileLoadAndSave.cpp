// Wii half of player-profile save/load. Every operation goes to the Wii save layer. Profile names, descriptions
// and dates aren't stored.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Platform_PlayerProfileLoadAndSave.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Each operation goes to the Wii save layer and stays in progress until the layer reports it finished.
void Simp_PlayerProfileLoadAndSave::Platform_Initialise()
{
    Simp_Wii_LoadAndSave::Initialise();
}

void Simp_PlayerProfileLoadAndSave::Platform_Shutdown()
{
    Simp_Wii_LoadAndSave::Shutdown();
}

void Simp_PlayerProfileLoadAndSave::Platform_BeginManualSave(const Asura_StaticSaveBlock &xSaveBlock)
{
    Simp_Wii_LoadAndSave::BeginManualSave(xSaveBlock);
    s_eResult = SIMP_LOADSAVE_IN_PROGRESS;
}

void Simp_PlayerProfileLoadAndSave::Platform_BeginStartup(Asura_StaticSaveBlock &xSaveBlock)
{
    Simp_Wii_LoadAndSave::BeginStartup(xSaveBlock);
    s_eResult = SIMP_LOADSAVE_IN_PROGRESS;
}

void Simp_PlayerProfileLoadAndSave::Platform_BeginAutosave(const Asura_StaticSaveBlock &xSaveBlock)
{
    Simp_Wii_LoadAndSave::BeginAutoSave(xSaveBlock);
    s_eResult = SIMP_LOADSAVE_IN_PROGRESS;
}

void Simp_PlayerProfileLoadAndSave::Platform_BeginLoad(Asura_StaticSaveBlock &xSaveBlock)
{
    Simp_Wii_LoadAndSave::BeginLoad(xSaveBlock);
    s_eResult = SIMP_LOADSAVE_IN_PROGRESS;
}

void Simp_PlayerProfileLoadAndSave::Platform_BeginDelete()
{
}

// The Wii layer reports when the operation has finished.
void Simp_PlayerProfileLoadAndSave::Platform_Update()
{
    if (s_eResult == SIMP_LOADSAVE_IN_PROGRESS) {
        if (Simp_Wii_LoadAndSave::Update())
            s_eResult = SIMP_LOADSAVE_INACTIVE;
    }
}

void Simp_PlayerProfileLoadAndSave::Platform_BeginGetDirectory(Asura_StaticSaveBlock &xSaveBlock)
{
}

// Profile text isn't stored on the Wii.
wchar_t *Simp_PlayerProfileLoadAndSave::Platform_GetProfileDateTimeText(unsigned int uProfile)
{
    return 0;
}

wchar_t *Simp_PlayerProfileLoadAndSave::Platform_GetProfileName(unsigned int uProfile)
{
    return 0;
}

wchar_t *Simp_PlayerProfileLoadAndSave::Platform_GetProfileDescription(unsigned int uProfile)
{
    return 0;
}

void Simp_PlayerProfileLoadAndSave::Platform_SetProfileDateTime(unsigned int uProfile, Asura_Time xTime)
{
}

void Simp_PlayerProfileLoadAndSave::Platform_SetProfileName(unsigned int uProfile, wchar_t *pwcName)
{
}

void Simp_PlayerProfileLoadAndSave::Platform_SetProfileDescription(unsigned int uProfile, wchar_t *pwcDescription)
{
}

// True if another profile already has this name.
bool Simp_PlayerProfileLoadAndSave::Platform_IsProfileNameDuplicate(const wchar_t *pwcName)
{
    return Simp_Wii_LoadAndSave::IsProfileNameDuplicate(pwcName);
}
