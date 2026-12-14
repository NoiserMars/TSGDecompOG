// Engine core: the fixed start-up, shutdown and reset sequences for every engine system.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Core.h"
#include "Asura_CommandConsole.h"
#include "Asura_Timers.h"
#include "Asura_FileAccess.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_LocalisedText.h"
#include "Asura_Render.h"
#include "Asura_Camera.h"
#include "Asura_Random.h"
#include "Asura_ControlManager.h"
#include "Asura_Input.h"
#include "Asura_Environment_System.h"
#include "Asura_Module_System.h"
#include "Asura_Material.h"
#include "Asura_Texture_Management.h"
#include "Asura_TiledTextureManagement.h"
#include "Asura_Font_System.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_TextureAnimation.h"
#include "Asura_Animation_System.h"
#include "Asura_GI_Solution.h"
#include "Asura_Lighting_System.h"
#include "Asura_Dynamics_System.h"
#include "Asura_Debugging.h"
#include "Asura_Sound_System.h"
#include "Asura_AI_Navigation_System.h"
#include "Asura_Blueprint_System.h"
#include "Axon_System.h"
#include "Asura_SpecialFX_System.h"
#include "Asura_StaticCorona_System.h"
#include "Asura_ClassifiedList_System.h"
#include "Asura_Entity_System.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Shape_System.h"
#include "Asura_Fragment_System.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_ModuleReverb_System.h"
#include "Asura_Physics_System.h"
#include "Asura_Teleport_System.h"
#include "Asura_Skybox.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Core::EarlyInitialise()
{
    Asura_CommandConsole::EarlyInitialise();
    Asura_Timers::Initialise();
    Asura_FileAccess::Initialise();
    Asura_HashedLocalisedText::Initialise();
    Asura_Core::PlatformInitialise();
    Asura_Core::PlatformProject_EarlyInitialise();
    Asura_Render::Initialise();
    Asura_Camera::SetToDefaults();
    Asura_Random::Initialise();
    Asura_ControlManager::Initialise();
    Asura_Input::Initialise();
    Asura_Environment_System::Initialise();
    Asura_Module_System::Initialise();
    Asura_Material_System::Initialise();
    Asura_Texture_Management::Initialise();
    Asura_TiledTextureManagement::Initialise();
    Asura_Font_System::Initialise();
}

void Asura_Core::LateInitialise()
{
    Asura_Core::PlatformProject_LateInitialise();
    Asura_CommandConsole::LateInitialise();
    Asura_GUIMenu_System::Initialise();
    Asura_TextureAnimation_System::Initialise();
    Asura_Animation_System::Initialise();
    Asura_GI_Solution::Initialise();
    Asura_Lighting_System::Initialise();
    Asura_Dynamics_System::Initialise();
    Asura_Debugging::Initialise();
    Asura_Sound_System::Initialise();
    Asura_AI_Navigation_System::Initialise();
    Asura_Blueprint_System::Initialise();
    Axon_System::Initialise();
    Asura_SpecialFX_System::Initialise();
    Asura_StaticCorona_System::Initialise();
    Asura_ClassifiedList_System::Initialise();
    Asura_Entity_System::Initialise();
    Asura_StaticMessage_System::Initialise();
    Asura_Cutscene_System::Initialise();
    Asura_Shape_System::Initialise();
    Asura_Fragment_System::Initialise();
    Asura_Attractor_System::Initialise();
    Asura_ShapeSound_System::Initialise();
    Asura_ModuleReverb_System::Initialise();
    Asura_Physics_System::Initialise();
    Asura_Teleport_System::Initialise();
}

void Asura_Core::Shutdown()
{
    Asura_Render::EarlyShutdown();
    Asura_Teleport_System::Shutdown();
    Asura_ControlManager::Shutdown();
    Asura_GUIMenu_System::Shutdown();
    Asura_ModuleReverb_System::Shutdown();
    Asura_ShapeSound_System::Shutdown();
    Asura_HashedLocalisedText::Shutdown();
    Asura_Fragment_System::Shutdown();
    Asura_Shape_System::Shutdown();
    Asura_Timers::Shutdown();
    Asura_Cutscene_System::Shutdown();
    Asura_StaticCorona_System::Shutdown();
    Asura_Entity_System::Shutdown();
    Asura_ClassifiedList_System::Shutdown();
    Asura_SpecialFX_System::Shutdown();
    Axon_System::Shutdown();
    Asura_Blueprint_System::Shutdown();
    Asura_AI_Navigation_System::Shutdown();
    Asura_StaticMessage_System::Shutdown();
    Asura_Dynamics_System::Shutdown();
    Asura_GI_Solution::Shutdown();
    Asura_Lighting_System::Shutdown();
    Asura_Sound_System::Shutdown();
    Asura_Animation_System::Shutdown();
    Asura_TextureAnimation_System::Shutdown();
    Asura_TiledTextureManagement::Shutdown();
    Asura_CommandConsole::Shutdown();
    Asura_Texture_Management::Shutdown();
    Asura_Material_System::Shutdown();
    Asura_Input::Shutdown();
    Asura_Environment_System::Shutdown();
    Asura_Module_System::Shutdown();
    Asura_Font_System::Shutdown();
    Asura_LocalisedText::Shutdown();
    Asura_FileAccess::Shutdown();
    Asura_Attractor_System::Shutdown();
    Asura_Render::LateShutdown();
    Asura_Core::PlatformShutdown();
    Asura_Physics_System::Shutdown();
}

void Asura_Core::Reset()
{
    Asura_Render::Reset();
    Asura_CommandConsole::Reset();
    Asura_Core::PlatformReset();
    Asura_Entity_System::Reset();
    Asura_Dynamics_System::Reset();
    Asura_AI_Navigation_System::Reset();
    Asura_StaticMessage_System::Reset();
    Asura_Environment_System::Reset();
    Asura_Cutscene_System::Reset();
    Asura_Skybox::ClearSkyboxObjectList();
    Asura_Animation_System::Reset();
    Asura_Module_System::Reset();
    Asura_StaticCorona_System::Reset();
    Asura_TextureAnimation_System::Reset();
    Asura_TiledTextureManagement::Reset();
    Asura_Texture_Management::Reset();
    Asura_Material_System::Reset();
    Asura_Timers::Reset();
    Asura_SpecialFX_System::Reset();
    Asura_Sound_System::Reset();
    Asura_GI_Solution::Reset();
    Asura_Lighting_System::Reset();
    Asura_Shape_System::Reset();
    Asura_Fragment_System::Reset();
    Asura_Attractor_System::Reset();
    Axon_System::Reset();
    Asura_ShapeSound_System::Reset();
    Asura_ModuleReverb_System::Reset();
    Asura_Physics_System::Reset();
    Asura_ControlManager::Reset();
    Asura_GUIMenu_System::Reset();
    Asura_Teleport_System::Reset();
}
