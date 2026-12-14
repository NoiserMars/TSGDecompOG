// Chunk loader. Opens an Asura chunk file, passes each chunk to the loader its ID names, and updates the loading bar
// from the file position.
#include "Asura_MemoryManagement_System.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_Chunk_Loaders.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_FileAccess.h"
#include "Asura_Render.h"
#include "Asura_ProgressBar.h"
#include "Asura_Chunk_EnvironmentLBAABBTree.h"
#include "Asura_Chunk_Env.h"
#include "Asura_Chunk_Texture.h"
#include "Asura_Chunk_Material.h"
#include "Asura_Chunk_TextureAnimation.h"
#include "Asura_Chunk_StartPosition.h"
#include "Asura_Chunk_Hierarchy.h"
#include "Asura_Chunk_ShapeData.h"
#include "Asura_Chunk_PhysicsEnvironment.h"
#include "Asura_Chunk_TiledTexture.h"
#include "Asura_Chunk_Shape.h"
#include "Asura_Chunk_Fragment.h"
#include "Asura_Chunk_GI_Solution.h"
#include "Asura_Chunk_Lights.h"
#include "Asura_Chunk_Corona.h"
#include "Asura_Chunk_Phonons.h"
#include "Asura_Chunk_SoundEvent.h"
#include "Asura_Chunk_Dialogue.h"
#include "Asura_Chunk_StreamingBackgroundSound.h"
#include "Asura_Chunk_MetaMusic.h"
#include "Asura_Chunk_ModuleReverb.h"
#include "Asura_Chunk_Skybox.h"
#include "Asura_Chunk_Navigation.h"
#include "Asura_Chunk_ResourceFile.h"
#include "Asura_Chunk_ResourceFileList.h"
#include "Asura_Chunk_Cutscene.h"
#include "Asura_Chunk_ModuleLinking.h"
#include "Asura_Chunk_Entity.h"
#include "Asura_Chunk_StaticMessages.h"
#include "Asura_Chunk_AnimationTable.h"
#include "Asura_Chunk_Font.h"
#include "Asura_Chunk_LocalText.h"
#include "Asura_Chunk_HashedLocalisedText.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Chunk_WeatherSystem.h"
#include "Asura_Chunk_Fog.h"
#include "Asura_Chunk_ShapeSound.h"
#include "Asura_Chunk_FileInfo.h"
#include "Asura_Chunk_RenderSettings.h"
#include "Asura_Chunk_PFX.h"
#include "Asura_Chunk_FMVSubtitles.h"
#include "Asura_Chunk_Blueprints.h"
#include "Axon_Chunk_AnimTemplates.h"
#include "Asura_Chunk_GUIMenu.h"
#include "Asura_Chunk_RagdollDescription.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Project's parser for chunk types the engine doesn't know.
static bool (*ProjectSpecificChunkParser)(Asura_Chunk_Header *, Asura_Chunk_File_Stream &);

Asura_ProgressDisplay *Asura_ChunkLoading_System::s_pxProgressDisplay;
float Asura_ChunkLoading_System::s_fLoadingBarInitialValue;
float Asura_ChunkLoading_System::s_fLoadingBarEndValue;
void (*Asura_ChunkLoading_System::s_pfnRender)();
float Asura_ChunkLoading_System::s_fUncompressedFileSize;
int Asura_ChunkLoading_System::s_iRecursionLevel = -1;
ASURA_CHUNKID Asura_ChunkLoading_System::s_eCurrentChunkID;

// Loader functions call each other out of line.
#pragma auto_inline off

void SetProjectSpecificChunkParser(bool (*pfnParser)(Asura_Chunk_Header *, Asura_Chunk_File_Stream &))
{
    ProjectSpecificChunkParser = pfnParser;
}

bool LoadAsuraFile(const char *pcFileName)
{
    return Asura_ChunkLoading_System::LoadAsuraFile(pcFileName, 0);
}

// Loads one file. Nested loads (a chunk that loads another file) keep the outermost load's loading bar range.
bool Asura_ChunkLoading_System::LoadAsuraFile(const char *szName, unsigned char *pucChecksumOutput)
{
    s_iRecursionLevel++;
    if (s_pxProgressDisplay && s_iRecursionLevel == 0)
        s_fLoadingBarInitialValue = s_pxProgressDisplay->GetProgress();

    int iHandle = Asura_FileAccess::Open(szName, pucChecksumOutput != 0);
    if (iHandle == -1) {
        s_iRecursionLevel--;
        return false;
    }

    bool bOkay = LoadAsuraFileMain(iHandle);

    Asura_FileAccess::Close(iHandle, pucChecksumOutput);
    s_iRecursionLevel--;
    return bOkay;
}

// Reads and processes the next chunk. If its header wasn't read (unknown chunk, or the next-guid chunk), the plain
// header is read here so ReadChunk_End can skip it.
bool Asura_ChunkLoading_System::ProcessChunk(Asura_Chunk_File_Stream &xStream)
{
    char xChunkBuffer[512];
    char *pcChunkBuffer = xChunkBuffer;
    int iFileHandle = xStream.GetFileHandle();

    if (xStream.ReadChunk_GetNextID(pcChunkBuffer)) {
        Asura_Chunk_Header *pxChunkHeader = (Asura_Chunk_Header *)pcChunkBuffer;

        s_eCurrentChunkID = (ASURA_CHUNKID)pxChunkHeader->ID;

        bool bChunkReadCompletely = false;
        bool bReadInChunkHeader = true;

        switch (pxChunkHeader->ID) {
        case ASURA_CHUNK_ENTITY_NEXTGUID:
            bReadInChunkHeader = false;
            break;
        case ASURA_CHUNK_ENVIRONMENT_LBAABBTREES:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_EnvironmentLBAABBTrees));
            bChunkReadCompletely = ((Asura_Chunk_EnvironmentLBAABBTrees *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_ENVIRONMENT_MODULELIST:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Environment_ModuleList));
            bChunkReadCompletely = ((Asura_Chunk_Environment_ModuleList *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_TEXTURENAMES:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_TextureNames));
            bChunkReadCompletely = ((Asura_Chunk_TextureNames *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_TEXTUREFLAGS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_TextureFlags));
            bChunkReadCompletely = ((Asura_Chunk_TextureFlags *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_MATERIAL:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Material));
            bChunkReadCompletely = ((Asura_Chunk_Material *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_MATERIALNAMES:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_MaterialNames));
            bChunkReadCompletely = ((Asura_Chunk_MaterialNames *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_TEXTUREANIMATION:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_TextureAnimation));
            bChunkReadCompletely = ((Asura_Chunk_TextureAnimation *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_STARTPOSITION:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_StartPosition));
            bChunkReadCompletely = ((Asura_Chunk_StartPosition *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_HIERARCHY_SKIN:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Hierarchy_Skin));
            bChunkReadCompletely = ((Asura_Chunk_Hierarchy_Skin *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_HIERARCHY_SKINLOD:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Hierarchy_SkinLOD));
            bChunkReadCompletely = ((Asura_Chunk_Hierarchy_SkinLOD *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_HIERARCHY_MARKERPOINTS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Hierarchy_MarkerPoints));
            bChunkReadCompletely = ((Asura_Chunk_Hierarchy_MarkerPoints *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_HIERARCHY_ANIM:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Hierarchy_Anim));
            bChunkReadCompletely = ((Asura_Chunk_Hierarchy_Anim *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SHAPEDATA:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_ShapeData));
            bChunkReadCompletely = ((Asura_Chunk_ShapeData *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_PHYSICSENVIRONMENT:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_PhysicsEnvironment));
            bChunkReadCompletely = ((Asura_Chunk_PhysicsEnvironment *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_TILEDTEXTURE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_TiledTexture));
            bChunkReadCompletely = ((Asura_Chunk_TiledTexture *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SHAPE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Shape));
            bChunkReadCompletely = ((Asura_Chunk_Shape *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_FRAGMENT:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Fragment));
            bChunkReadCompletely = ((Asura_Chunk_Fragment *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_HIERARCHY_COMPRESSEDANIM:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Hierarchy_CompressedAnim));
            bChunkReadCompletely = ((Asura_Chunk_Hierarchy_CompressedAnim *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_GI_SOLUTION:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_GI_Solution));
            bChunkReadCompletely = ((Asura_Chunk_GI_Solution *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_LIGHTS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Lights));
            bChunkReadCompletely = ((Asura_Chunk_Lights *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_CORONA:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Corona));
            bChunkReadCompletely = ((Asura_Chunk_Corona *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_HIERARCHY_SECTIONBBS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Hierarchy_SectionBBs));
            bChunkReadCompletely = ((Asura_Chunk_Hierarchy_SectionBBs *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_PHONONS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Phonons));
            bChunkReadCompletely = ((Asura_Chunk_Phonons *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SOUNDEVENT_SAMPLE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_SoundEvent_Sample));
            bChunkReadCompletely = ((Asura_Chunk_SoundEvent_Sample *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SOUNDEVENT_EVENT:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_SoundEvent_Event));
            bChunkReadCompletely = ((Asura_Chunk_SoundEvent_Event *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SOUNDEVENT_MAPPING:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_SoundEvent_Mapping));
            bChunkReadCompletely = ((Asura_Chunk_SoundEvent_Mapping *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SOUNDEVENT_PHONON:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_SoundEvent_Phonon));
            bChunkReadCompletely = ((Asura_Chunk_SoundEvent_Phonon *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SOUNDEVENT_MIXER:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_SoundEvent_Mixer));
            bChunkReadCompletely = ((Asura_Chunk_SoundEvent_Mixer *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SOUNDEVENT_GLOBALSETTINGS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_SoundEvent_GlobalSettings));
            bChunkReadCompletely = ((Asura_Chunk_SoundEvent_GlobalSettings *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_DIALOGUE_EVENT:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Dialogue_Event));
            bChunkReadCompletely = ((Asura_Chunk_Dialogue_Event *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_DIALOGUE_LINE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Dialogue_Line));
            bChunkReadCompletely = ((Asura_Chunk_Dialogue_Line *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_DIALOGUE_LINE_TEMPLATE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Dialogue_Line_Template));
            bChunkReadCompletely = ((Asura_Chunk_Dialogue_Line_Template *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_STREAMINGBACKGROUNDSOUND:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_StreamingBackgroundSound));
            bChunkReadCompletely = ((Asura_Chunk_StreamingBackgroundSound *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_METAMUSIC:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_MetaMusic));
            bChunkReadCompletely = ((Asura_Chunk_MetaMusic *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_MODULEREVERB:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_ModuleReverb));
            bChunkReadCompletely = ((Asura_Chunk_ModuleReverb *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_LIGHTVISIBILITIES:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_LightVisibilities));
            bChunkReadCompletely = ((Asura_Chunk_LightVisibilities *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_HIERARCHY_SOUNDS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Hierarchy_Sounds));
            bChunkReadCompletely = ((Asura_Chunk_Hierarchy_Sounds *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SKYBOX:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_SkyBox));
            bChunkReadCompletely = ((Asura_Chunk_SkyBox *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_NAVIGATION:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Navigation));
            bChunkReadCompletely = ((Asura_Chunk_Navigation *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_RESOURCEFILE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_ResourceFile));
            bChunkReadCompletely = ((Asura_Chunk_ResourceFile *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_RESOURCEFILELIST:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_ResourceFileList));
            bChunkReadCompletely = ((Asura_Chunk_ResourceFileList *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_CUTSCENE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Cutscene));
            bChunkReadCompletely = ((Asura_Chunk_Cutscene *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_CUTSCENEACTOR:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Actor));
            bChunkReadCompletely = ((Asura_Chunk_Actor *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_CUTSCENETRACK:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_CutsceneTrack));
            bChunkReadCompletely = ((Asura_Chunk_CutsceneTrack *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_CUTSCENEEVENT:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_CutsceneEvent));
            bChunkReadCompletely = ((Asura_Chunk_CutsceneEvent *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_CUTSCENEATTACHMENT:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_CutsceneAttachment));
            bChunkReadCompletely = ((Asura_Chunk_CutsceneAttachment *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_MODULELINKING:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_ModuleLinking));
            bChunkReadCompletely = ((Asura_Chunk_ModuleLinking *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_ENTITY:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Entity));
            bChunkReadCompletely = ((Asura_Chunk_Entity *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_ENTITY_TOOLSDATA:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Entity_ToolsData));
            bChunkReadCompletely = ((Asura_Chunk_Entity_ToolsData *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_STATICMESSAGES:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_StaticMessages));
            bChunkReadCompletely = ((Asura_Chunk_StaticMessages *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_ANIMATIONTABLE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_AnimationTable));
            bChunkReadCompletely = ((Asura_Chunk_AnimationTable *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_EXPORTEDANIMATIONTABLE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_ExportedAnimationTable));
            bChunkReadCompletely = ((Asura_Chunk_ExportedAnimationTable *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_FONT:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Font));
            bChunkReadCompletely = ((Asura_Chunk_Font *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_FONT_KERNING:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Font_Kerning));
            bChunkReadCompletely = ((Asura_Chunk_Font_Kerning *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_LOCALTEXT:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_LocalText));
            bChunkReadCompletely = ((Asura_Chunk_LocalText *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_HASHEDLOCALISEDTEXT:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_HashedLocalisedText));
            bChunkReadCompletely = ((Asura_Chunk_HashedLocalisedText *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_LOCALTEXT_PAGE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_LocalText_Page));
            bChunkReadCompletely = ((Asura_Chunk_LocalText_Page *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_ATTRACTORS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Attractors));
            bChunkReadCompletely = ((Asura_Chunk_Attractors *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_WEATHERSYSTEM:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_WeatherSystem));
            bChunkReadCompletely = ((Asura_Chunk_WeatherSystem *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_FOG:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Fog));
            bChunkReadCompletely = ((Asura_Chunk_Fog *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_SHAPESOUND:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_ShapeSound));
            bChunkReadCompletely = ((Asura_Chunk_ShapeSound *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_FILEINFO:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_FileInfo));
            bChunkReadCompletely = ((Asura_Chunk_FileInfo *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_RENDERSETTINGS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_RenderSettings));
            bChunkReadCompletely = ((Asura_Chunk_RenderSettings *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_PADDING:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Header));
            Asura_FileAccess::SkipData(iFileHandle, pxChunkHeader->Size - sizeof(Asura_Chunk_Header));
            bChunkReadCompletely = true;
            break;
        case ASURA_CHUNK_PFX_PCLE_TEMP:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_PFX_ParticleTemp));
            bChunkReadCompletely = ((Asura_Chunk_PFX_ParticleTemp *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_PFX_SOURCE_TEMP:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_PFX_SourceTemp));
            bChunkReadCompletely = ((Asura_Chunk_PFX_SourceTemp *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_PFX_EFFECT_TEMP:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_PFX_EffectTemp));
            bChunkReadCompletely = ((Asura_Chunk_PFX_EffectTemp *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_FMVSUBTITLES:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_FMVSubtitles));
            bChunkReadCompletely = ((Asura_Chunk_FMVSubtitles *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_BLUEPRINTS:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Blueprints));
            bChunkReadCompletely = ((Asura_Chunk_Blueprints *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case AXON_CHUNK_ANIMTEMPLATES:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Axon_Chunk_AnimTemplates));
            bChunkReadCompletely = ((Axon_Chunk_AnimTemplates *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_GUIMENU_ANIMSEQUENCE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_GUIMenu_AnimatorSequences));
            bChunkReadCompletely = ((Asura_Chunk_GUIMenu_AnimatorSequences *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_GUIMENU_MENUPAGE:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_GUIMenu));
            bChunkReadCompletely = ((Asura_Chunk_GUIMenu *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_GUIMENU_AUDIO:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_GUIMenu_Audio));
            bChunkReadCompletely = ((Asura_Chunk_GUIMenu_Audio *)pcChunkBuffer)->Process(iFileHandle);
            break;
        case ASURA_CHUNK_RAGDOLLDESCRIPTION:
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_RagdollDescription));
            bChunkReadCompletely = ((Asura_Chunk_RagdollDescription *)pcChunkBuffer)->Process(iFileHandle);
            break;
        default:
            if (ProjectSpecificChunkParser) {
                bChunkReadCompletely = ProjectSpecificChunkParser(pxChunkHeader, xStream);
                if (xStream.HasReadChunkHeader())
                    break;
            }
            bReadInChunkHeader = false;
            break;
        }

        if (!bReadInChunkHeader)
            xStream.ReadChunk_GetNextHeader(pcChunkBuffer, sizeof(Asura_Chunk_Header));

        xStream.ReadChunk_End(bChunkReadCompletely);
        return true;
    }
    return false;
}

bool Asura_ChunkLoading_System::LoadAsuraFileMain(int iHandle)
{
    Asura_Chunk_File_Stream xStream(iHandle);

    if (Asura_FileAccess::ProcessAsuraFileHeader(iHandle)) {
        bool bMoreToProcess;
        do {
            bMoreToProcess = ProcessChunk(xStream);
            if (s_pxProgressDisplay && s_iRecursionLevel == 0)
                UpdateLoadingBarWithForcedFilePosition(Asura_FileAccess::GetFilePosition(iHandle));
        } while (bMoreToProcess);

        if (s_pxProgressDisplay && s_iRecursionLevel == 0)
            UpdateLoadingBarWithForcedFilePosition(Asura_FileAccess::GetFilePosition(iHandle));
        return true;
    }
    return false;
}

// Moves the loading bar to a file position within the outermost load's range; redraws it if the display asks.
void Asura_ChunkLoading_System::UpdateLoadingBarWithForcedFilePosition(unsigned int uForcedFilePos)
{
    if (s_pxProgressDisplay) {
        if (s_fUncompressedFileSize <= 0.0f)
            return;

        float fProgress = (float)uForcedFilePos / s_fUncompressedFileSize;
        fProgress *= s_fLoadingBarEndValue - s_fLoadingBarInitialValue;
        fProgress += s_fLoadingBarInitialValue;

        if (fProgress < 0.0f)
            fProgress = 0.0f;
        if (fProgress > 1.0f)
            fProgress = 1.0f;

        if (s_pxProgressDisplay->Update(fProgress)) {
            Asura_Render::BeginFrame();
            if (s_pfnRender)
                s_pfnRender();
            s_pxProgressDisplay->Render();
            Asura_Render::EndFrame();
        }
    }
}

void Asura_ChunkLoading_System::SetFileSize(unsigned int uSize)
{
    s_fUncompressedFileSize = (float)uSize;
}

void Asura_ChunkLoading_System::YieldBackgroundProcessing()
{
}

#pragma auto_inline reset
