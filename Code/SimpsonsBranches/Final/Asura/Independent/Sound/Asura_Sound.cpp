// Sound system. Sound IDs map to loaded platform sounds (a permanent and a resettable handler); 128 active sound
// slots play through playing handles, some with EQ. Also 3D volume / pan / fade from the sound centres, pausing,
// streaming sounds and the sound properties table.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Handle.h"
#include "Asura_Hash.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_Sound_System.h"
#include "Asura_StreamValueViews.h"
#include "Asura_OrientedVolume.h"
#include "Asura_CommandConsole.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Dialogue_System.h"
#include "Asura_Phonon.h"
#include "Asura_Music_System.h"
#include "Asura_Dialogue.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_ModuleReverb_System.h"
#include "Asura_Camera.h"
#include "Asura_Timers.h"
#include "Asura_MetaMusic_System.h"
#include "Asura_StreamingBackgroundSound_System.h"

// A sound's spherical falloff.
struct Asura_Spherical3dSoundData {
    float m_fInnerRange;    // 0x00
    float m_fOuterRange;    // 0x04
};

// A sound's cuboid falloff.
struct Asura_Cuboid3dSoundData {
    Asura_Vector_3 m_xInnerRanges;   // 0x00
    Asura_Vector_3 m_xOuterRanges;   // 0x0C
};

// 3D sound position and falloff.
struct Asura_3dSoundData {
    Asura_Vector_3 m_xPosition;                 // 0x00
    Asura_Spherical3dSoundData m_xSphericalData; // 0x0C
    Asura_Cuboid3dSoundData m_xCuboidData;      // 0x14
    Asura_OrientedVolume m_xBoundingVolume;     // 0x2C
    Asura_Quat m_xInverseOrient;                // 0x54
    float m_fMinVolume;                         // 0x64
    void Initialise();
};

// One of the 128 active sound slots.
class Asura_ActiveSoundSample {
public:
    Asura_ActiveSoundSample() { Initialise(ASURA_SID_NO_SOUND, -1); }
    void Initialise(Asura_Sound_ID eSoundID, int iLoadedSoundIndex);
    int m_iPlayingSoundHandle;      // 0x00
    Asura_Sound_ID m_eSoundID;      // 0x04
    int m_iLoadedSoundIndex;        // 0x08
    float m_fVolume;                // 0x0C
    float m_fPitch;                 // 0x10
    float m_fForcedPan;             // 0x14
    float m_fForcedFade;            // 0x18
    union {
        unsigned int m_uFlags;      // 0x1C
        struct {
            unsigned int m_ucNumSilentFrames : 8;
            unsigned int m_bLooping : 1;
            unsigned int m_bUse3dVol : 1;
            unsigned int m_bUse3dPan : 1;
            unsigned int m_bUse3dCuboid : 1;
            unsigned int m_bNoExternalHandle : 1;
            unsigned int m_bUseHardPan : 1;
            unsigned int m_uHardPanID : 2;
            unsigned int m_bForcedPanAndFade : 1;
            unsigned int m_bPaused : 1;
            unsigned int m_bUseBoundingBox : 1;
            unsigned int m_bInvertBoundingBox : 1;
            unsigned int m_bUseOrient : 1;
            unsigned int m_bUseEQ : 1;
            unsigned int m_bPitchUsesTimeScale : 1;
            unsigned int Unused : 9;
        };
    };
    Asura_3dSoundData m_x3dData;    // 0x20
};
typedef char AsuraActiveSoundSampleSize[sizeof(Asura_ActiveSoundSample) == 136 ? 1 : -1];

// True while a streaming sound is playing.
class Asura_Sound_StreamInfo {
public:
    Asura_Sound_StreamInfo() : m_bPlaying(false) {}
    bool m_bPlaying;
};

// Maps sound IDs to loaded-sound indices and sound name hashes to sound IDs; the resettable handler searches the
// permanent one.
class Asura_Sound_Handler {
public:
    Asura_Sound_Handler();
    ~Asura_Sound_Handler();
    void Reset();
    bool Add(const Asura_Sound_ID eSoundID, int &iLoadedIndex);
    bool Delete(const Asura_Sound_ID eSoundID);
    bool IsPresent(const Asura_Sound_ID eSoundID) const;
    bool FindIndex(const Asura_Sound_ID eSoundID, int &iLoadedIndex) const;
    bool AddToHashToIDTree(unsigned int uHash, int iSoundID);
    bool RemoveFromHashToIDTree(unsigned int uHash);
    const int *GetIDByHash(unsigned int uHash) { return m_xHashToIDTree.GetDataByHash(uHash, true); }
    static Asura_Handle_List s_xLoadedIndexList;
    Asura_TemplateHashTree<int> m_xSoundIDToLoadedIndexTree;   // 0x00
    Asura_TemplateHashTree<int> m_xHashToIDTree;               // 0x18
};

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static Asura_Sound_StreamInfo *g_pxStreamInfo;
static unsigned char *g_ucLoadedSoundNumActiveInstances;
static float g_fMusicVolBackup;
static float g_fSoundFXVolBackup;
static int g_iFailedSoundsSize;

// Header inlines defined here (as in the other sound files).
inline void Asura_Handle_List::ReleaseHandle(int handle)
{
    if (Position > 0 && handle != -1)
        List[--Position] = handle;
}

inline void Asura_Tracking_Handle_List::Traverse(void (*function)(int))
{
    for (int i = Position - 1; i >= 0; --i)
        function(List[i]);
}

// Console: toggles sound effects and music together (both on when either was off).
static bool ConsoleCmd_Mute(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"Mute: mutes / unmutes all sound and music, independently of game options settings");
    } else {
        bool bMute = false;
        if (!Asura_Sound_System::s_bMuteMusic || !Asura_Sound_System::s_bMuteSoundFX)
            bMute = true;
        Asura_Sound_System::s_bMuteMusic = bMute;
        Asura_Sound_System::s_bMuteSoundFX = bMute;
        Asura_CommandConsole::Printf(L"Mute %s", bMute ? L"on" : L"off");
    }
    return true;
}

Asura_Handle_List Asura_Sound_Handler::s_xLoadedIndexList(1536);
Asura_Sound_Handler *Asura_Sound_System::s_pxCurrentHandler;
Asura_Sound_Handler Asura_Sound_System::s_xPermanentHandler;
Asura_Sound_Handler Asura_Sound_System::s_xResettableHandler;
bool Asura_Sound_System::s_bUseAutomaticSoundCentre = true;
int Asura_Sound_System::s_iNumSplitScreens;
Asura_Vector_3 Asura_Sound_System::s_axSoundCentre[4];
Asura_Matrix_3x3 Asura_Sound_System::s_axSoundOrientation[4];
Asura_ActiveSoundSample *Asura_Sound_System::s_pxActiveSoundList;
Asura_Tracking_Handle_List *Asura_Sound_System::s_pxActiveSoundHandleList;
Asura_Tracking_Handle_List *Asura_Sound_System::s_pxPlayingSoundHandleListWithEQ;
Asura_Tracking_Handle_List *Asura_Sound_System::s_pxPlayingSoundHandleListWithoutEQ;
int Asura_Sound_System::s_iMaxPlayingSounds;
int Asura_Sound_System::s_iMaxPlayingSoundsWithEQ;
Asura_Sound_System::SoundOutputType Asura_Sound_System::s_eSoundOutputType;
Asura_Sound_System::ReverbType Asura_Sound_System::s_eCurrentReverbType;
Asura_Sound_System::EQType Asura_Sound_System::s_aeEQType[2];
float Asura_Sound_System::s_afEQLevel[2];
float Asura_Sound_System::s_fSoundGroupVolume[NumSoundGroups];
bool Asura_Sound_System::s_bUseHardware3dPan;
float Asura_Sound_System::s_fPitchScale = 1.0f;
bool Asura_Sound_System::s_bPitchUsesGameTimeScale = true;
bool Asura_Sound_System::s_bMuteSoundFX;
bool Asura_Sound_System::s_bMuteMusic;
bool Asura_Sound_System::s_b3dSoundEQDefault = true;
Asura_Tracking_Handle_List *Asura_Sound_System::s_pxEQHandleList;
Asura_Tracking_Handle_List *Asura_Sound_System::s_pxStreamingSoundList;
int Asura_Sound_System::s_iNumberOfStreamingSounds;
Asura_SoundProperties *Asura_Sound_System::s_pxSoundProperties;
unsigned int Asura_Sound_System::s_uNextDynamicSIDIndex = 1;
unsigned int Asura_Sound_System::s_uNumSystemPauses;
static int g_iLoadedSoundIndexBeingUnloaded = -1;

Asura_Sound_Handler::Asura_Sound_Handler()
{
}

Asura_Sound_Handler::~Asura_Sound_Handler()
{
    Asura_Sound_Handler *pxOldHandler = Asura_Sound_System::s_pxCurrentHandler;
    Asura_Sound_System::s_pxCurrentHandler = this;
    m_xSoundIDToLoadedIndexTree.Traverse(Asura_Sound_System::TraverseUnloadSound);
    m_xSoundIDToLoadedIndexTree.Reset();
    Asura_Sound_System::s_pxCurrentHandler = pxOldHandler;
}

// Unloads every sound the handler maps, then empties both trees.
void Asura_Sound_Handler::Reset()
{
    m_xSoundIDToLoadedIndexTree.Traverse(Asura_Sound_System::TraverseUnloadSound);
    m_xSoundIDToLoadedIndexTree.Reset();
    m_xHashToIDTree.Reset();
}

bool Asura_Sound_Handler::Add(const Asura_Sound_ID eSoundID, int &iIndex)
{
    int *piLoadedIndex = m_xSoundIDToLoadedIndexTree.AddNode(eSoundID);
    if (!piLoadedIndex)
        return false;
    if (s_xLoadedIndexList.GetNewHandle(iIndex)) {
        *piLoadedIndex = iIndex;
        return true;
    }
    m_xSoundIDToLoadedIndexTree.DeleteNodeByHash(eSoundID);
    return false;
}

bool Asura_Sound_Handler::Delete(const Asura_Sound_ID eSoundID)
{
    const int *piLoadedIndex = m_xSoundIDToLoadedIndexTree.GetDataByHash(eSoundID, true);
    if (!piLoadedIndex)
        return false;
    s_xLoadedIndexList.ReleaseHandle(*piLoadedIndex);
    return m_xSoundIDToLoadedIndexTree.DeleteNodeByHash(eSoundID);
}

bool Asura_Sound_Handler::FindIndex(const Asura_Sound_ID eSoundID, int &iLoadedIndex) const
{
    const int *piLoadedIndex = m_xSoundIDToLoadedIndexTree.GetDataByHash(eSoundID, true);
    if (!piLoadedIndex)
        return false;
    iLoadedIndex = *piLoadedIndex;
    return true;
}

bool Asura_Sound_Handler::IsPresent(const Asura_Sound_ID eSoundID) const
{
    return m_xSoundIDToLoadedIndexTree.GetDataByHash(eSoundID, true) != 0;
}

bool Asura_Sound_Handler::AddToHashToIDTree(unsigned int uHash, int iSoundID)
{
    return m_xHashToIDTree.AddNode(uHash, iSoundID) != 0;
}

bool Asura_Sound_Handler::RemoveFromHashToIDTree(unsigned int uHash)
{
    return m_xHashToIDTree.DeleteNodeByHash(uHash);
}

// Sets up handlers, handle lists, active sound slots and sound properties, then the other sound systems. Anything
// loaded after this is resettable.
void Asura_Sound_System::Initialise()
{
    s_pxCurrentHandler = &s_xPermanentHandler;
    s_xResettableHandler.m_xSoundIDToLoadedIndexTree.m_pxParentTree = &s_xPermanentHandler.m_xSoundIDToLoadedIndexTree;
    s_xResettableHandler.m_xHashToIDTree.m_pxParentTree = &s_xPermanentHandler.m_xHashToIDTree;
    s_iNumberOfStreamingSounds = 0;
    int iMaxStreamingSounds = Platform_GetMaxStreamingSounds();
    s_pxStreamingSoundList = new Asura_Tracking_Handle_List(iMaxStreamingSounds);
    g_pxStreamInfo = new Asura_Sound_StreamInfo[iMaxStreamingSounds];
    g_ucLoadedSoundNumActiveInstances = new unsigned char[1536];
    for (int i = 0; i < 1536; i++)
        g_ucLoadedSoundNumActiveInstances[i] = 0;
    s_iMaxPlayingSounds = PlatformInitialise();
    s_iMaxPlayingSoundsWithEQ = Platform_GetMaxSoundsWithEQ();
    s_pxActiveSoundList = new Asura_ActiveSoundSample[128];
    s_pxActiveSoundHandleList = new Asura_Tracking_Handle_List(128);
    s_pxPlayingSoundHandleListWithEQ = new Asura_Tracking_Handle_List(s_iMaxPlayingSoundsWithEQ);
    s_pxPlayingSoundHandleListWithoutEQ = new Asura_Tracking_Handle_List(s_iMaxPlayingSounds - s_iMaxPlayingSoundsWithEQ);
    s_pxEQHandleList = new Asura_Tracking_Handle_List(2);
    for (int i = 0; i < 2; i++) {
        s_aeEQType[i] = EQ_OFF;
        s_afEQLevel[i] = 0.0f;
    }
    s_pxSoundProperties = new Asura_SoundProperties[1536];
    for (int i = 0; i < 1536; i++)
        s_pxSoundProperties[i].Initialise();
    Asura_Sound_Event_System::Initialise();
    Asura_Dialogue_System::Initialise();
    Asura_Phonon_System::Initialise();
    Asura_Music_System::Initialise();
    Asura_MetaMusic_System::Initialise();
    Asura_StreamingBackgroundSound_System::Initialise();
    LoadCoreProjectSounds();
    s_pxCurrentHandler = &s_xResettableHandler;
    PlatformSetResetPoint();
    Asura_Sound_Event_Storage::s_xHandler.SetResetPoint();
    Asura_Dialogue_Storage::s_xHandler.SetResetPoint();
    for (int i = 0; i < NumSoundGroups; i++)
        s_fSoundGroupVolume[i] = Platform_GetSoundGroupVolume((SoundGroup)i);
    Asura_CommandConsole::AddCmd(L"Mute", ConsoleCmd_Mute, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

// Stops everything, unloads both handlers' sounds and frees the lists.
void Asura_Sound_System::Shutdown()
{
    Asura_Phonon_System::Silence();
    Asura_Sound_Event_System::Shutdown();
    Asura_Dialogue_System::Shutdown();
    StopAll();
    Asura_Phonon_System::Shutdown();
    Asura_MetaMusic_System::Shutdown();
    Asura_Music_System::Shutdown();
    Asura_StreamingBackgroundSound_System::Shutdown();
    s_xResettableHandler.Reset();
    s_pxCurrentHandler = &s_xPermanentHandler;
    s_xPermanentHandler.Reset();
    s_pxCurrentHandler = 0;
    EnsureAllStreamingSoundsAreStopped();
    delete s_pxStreamingSoundList;
    s_iNumberOfStreamingSounds = 0;
    delete[] g_pxStreamInfo;
    delete[] g_ucLoadedSoundNumActiveInstances;
    delete[] s_pxActiveSoundList;
    delete s_pxActiveSoundHandleList;
    delete s_pxPlayingSoundHandleListWithEQ;
    delete s_pxPlayingSoundHandleListWithoutEQ;
    delete s_pxEQHandleList;
    delete[] s_pxSoundProperties;
    s_pxSoundProperties = 0;
    PlatformShutdown();
}

// The 3D data and active sample initialisers.
inline void Asura_3dSoundData::Initialise()
{
    m_xPosition = Asura_Maths::ZeroVector3;
    m_xSphericalData.m_fInnerRange = 0.0f;
    m_xSphericalData.m_fOuterRange = 0.0f;
    m_xCuboidData.m_xInnerRanges = Asura_Maths::ZeroVector3;
    m_xCuboidData.m_xOuterRanges = Asura_Maths::ZeroVector3;
    m_xBoundingVolume.m_xBox.Zero();
    m_xBoundingVolume.m_xOrient = Asura_Maths::IdentityQuat;
    m_xInverseOrient.Identity();
    m_fMinVolume = 0.0f;
}

inline void Asura_ActiveSoundSample::Initialise(Asura_Sound_ID eSoundID, int iLoadedSoundIndex)
{
    Asura_SoundProperties *pxProperties = Asura_Sound_System::GetSoundPropertiesByIndex(iLoadedSoundIndex);
    m_iPlayingSoundHandle = -1;
    m_eSoundID = eSoundID;
    m_iLoadedSoundIndex = iLoadedSoundIndex;
    if (pxProperties) {
        m_fVolume = pxProperties->m_fVolumeScale;
        m_fPitch = pxProperties->m_fPitchScale;
    } else {
        m_fPitch = 1.0f;
        m_fVolume = 1.0f;
    }
    m_uFlags = 0;
    m_bUse3dPan = true;
    m_bPitchUsesTimeScale = true;
    m_x3dData.Initialise();
}

// Stops every sound and unloads everything loaded since the reset point.
void Asura_Sound_System::Reset()
{
    Asura_Phonon_System::Reset();
    Asura_Sound_Event_System::Reset();
    Asura_Dialogue_System::Reset();
    s_pxActiveSoundHandleList->Traverse(StopAllCallback);
    Asura_StreamingBackgroundSound_System::Reset();
    Asura_MetaMusic_System::Reset();
    s_pxActiveSoundHandleList->Traverse(TraverseDestroySound);
    s_xResettableHandler.Reset();
    PlatformReset();
    s_bPitchUsesGameTimeScale = true;
    g_iFailedSoundsSize = 0;
}

void Asura_Sound_System::StopAll()
{
    s_pxActiveSoundHandleList->Traverse(StopAllCallback);
}

// Destroys a sound nobody holds a handle to.
void Asura_Sound_System::StopAllCallback(int iSoundHandle)
{
    if (iSoundHandle != -1 && s_pxActiveSoundList[iSoundHandle].m_bNoExternalHandle)
        DestroySound(iSoundHandle);
}

float Asura_Sound_System::GetSoundGroupVolume(SoundGroup eSoundGroup)
{
    return s_fSoundGroupVolume[eSoundGroup];
}

// Per frame: apply mutes; active cameras become the sound centres; reverb from the centres' zones; update the other
// sound systems and every active sound; pitch follows the game time scale.
void Asura_Sound_System::Update()
{
    Project_Update();
    float fMusicVolume = s_fSoundGroupVolume[SoundGroup_Music];
    if (s_bMuteMusic) {
        if (0.0f != fMusicVolume) {
            g_fMusicVolBackup = fMusicVolume;
            Platform_SetSoundGroupVolume(SoundGroup_Music, 0.0f);
            s_fSoundGroupVolume[SoundGroup_Music] = 0.0f;
        }
    } else if (0.0f == fMusicVolume) {
        float fVolume = g_fMusicVolBackup;
        Platform_SetSoundGroupVolume(SoundGroup_Music, fVolume);
        s_fSoundGroupVolume[SoundGroup_Music] = fVolume;
        g_fMusicVolBackup = 0.0f;
    }
    float fSoundFXVolume = s_fSoundGroupVolume[SoundGroup_SoundFX];
    if (s_bMuteSoundFX) {
        if (0.0f != fSoundFXVolume) {
            g_fSoundFXVolBackup = fSoundFXVolume;
            Platform_SetSoundGroupVolume(SoundGroup_SoundFX, 0.0f);
            s_fSoundGroupVolume[SoundGroup_SoundFX] = 0.0f;
        }
    } else if (0.0f == fSoundFXVolume) {
        float fVolume = g_fSoundFXVolBackup;
        Platform_SetSoundGroupVolume(SoundGroup_SoundFX, fVolume);
        s_fSoundGroupVolume[SoundGroup_SoundFX] = fVolume;
        g_fSoundFXVolBackup = 0.0f;
    }
    if (s_bUseAutomaticSoundCentre) {
        s_iNumSplitScreens = 0;
        for (int i = 0; i < Asura_Camera::GetNumberOfCameras(); i++) {
            Asura_Camera::SetCameraIndex(i);
            if (Asura_Camera::IsCameraActive()) {
                s_axSoundCentre[s_iNumSplitScreens] = Asura_Camera::GetPosition();
                s_axSoundOrientation[s_iNumSplitScreens] = Asura_Camera::GetOrientation();
                s_iNumSplitScreens++;
            }
        }
    }
    ReverbType eReverb = REVERB_NONE;
    for (int i = 0; i < s_iNumSplitScreens; i++) {
        const Asura_ModuleReverb *pxReverb = Asura_ModuleReverb_System::GetReverbSettings(&s_axSoundCentre[i]);
        if (pxReverb->m_iReverbType)
            eReverb = (ReverbType)pxReverb->m_iReverbType;
    }
    if (eReverb != s_eCurrentReverbType) {
        s_eCurrentReverbType = eReverb;
        Platform_SetReverb(eReverb);
    }
    Asura_Sound_Event_System::Update();
    Asura_Dialogue_System::Update();
    Asura_Phonon_System::Update();
    Asura_MetaMusic_System::Update();
    Asura_Music_System::Update();
    Asura_StreamingBackgroundSound_System::Update();
    s_pxActiveSoundHandleList->Traverse(UpdateSound);
    if (s_bPitchUsesGameTimeScale) {
        float fScale = Asura_Timers::GetGameTimeScale();
        if (fScale != s_fPitchScale) {
            s_fPitchScale = fScale;
            Asura_Tracking_Handle_List_Iterator xIt(s_pxActiveSoundHandleList);
            for (xIt.Begin(); !xIt.End(); xIt.Next()) {
                int iSound = xIt.GetCurrentHandle();
                if (iSound != -1) {
                    Asura_ActiveSoundSample &xSample = s_pxActiveSoundList[iSound];
                    if (!xSample.m_bPaused && xSample.m_bPitchUsesTimeScale && xSample.m_iPlayingSoundHandle != -1)
                        PlatformSetSoundPitch(xSample.m_iPlayingSoundHandle, s_fPitchScale * xSample.m_fPitch);
                }
            }
        }
    }
    PlatformUpdate();
}

void Asura_Sound_System::SetUseAutomaticSoundCentre(bool bUse)
{
    s_bUseAutomaticSoundCentre = bUse;
}

void Asura_Sound_System::SetSoundCentre(int iIndex, const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation)
{
    s_axSoundCentre[iIndex] = xPosition;
    s_axSoundOrientation[iIndex] = xOrientation;
}

// Playing-handle helpers: hard pan, platform volume (scaled, clamped), handle release.
// Hard-panned sounds pan with their split-screen camera's viewing area (centre in mono).
inline float Asura_Sound_System::GetHardPan(unsigned int iCamID)
{
    float fPan = 0.5f;
    if (s_eSoundOutputType == SoundOutputMono) {
        fPan = 0.5f;
    } else {
        Asura_Camera::SetCameraIndex(iCamID);
        const Asura_ViewingArea &xArea = *Asura_Camera::GetViewingArea();
        float fWidth = xArea.Width;
        float fOffset = xArea.XOffset;
        float fSpace = 1.0f - fWidth;
        if (0.0f == fSpace)
            fPan = 0.5f;
        else
            fPan = fOffset / fSpace;
    }
    return fPan;
}

inline bool Asura_Sound_System::SetPlayingSoundVolumePanAndFade(int iPlayingSoundHandle, float fVolume, float fPan,
                                                               float fFade)
{
    fVolume *= 0.75f;
    if (fVolume > 1.0f)
        fVolume = 1.0f;
    return PlatformSetSoundVolumePanAndFade(iPlayingSoundHandle, fVolume, fPan, fFade);
}

inline bool Asura_Sound_System::SetPlayingSoundVolume(int iPlayingSoundHandle, float fVolume)
{
    fVolume *= 0.75f;
    if (fVolume > 1.0f)
        fVolume = 1.0f;
    return Platform_HardwarePanSetSoundVolume(iPlayingSoundHandle, fVolume);
}

inline void Asura_Sound_System::ReleasePlayingSoundHandle(int iHandle)
{
    if (iHandle >= 0) {
        if (iHandle < s_iMaxPlayingSoundsWithEQ)
            s_pxPlayingSoundHandleListWithEQ->ReleaseHandle(iHandle);
        else
            s_pxPlayingSoundHandleListWithoutEQ->ReleaseHandle(iHandle - s_iMaxPlayingSoundsWithEQ);
    }
}

// Per active sound: 3D (or 2D) volume, pan and fade. A looping sound that can't be heard stops until it can, and
// one silent for more than ten frames gives up its playing handle. A finished sound nobody holds is destroyed.
void Asura_Sound_System::UpdateSound(int iSoundHandle)
{
    if (iSoundHandle == -1)
        return;
    Asura_ActiveSoundSample &xSample = s_pxActiveSoundList[iSoundHandle];
    if (xSample.m_bNoExternalHandle && !SoundIsPlaying(iSoundHandle)) {
        DestroySound(iSoundHandle);
        return;
    }
    {
        if (xSample.m_bLooping || xSample.m_iPlayingSoundHandle != -1) {
            float fVolume = 1.0f;
            float fPan = 0.5f;
            float fFade = 1.0f;
            bool bAudible;
            if (xSample.m_bUse3dVol) {
                bool b3d = Calculate3dVolumePanAndFade(iSoundHandle, &fVolume, &fPan, &fFade);
                bool bProject = Project_Adjust3dVolumePanAndFade(iSoundHandle, fVolume, fPan, fFade);
                bAudible = b3d & bProject;
            } else {
                if (xSample.m_bUseHardPan)
                    fPan = GetHardPan(xSample.m_uHardPanID);
                fVolume = xSample.m_fVolume;
                if (xSample.m_bUseBoundingBox) {
                    bool bInRange = false;
                    for (int i = 0; i < s_iNumSplitScreens; i++) {
                        bool bInside = xSample.m_x3dData.m_xBoundingVolume.Contains(s_axSoundCentre[i]);
                        if (bInside == !xSample.m_bInvertBoundingBox) {
                            bInRange = true;
                            break;
                        }
                    }
                    if (!bInRange)
                        fVolume = 0.0f;
                }
                bAudible = Project_Adjust2dVolume(iSoundHandle, fVolume);
            }
            if (xSample.m_bForcedPanAndFade) {
                fPan = xSample.m_fForcedPan;
                fFade = xSample.m_fForcedFade;
            }
            if (xSample.m_bLooping) {
                if (bAudible) {
                    xSample.m_ucNumSilentFrames = 0;
                    if (xSample.m_iPlayingSoundHandle == -1)
                        PlaySoundInternal(iSoundHandle, fVolume, fPan, fFade);
                    else if (s_bUseHardware3dPan)
                        SetPlayingSoundVolume(xSample.m_iPlayingSoundHandle, fVolume);
                    else
                        SetPlayingSoundVolumePanAndFade(xSample.m_iPlayingSoundHandle, fVolume, fPan, fFade);
                } else {
                    xSample.m_ucNumSilentFrames++;
                }
            } else if (bAudible && !PlatformSoundIsPlaying(xSample.m_iPlayingSoundHandle)) {
                xSample.m_ucNumSilentFrames++;
            } else {
                if (s_bUseHardware3dPan)
                    SetPlayingSoundVolume(xSample.m_iPlayingSoundHandle, fVolume);
                else
                    SetPlayingSoundVolumePanAndFade(xSample.m_iPlayingSoundHandle, fVolume, fPan, fFade);
                xSample.m_ucNumSilentFrames = 0;
            }
        }
        if (xSample.m_iPlayingSoundHandle != -1 && xSample.m_ucNumSilentFrames > 10 &&
            xSample.m_iPlayingSoundHandle != -1) {
            PlatformDestroySound(xSample.m_iPlayingSoundHandle);
            ReleasePlayingSoundHandle(xSample.m_iPlayingSoundHandle);
            xSample.m_iPlayingSoundHandle = -1;
            g_ucLoadedSoundNumActiveInstances[xSample.m_iLoadedSoundIndex]--;
        }
    }
}

// Pausing and unpausing one sound.
inline void Asura_Sound_System::PauseSound(int iSoundHandle)
{
    if (iSoundHandle != -1) {
        Asura_ActiveSoundSample &xSample = s_pxActiveSoundList[iSoundHandle];
        if (!xSample.m_bPaused) {
            xSample.m_bPaused = true;
            if (s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle != -1)
                PlatformPauseSound(s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle);
        }
    }
}

inline void Asura_Sound_System::UnpauseSound(int iSoundHandle)
{
    if (iSoundHandle != -1) {
        Asura_ActiveSoundSample &xSample = s_pxActiveSoundList[iSoundHandle];
        if (xSample.m_bPaused) {
            xSample.m_bPaused = false;
            if (s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle != -1)
                PlatformUnpauseSound(s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle);
        }
    }
}

void Asura_Sound_System::PauseAll()
{
    if (s_pxActiveSoundHandleList) {
        Asura_Tracking_Handle_List_Iterator xIt(s_pxActiveSoundHandleList);
        for (xIt.Begin(); !xIt.End(); xIt.Next())
            PauseSound(xIt.GetCurrentHandle());
    }
}

void Asura_Sound_System::UnpauseAll()
{
    if (s_pxActiveSoundHandleList) {
        Asura_Tracking_Handle_List_Iterator xIt(s_pxActiveSoundHandleList);
        for (xIt.Begin(); !xIt.End(); xIt.Next())
            UnpauseSound(xIt.GetCurrentHandle());
    }
}

// First of the nested system pauses: pauses every sound system (and releases the streams if asked).
void Asura_Sound_System::PauseAllSystems(bool bReleaseStreams)
{
    if (s_uNumSystemPauses++ == 0 && s_pxActiveSoundList) {
        PauseAll();
        Asura_Phonon_System::s_bDisablePhonons = true;
        Asura_StreamingBackgroundSound_System::Pause();
        Asura_Dialogue_System::s_bPaused = true;
        Asura_Sound_Event_System::s_bPaused = true;
        if (bReleaseStreams) {
            Asura_MetaMusic_System::PauseAndReleaseSound(true);
            Asura_Tracking_Handle_List_Iterator xIt(s_pxStreamingSoundList);
            for (xIt.Begin(); !xIt.End(); xIt.Next())
                StopStreamingSound(xIt.GetCurrentHandle());
            Platform_EnsureAllStreamingSoundsAreStopped();
        } else {
            Asura_MetaMusic_System::Pause(true);
        }
    }
}

// Ending the last nested system pause resumes them.
void Asura_Sound_System::UnpauseAllSystems()
{
    if (--s_uNumSystemPauses == 0 && s_pxActiveSoundList) {
        UnpauseAll();
        Asura_Phonon_System::s_bDisablePhonons = false;
        Asura_StreamingBackgroundSound_System::Unpause();
        Asura_MetaMusic_System::Unpause();
        Asura_Dialogue_System::s_bPaused = false;
        Asura_Sound_Event_System::s_bPaused = false;
    }
}

// The sound ID a sound name hash maps to (the current handler, then the permanent one).
Asura_Sound_ID Asura_Sound_System::GetSoundIDFromHash(unsigned int uSoundHash)
{
    const int *piSoundID = s_pxCurrentHandler->GetIDByHash(uSoundHash);
    if (piSoundID)
        return (Asura_Sound_ID)*piSoundID;
    return ASURA_SID_NO_SOUND;
}

// Handler sound ID and name hash bookkeeping.
// Next dynamic sound ID = bit-reversed 16-bit counter above 0x10000000.
inline Asura_Sound_ID Asura_Sound_System::GetDynamicSoundID()
{
    if (s_uNextDynamicSIDIndex >= 0x10000)
        s_uNextDynamicSIDIndex = 0;
    unsigned int uIndex = s_uNextDynamicSIDIndex++;
    uIndex = ((uIndex & 0x5555) << 1) | ((uIndex & 0xAAAA) >> 1);
    uIndex = ((uIndex & 0x3333) << 2) | ((uIndex & 0xCCCC) >> 2);
    uIndex = ((uIndex & 0x0F0F) << 4) | ((uIndex & 0xF0F0) >> 4);
    uIndex = ((uIndex & 0x00FF) << 8) | ((uIndex & 0xFF00) >> 8);
    return (Asura_Sound_ID)(uIndex + 0x10000000);
}

inline bool Asura_Sound_System::IsSoundIDInHandler(const Asura_Sound_ID eSoundID)
{
    if (!s_pxCurrentHandler)
        return false;
    return s_pxCurrentHandler->IsPresent(eSoundID);
}

inline bool Asura_Sound_System::AddSoundIDToHandler(const Asura_Sound_ID eSoundID, int &iLoadedIndex)
{
    if (!s_pxCurrentHandler)
        return false;
    return s_pxCurrentHandler->Add(eSoundID, iLoadedIndex);
}

inline bool Asura_Sound_System::DeleteSoundIDFromHandler(const Asura_Sound_ID eSoundID)
{
    return s_pxCurrentHandler && s_pxCurrentHandler->Delete(eSoundID);
}

// Loads a sound from the resource file under its sound ID (a new dynamic ID for 0x7FFFFFFF) and records its name hash.
bool Asura_Sound_System::LoadSoundFromResourceFile(int iFileHandle, int iFileSize, unsigned int uSoundID,
                                                   const char *szSoundFilename)
{
    int iLoadedSoundIndex;
    Asura_Sound_ID eSoundID = (Asura_Sound_ID)uSoundID;
    if (!Project_ShouldLoadSound(eSoundID))
        return false;
    while (*szSoundFilename == '\\' || *szSoundFilename == '/')
        szSoundFilename++;
    unsigned int uSoundFilenameHashID = Asura_GetHashID(szSoundFilename);
    if (eSoundID == 0x7FFFFFFF) {
        do {
            eSoundID = GetDynamicSoundID();
        } while (IsSoundIDInHandler(eSoundID));
    }
    if (AddSoundIDToHandler(eSoundID, iLoadedSoundIndex)) {
        s_pxSoundProperties[iLoadedSoundIndex].Initialise();
        if (PlatformLoadSoundFromResource(iFileHandle, iFileSize, iLoadedSoundIndex)) {
            if (uSoundFilenameHashID && s_pxCurrentHandler->AddToHashToIDTree(uSoundFilenameHashID, eSoundID))
                s_pxSoundProperties[iLoadedSoundIndex].m_uHashID = uSoundFilenameHashID;
            return true;
        }
        DeleteSoundIDFromHandler(eSoundID);
        g_iFailedSoundsSize += iFileSize;
    }
    return false;
}

// Registers a sound the platform code loaded itself (new dynamic ID for 0x7FFFFFFF). Returns its loaded index or -1.
int Asura_Sound_System::SoundLoadedByPlatformCode(int iSoundID, unsigned int uSoundFilenameHashID)
{
    Asura_Sound_ID eSoundID = (Asura_Sound_ID)iSoundID;
    int iLoadedSoundIndex;
    if (eSoundID == 0x7FFFFFFF) {
        do {
            eSoundID = GetDynamicSoundID();
        } while (IsSoundIDInHandler(eSoundID));
    }
    if (AddSoundIDToHandler(eSoundID, iLoadedSoundIndex)) {
        if (uSoundFilenameHashID && s_pxCurrentHandler->AddToHashToIDTree(uSoundFilenameHashID, eSoundID))
            s_pxSoundProperties[iLoadedSoundIndex].m_uHashID = uSoundFilenameHashID;
        s_pxSoundProperties[iLoadedSoundIndex].Initialise();
        return iLoadedSoundIndex;
    }
    return -1;
}

inline bool Asura_Sound_System::FindSoundIDInHandler(const Asura_Sound_ID eSoundID, int &iIndex)
{
    if (!s_pxCurrentHandler)
        return false;
    return s_pxCurrentHandler->FindIndex(eSoundID, iIndex);
}

// Makes a new sound ID play an existing sound (found by name hash when one is given), at the end of its mapping chain.
void Asura_Sound_System::LoadSoundIDMapping(Asura_Sound_ID eNewSoundID, Asura_Sound_ID eExistingSoundID, unsigned int uExistingSoundHash)
{
    int iExistingIndex = -1;
    if (uExistingSoundHash) {
        const int *piSoundID = s_pxCurrentHandler->GetIDByHash(uExistingSoundHash);
        eExistingSoundID = piSoundID ? (Asura_Sound_ID)*piSoundID : ASURA_SID_NO_SOUND;
        if (!eExistingSoundID)
            return;
    }
    if (FindSoundIDInHandler(eExistingSoundID, iExistingIndex)) {
        while (s_pxSoundProperties[iExistingIndex].m_iLoadedSoundIndexMapping != -1)
            iExistingIndex = s_pxSoundProperties[iExistingIndex].m_iLoadedSoundIndexMapping;
        int iNewIndex;
        if (AddSoundIDToHandler(eNewSoundID, iNewIndex)) {
            s_pxSoundProperties[iNewIndex].Initialise();
            s_pxSoundProperties[iNewIndex].m_iLoadedSoundIndexMapping = iExistingIndex;
        }
    }
}

inline Asura_SoundProperties *Asura_Sound_System::GetSoundPropertiesByIndex(int iLoadedIndex)
{
    if (iLoadedIndex == -1)
        return 0;
    return &s_pxSoundProperties[iLoadedIndex];
}

// Unloads one handler sound: destroy the active sounds playing it -> unload (a mapped sound only drops its ID) ->
// forget its ID and name hash.
void Asura_Sound_System::TraverseUnloadSound(unsigned int eSoundID, int *piLoadedSoundIndex)
{
    g_iLoadedSoundIndexBeingUnloaded = *piLoadedSoundIndex;
    s_pxActiveSoundHandleList->Traverse(TraverseDestroyUnloadedSound);
    bool bSoundHasNoPlatformData = false;
    const int &iLoadedSoundIndex = *piLoadedSoundIndex;
    Asura_SoundProperties *pxProperties = GetSoundPropertiesByIndex(iLoadedSoundIndex);
    if (pxProperties && pxProperties->m_iLoadedSoundIndexMapping != -1)
        bSoundHasNoPlatformData = true;
    if (bSoundHasNoPlatformData || PlatformUnloadSound(*piLoadedSoundIndex)) {
        DeleteSoundIDFromHandler((Asura_Sound_ID)eSoundID);
        if (pxProperties && pxProperties->m_uHashID)
            s_pxCurrentHandler->RemoveFromHashToIDTree(pxProperties->m_uHashID);
    }
}

// Starts an active sound in a free slot, with the sound's own volume and pitch scales.
int Asura_Sound_System::CreateSound(const Asura_Sound_ID eSoundID)
{
    int iSound = -1;
    int iLoadedIndex = -1;
    if (FindSoundIDInHandler(eSoundID, iLoadedIndex) && s_pxActiveSoundHandleList->GetNewHandle(iSound))
        s_pxActiveSoundList[iSound].Initialise(eSoundID, iLoadedIndex);
    return iSound;
}

void Asura_Sound_System::TraverseDestroySound(int iSoundHandle)
{
    DestroySound(iSoundHandle);
}

void Asura_Sound_System::TraverseDestroyUnloadedSound(int iSoundHandle)
{
    if (iSoundHandle != -1) {
        Asura_ActiveSoundSample &xSample = s_pxActiveSoundList[iSoundHandle];
        if (xSample.m_iLoadedSoundIndex == g_iLoadedSoundIndexBeingUnloaded)
            DestroySound(iSoundHandle);
    }
}

// Stops the sound, frees its slot and clears the handle.
void Asura_Sound_System::DestroySound(int &iSoundHandle)
{
    if (iSoundHandle != -1) {
        Asura_ActiveSoundSample &xActiveSound = s_pxActiveSoundList[iSoundHandle];
        if (xActiveSound.m_iPlayingSoundHandle != -1) {
            PlatformDestroySound(xActiveSound.m_iPlayingSoundHandle);
            ReleasePlayingSoundHandle(xActiveSound.m_iPlayingSoundHandle);
            g_ucLoadedSoundNumActiveInstances[xActiveSound.m_iLoadedSoundIndex]--;
        }
        xActiveSound.Initialise(ASURA_SID_NO_SOUND, -1);
        s_pxActiveSoundHandleList->ReleaseHandle(iSoundHandle);
        iSoundHandle = -1;
    }
}

// Caller lets go. The sound plays on and is destroyed once finished.
void Asura_Sound_System::FinishedWithSoundHandle(int &iSoundHandle)
{
    if (iSoundHandle != -1) {
        s_pxActiveSoundList[iSoundHandle].m_bNoExternalHandle = true;
        iSoundHandle = -1;
    }
}

// Plays the sound (looping if asked) when it can be heard; a looping sound that cannot starts once it can.
bool Asura_Sound_System::PlaySound(int iSoundHandle, bool looping)
{
    if (iSoundHandle == -1)
        return false;
    Asura_ActiveSoundSample &xActiveSound = s_pxActiveSoundList[iSoundHandle];
    if (xActiveSound.m_iPlayingSoundHandle != -1)
        return true;
    xActiveSound.m_bLooping = looping;
    float fVolume = 1.0f;
    float fPan = 0.5f;
    float fFade = 1.0f;
    bool bAudible;
    if (xActiveSound.m_bUse3dVol) {
        bool b3d = Calculate3dVolumePanAndFade(iSoundHandle, &fVolume, &fPan, &fFade);
        bool bProject = Project_Adjust3dVolumePanAndFade(iSoundHandle, fVolume, fPan, fFade);
        bAudible = b3d & bProject;
    } else {
        if (xActiveSound.m_bUseHardPan)
            fPan = GetHardPan(xActiveSound.m_uHardPanID);
        fVolume = xActiveSound.m_fVolume;
        bAudible = Project_Adjust2dVolume(iSoundHandle, fVolume);
    }
    if (bAudible)
        return PlaySoundInternal(iSoundHandle, fVolume, fPan, fFade);
    return looping;
}

// Gets a playing handle from the EQ pool (if asked) or the other pool, falling back to the EQ pool.
inline bool Asura_Sound_System::GetPlayingSoundHandle(int &iHandle, bool bNeedEQ)
{
    bool bGotHandle = false;
    if (bNeedEQ)
        bGotHandle = s_pxPlayingSoundHandleListWithEQ->GetNewHandle(iHandle);
    if (!bGotHandle) {
        bGotHandle = s_pxPlayingSoundHandleListWithoutEQ->GetNewHandle(iHandle);
        if (bGotHandle)
            iHandle += s_iMaxPlayingSoundsWithEQ;
        else if (!bNeedEQ)
            bGotHandle = s_pxPlayingSoundHandleListWithEQ->GetNewHandle(iHandle);
    }
    return bGotHandle;
}

// Starts the platform sound for an active sound with the given volume, pan and fade.
bool Asura_Sound_System::PlaySoundInternal(int iSoundHandle, float fVolume, float fPan, float fFade)
{
    bool bOk;
    Asura_ActiveSoundSample &xSample = s_pxActiveSoundList[iSoundHandle];
    if (xSample.m_iPlayingSoundHandle != -1)
        return false;
    static int ls_iLastWarning = -1;
    if (g_ucLoadedSoundNumActiveInstances[xSample.m_iLoadedSoundIndex] >= 6 &&
        ls_iLastWarning != xSample.m_iLoadedSoundIndex)
        ls_iLastWarning = xSample.m_iLoadedSoundIndex;
    bool bUseEQ = xSample.m_bUseEQ;
    bOk = GetPlayingSoundHandle(xSample.m_iPlayingSoundHandle, bUseEQ);
    if (bOk) {
        g_ucLoadedSoundNumActiveInstances[xSample.m_iLoadedSoundIndex]++;
        int iPlatformIndex = xSample.m_iLoadedSoundIndex;
        Asura_SoundProperties *pxProperties = GetSoundPropertiesByIndex(iPlatformIndex);
        if (pxProperties && pxProperties->m_iLoadedSoundIndexMapping != -1)
            iPlatformIndex = pxProperties->m_iLoadedSoundIndexMapping;
        bool bHardware3d = false;
        bOk = iPlatformIndex != -1;
        bool b3dPan = xSample.m_bUse3dVol && xSample.m_bUse3dPan;
        if (b3dPan && s_bUseHardware3dPan)
            bHardware3d = true;
        if (bOk)
            bOk = PlatformCreateSound(iPlatformIndex, xSample.m_iPlayingSoundHandle, xSample.m_bUseEQ, bHardware3d);
        if (bOk) {
            int iPlayingSoundHandle = xSample.m_iPlayingSoundHandle;
            if (s_bUseHardware3dPan && xSample.m_bForcedPanAndFade) {
                bOk = Platform_HardwarePanSetSoundForcedPanAndFade(iPlayingSoundHandle, xSample.m_fForcedPan,
                                                                   xSample.m_fForcedFade) &&
                      SetPlayingSoundVolume(iPlayingSoundHandle, fVolume);
            } else if (bHardware3d) {
                bool bPosition = Platform_HardwarePanSetSoundPosition(iPlayingSoundHandle, xSample.m_x3dData.m_xPosition);
                bOk = bPosition &&
                      Platform_HardwarePanSetSoundRadii(iPlayingSoundHandle,
                                                        xSample.m_x3dData.m_xSphericalData.m_fInnerRange,
                                                        xSample.m_x3dData.m_xSphericalData.m_fOuterRange);
                if (bOk)
                    bOk = SetPlayingSoundVolume(iPlayingSoundHandle, fVolume);
                Platform_HardwarePanSetSoundSpatial(iPlayingSoundHandle, xSample.m_bUse3dPan);
            } else {
                bOk = SetPlayingSoundVolumePanAndFade(iPlayingSoundHandle, fVolume, fPan, fFade);
            }
            if (bOk) {
                Asura_ActiveSoundSample &xPlaying = s_pxActiveSoundList[iSoundHandle];
                float fPitch = !xPlaying.m_bPitchUsesTimeScale ? xPlaying.m_fPitch : s_fPitchScale * xPlaying.m_fPitch;
                PlatformSetSoundPitch(iPlayingSoundHandle, fPitch);
                bOk = PlatformPlaySound(iPlayingSoundHandle, xSample.m_bLooping);
            }
        } else {
            ReleasePlayingSoundHandle(xSample.m_iPlayingSoundHandle);
            xSample.m_iPlayingSoundHandle = -1;
            g_ucLoadedSoundNumActiveInstances[xSample.m_iLoadedSoundIndex]--;
        }
    }
    return bOk;
}

// The sound's volume (times its volume scale); a playing 2D sound takes it at once.
void Asura_Sound_System::SetSoundVolume(int iSoundHandle, float fVolume)
{
    if (iSoundHandle != -1) {
        Asura_SoundProperties *pxProperties =
            GetSoundPropertiesByIndex(s_pxActiveSoundList[iSoundHandle].m_iLoadedSoundIndex);
        if (pxProperties)
            fVolume *= pxProperties->m_fVolumeScale;
        s_pxActiveSoundList[iSoundHandle].m_fVolume = fVolume;
        if (SoundIsPlaying(iSoundHandle) && !s_pxActiveSoundList[iSoundHandle].m_bUse3dVol) {
            float fFade = 1.0f;
            float fPan;
            if (s_pxActiveSoundList[iSoundHandle].m_bUseHardPan)
                fPan = GetHardPan(s_pxActiveSoundList[iSoundHandle].m_uHardPanID);
            else
                fPan = 0.5f;
            SetPlayingSoundVolumePanAndFade(s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle, fVolume, fPan, fFade);
        }
    }
}

// The sound's pitch (times its pitch scale); a playing sound takes the given pitch at once.
void Asura_Sound_System::SetSoundPitch(int iSoundHandle, float pitch)
{
    if (iSoundHandle != -1) {
        s_pxActiveSoundList[iSoundHandle].m_fPitch = pitch;
        Asura_SoundProperties *pxProperties =
            GetSoundPropertiesByIndex(s_pxActiveSoundList[iSoundHandle].m_iLoadedSoundIndex);
        if (pxProperties)
            s_pxActiveSoundList[iSoundHandle].m_fPitch *= pxProperties->m_fPitchScale;
        if (SoundIsPlaying(iSoundHandle)) {
            pitch = !s_pxActiveSoundList[iSoundHandle].m_bPitchUsesTimeScale ? pitch : pitch * s_fPitchScale;
            PlatformSetSoundPitch(s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle, pitch);
        }
    }
}

// A 3D sound's position; the EQ flag goes with it.
void Asura_Sound_System::SetSoundPosition(int iSoundHandle, const Asura_Vector_3 &xPosition, bool bEnableEQ)
{
    if (iSoundHandle != -1) {
        Asura_ActiveSoundSample &xActiveSound = s_pxActiveSoundList[iSoundHandle];
        xActiveSound.m_bUse3dVol = true;
        xActiveSound.m_x3dData.m_xPosition = xPosition;
        xActiveSound.m_bUseEQ = bEnableEQ;
        if (xActiveSound.m_iPlayingSoundHandle != -1 && s_bUseHardware3dPan && !xActiveSound.m_bForcedPanAndFade)
            Platform_HardwarePanSetSoundPosition(xActiveSound.m_iPlayingSoundHandle, xPosition);
    }
}

// The spherical falloff radii; -1 takes the sound's default.
void Asura_Sound_System::SetSoundRadius(int iSoundHandle, float fInner, float fOuter)
{
    if (iSoundHandle != -1) {
        Asura_SoundProperties *pxProperties =
            GetSoundPropertiesByIndex(s_pxActiveSoundList[iSoundHandle].m_iLoadedSoundIndex);
        if (-1.0f == fInner)
            fInner = pxProperties ? pxProperties->m_fDefaultInnerRadius : 1.0f;
        if (-1.0f == fOuter)
            fOuter = pxProperties ? pxProperties->m_fDefaultOuterRadius : 20.0f;
        s_pxActiveSoundList[iSoundHandle].m_x3dData.m_xSphericalData.m_fInnerRange = fInner;
        s_pxActiveSoundList[iSoundHandle].m_x3dData.m_xSphericalData.m_fOuterRange = fOuter;
        if (s_bUseHardware3dPan && s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle != -1)
            Platform_HardwarePanSetSoundRadii(s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle, fInner, fOuter);
    }
}

void Asura_Sound_System::SetSoundCuboidParameters(int iSoundHandle, const Asura_Vector_3 &xInnerRadius,
                                                  const Asura_Vector_3 &xOuterRadius)
{
    if (iSoundHandle != -1) {
        s_pxActiveSoundList[iSoundHandle].m_x3dData.m_xCuboidData.m_xInnerRanges = xInnerRadius;
        s_pxActiveSoundList[iSoundHandle].m_x3dData.m_xCuboidData.m_xOuterRanges = xOuterRadius;
    }
}

void Asura_Sound_System::SetSoundUseCuboidFalloff(int iSoundHandle, bool bUse)
{
    if (iSoundHandle != -1)
        s_pxActiveSoundList[iSoundHandle].m_bUse3dCuboid = bUse;
}

void Asura_Sound_System::SetSoundSpatial(int iSoundHandle, bool bSpatial)
{
    if (iSoundHandle != -1) {
        s_pxActiveSoundList[iSoundHandle].m_bUse3dPan = bSpatial;
        if (s_bUseHardware3dPan && s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle != -1)
            Platform_HardwarePanSetSoundSpatial(s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle, bSpatial);
    }
}

void Asura_Sound_System::SetSoundForcedPanAndFade(int iSoundHandle, float fPan, float fFade)
{
    if (iSoundHandle != -1) {
        s_pxActiveSoundList[iSoundHandle].m_bForcedPanAndFade = true;
        s_pxActiveSoundList[iSoundHandle].m_fForcedPan = fPan;
        s_pxActiveSoundList[iSoundHandle].m_fForcedFade = fFade;
        if (s_bUseHardware3dPan && s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle != -1)
            Platform_HardwarePanSetSoundForcedPanAndFade(s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle, fPan,
                                                         fFade);
    }
}

bool Asura_Sound_System::SoundIsPlaying(int iSoundHandle)
{
    if (iSoundHandle == -1)
        return false;
    int iPlayingHandle = s_pxActiveSoundList[iSoundHandle].m_iPlayingSoundHandle;
    if (iPlayingHandle != -1)
        return PlatformSoundIsPlaying(iPlayingHandle);
    return false;
}

void Asura_Sound_System::SetSoundBoundingBox(int iSoundHandle, const Asura_OrientedVolume &xVolume)
{
    if (iSoundHandle != -1)
        s_pxActiveSoundList[iSoundHandle].m_x3dData.m_xBoundingVolume = xVolume;
}

void Asura_Sound_System::SetSoundUseBoundingBox(int iSoundHandle, bool bUse)
{
    if (iSoundHandle != -1)
        s_pxActiveSoundList[iSoundHandle].m_bUseBoundingBox = bUse;
}

void Asura_Sound_System::SetSoundInvertBoundingBox(int iSoundHandle, bool bInvert)
{
    if (iSoundHandle != -1)
        s_pxActiveSoundList[iSoundHandle].m_bInvertBoundingBox = bInvert;
}

// The sound's orientation and its inverse (the conjugate).
void Asura_Sound_System::SetSoundOrient(int iSoundHandle, const Asura_Quat &xOrient)
{
    if (iSoundHandle != -1) {
        s_pxActiveSoundList[iSoundHandle].m_x3dData.m_xInverseOrient = xOrient;
        s_pxActiveSoundList[iSoundHandle].m_x3dData.m_xInverseOrient.w = -xOrient.w;
    }
}

void Asura_Sound_System::SetSoundUseOrient(int iSoundHandle, bool bUse)
{
    if (iSoundHandle != -1)
        s_pxActiveSoundList[iSoundHandle].m_bUseOrient = bUse;
}

// Whether the pitch follows the game time scale; without it the sound takes the given pitch (times its pitch scale).
void Asura_Sound_System::SetSoundPitchUsesTimeScale(int iSoundHandle, bool bUses, float fPitch)
{
    if (iSoundHandle != -1) {
        s_pxActiveSoundList[iSoundHandle].m_bPitchUsesTimeScale = bUses;
        if (!bUses)
            SetSoundPitch(iSoundHandle, fPitch);
    }
}

// Creates a sound at a position with spherical falloff (-1 radii take the sound's defaults); 2D without a position.
int Asura_Sound_System::Create3dSound(Asura_Sound_ID sound_id, const Asura_Vector_3 *pPosition, float outer_radius,
                                      float inner_radius)
{
    int iSound = CreateSound(sound_id);
    if (iSound != -1 && pPosition) {
        SetSoundPosition(iSound, *pPosition, s_b3dSoundEQDefault);
        SetSoundRadius(iSound, inner_radius, outer_radius);
    }
    return iSound;
}

// Plays a sound once and lets it go.
bool Asura_Sound_System::PlayOneShotSound(Asura_Sound_ID sound_id, const Asura_Vector_3 *pPosition, float outer_radius,
                                          float inner_radius, float fVolume, float fPitch)
{
    int iSound = Create3dSound(sound_id, pPosition, outer_radius, inner_radius);
    bool ok = iSound != -1;
    if (ok) {
        SetSoundVolume(iSound, fVolume);
        SetSoundPitch(iSound, fPitch);
        ok = PlaySound(iSound, false);
        FinishedWithSoundHandle(iSound);
    }
    return ok;
}

// Any sound centre within the radius of the position?
bool Asura_Sound_System::IsSphereInRange(const Asura_Vector_3 &xPosition, float fRadius)
{
    float fRadiusSquared = fRadius * fRadius;
    for (int iCamID = 0; iCamID < s_iNumSplitScreens; iCamID++) {
        if ((xPosition - s_axSoundCentre[iCamID]).MagnitudeSquared() < fRadiusSquared)
            return true;
    }
    return false;
}

// Any sound centre inside the box?
bool Asura_Sound_System::IsBBInRange(const Asura_Bounding_Box &xBB)
{
    for (int iCamID = 0; iCamID < s_iNumSplitScreens; iCamID++) {
        if (xBB.Contains(s_axSoundCentre[iCamID]))
            return true;
    }
    return false;
}

// The linear falloff between the inner and outer ranges.
inline float Asura_Sound_System::GetLinearVolumeFalloff(float fInner, float fOuter, float fDistance)
{
    if (fDistance < fInner)
        return 1.0f;
    if (fDistance < fOuter)
        return (fOuter - fDistance) / (fOuter - fInner);
    return 0.0f;
}

// 3D volume, pan and fade, averaged over the sound centres. Spherical or (oriented) cuboid falloff; pan and fade from
// the angle round the listener (centred within the inner radius, in mono or w/o spatial pan); clamped.
// False if the result is silent.
bool Asura_Sound_System::Calculate3dVolumePanAndFade(int iSoundHandle, float *pfVolume, float *pfPan, float *pfFade)
{
    float fPan = 0.0f;
    float fFade = 0.0f;
    float fVolume = 0.0f;
    Asura_ActiveSoundSample &xActiveSound = s_pxActiveSoundList[iSoundHandle];
    float fSampleVolume = xActiveSound.m_fVolume;
    Asura_3dSoundData &px3dData = xActiveSound.m_x3dData;
    bool bSpatial = xActiveSound.m_bUse3dPan;
    for (int iCamID = 0; iCamID < s_iNumSplitScreens; iCamID++) {
        Asura_Vector_3 xToSound;
        xToSound = px3dData.m_xPosition - s_axSoundCentre[iCamID];
        float fDistance = xToSound.Magnitude();
        if (xActiveSound.m_bUseBoundingBox) {
            bool bInside = px3dData.m_xBoundingVolume.Contains(s_axSoundCentre[iCamID]);
            if (bInside == xActiveSound.m_bInvertBoundingBox)
                continue;
        }
        if (fDistance < 0.001f) {
            fVolume += 1.0f;
            fPan += 0.5f;
            fFade += 0.5f;
        } else {
            Asura_Vector_3 xLocal;
            if (xActiveSound.m_bUseOrient && xActiveSound.m_bUse3dCuboid)
                xActiveSound.m_x3dData.m_xInverseOrient.RotateVector(xToSound, xLocal);
            else
                xLocal = xToSound;
            float fFalloff;
            if (xActiveSound.m_bUse3dCuboid)
                fFalloff = GetCuboidVolumeFalloff(&px3dData.m_xCuboidData, &xLocal);
            else
                fFalloff = GetLinearVolumeFalloff(px3dData.m_xSphericalData.m_fInnerRange,
                                                  px3dData.m_xSphericalData.m_fOuterRange, fDistance);
            fVolume += fFalloff;
            if (s_eSoundOutputType == SoundOutputMono || !bSpatial || s_bUseHardware3dPan) {
                fPan += 0.5f;
                fFade += 1.0f;
            } else {
                float fSoundAngle = Asura_Maths::ArcTangent(xToSound.x, xToSound.z);
                float fHeading = s_axSoundOrientation[iCamID].Heading();
                float fAngle = fSoundAngle - fHeading;
                if (fAngle < 0.0f)
                    fAngle += 6.2831855f;
                float fPanAngle;
                float fFadeAngle;
                if (fAngle > 4.712389f) {
                    fPanAngle = fAngle - 6.2831855f;
                    fFadeAngle = fAngle - 4.712389f;
                } else if (fAngle > 3.1415927f) {
                    fPanAngle = 3.1415927f - fAngle;
                    fFadeAngle = fAngle - 4.712389f;
                } else if (fAngle > 1.5707964f) {
                    fPanAngle = 3.1415927f - fAngle;
                    fFadeAngle = 1.5707964f - fAngle;
                } else {
                    fPanAngle = fAngle;
                    fFadeAngle = 1.5707964f - fAngle;
                }
                if (fDistance <= px3dData.m_xSphericalData.m_fInnerRange) {
                    fPanAngle *= fDistance / px3dData.m_xSphericalData.m_fInnerRange;
                    fFadeAngle *= fDistance / px3dData.m_xSphericalData.m_fInnerRange;
                }
                fPan += (fPanAngle + 1.5707964f) * 0.31830987f;
                fFade += (fFadeAngle + 1.5707964f) * 0.31830987f;
            }
        }
    }
    fVolume *= fSampleVolume;
    if (s_iNumSplitScreens) {
        float fScale = 1.0f / (float)s_iNumSplitScreens;
        fPan *= fScale;
        fFade *= fScale;
        fVolume *= fScale;
    }
    float fFinalVolume = px3dData.m_fMinVolume > fVolume ? px3dData.m_fMinVolume : fVolume;
    float fFinalPan = Asura_Maths::ClampToRange(fPan, 0.0f, 1.0f);
    float fFinalFade = Asura_Maths::ClampToRange(fFade, 0.0f, 1.0f);
    *pfVolume = fFinalVolume;
    *pfPan = fFinalPan;
    *pfFade = fFinalFade;
    return 0.0f != fFinalVolume;
}

#pragma auto_inline off
// Cuboid falloff: linear falloff per axis between the inner and outer ranges, smallest wins; nothing outside the
// outer ranges.
float Asura_Sound_System::GetCuboidVolumeFalloff(const Asura_Cuboid3dSoundData *pxCuboidData, const Asura_Vector_3 *pxPosition)
{
    Asura_Vector_3 absolute_relative_pos;
    Asura_Vector_3 falloff;
    for (int i = 0; i < 3; i++) {
        absolute_relative_pos[i] = Asura_Maths::Abs((*pxPosition)[i]);
        if (absolute_relative_pos[i] > pxCuboidData->m_xOuterRanges[i])
            return 0.0f;
        falloff[i] = GetLinearVolumeFalloff(pxCuboidData->m_xInnerRanges[i], pxCuboidData->m_xOuterRanges[i],
                                              absolute_relative_pos[i]);
    }
    if (falloff[1] < falloff[0])
        return falloff[2] < falloff[1] ? falloff[2] : falloff[1];
    return falloff[2] < falloff[0] ? falloff[2] : falloff[0];
}
#pragma auto_inline reset

// Streaming sound in a free slot, full volume; -1 when no slot is free or it can't be created.
int Asura_Sound_System::CreateStreamingSound(const char *szFilename, SoundGroup eSoundGroup)
{
    int iHandle;
    if (!s_pxStreamingSoundList->GetNewHandle(iHandle))
        return iHandle;
    if (!Platform_CreateStreamingSound(iHandle, szFilename, eSoundGroup)) {
        s_pxStreamingSoundList->ReleaseHandle(iHandle);
        return -1;
    }
    g_pxStreamInfo[iHandle].m_bPlaying = false;
    StreamingSoundSetVolume(iHandle, 1.0f);
    return iHandle;
}

void Asura_Sound_System::PlayStreamingSound(int iHandle, bool bLoop, bool bPaused)
{
    if (iHandle != -1) {
        Platform_PlayStreamingSound(iHandle, bLoop, bPaused);
        g_pxStreamInfo[iHandle].m_bPlaying = true;
    }
}

void Asura_Sound_System::PauseStreamingSound(int iHandle)
{
    if (iHandle != -1)
        Platform_PauseStreamingSound(iHandle);
}

void Asura_Sound_System::ResumeStreamingSound(int iHandle)
{
    if (iHandle != -1)
        Platform_ResumeStreamingSound(iHandle);
}

void Asura_Sound_System::StopStreamingSound(int iHandle)
{
    if (iHandle != -1) {
        Platform_StopStreamingSound(iHandle);
        g_pxStreamInfo[iHandle].m_bPlaying = false;
    }
}

void Asura_Sound_System::ReleaseStreamingSound(int iHandle)
{
    if (iHandle != -1) {
        Platform_ReleaseStreamingSound(iHandle);
        s_pxStreamingSoundList->ReleaseHandle(iHandle);
    }
}

bool Asura_Sound_System::StreamingSoundIsReady(int iHandle)
{
    if (iHandle == -1)
        return true;
    return Platform_StreamingSoundIsReady(iHandle);
}

void Asura_Sound_System::EnsureAllStreamingSoundsAreStopped()
{
    Asura_Tracking_Handle_List_Iterator xIt(s_pxStreamingSoundList);
    for (xIt.Begin(); !xIt.End(); xIt.Next())
        StopStreamingSound(xIt.GetCurrentHandle());
    Platform_EnsureAllStreamingSoundsAreStopped();
}

void Asura_Sound_System::StreamingSoundSetVolume(int iHandle, float fVolume)
{
    if (iHandle != -1) {
        fVolume *= 0.75f;
        if (fVolume > 1.0f)
            fVolume = 1.0f;
        Platform_SetStreamingSoundVolume(iHandle, fVolume);
    }
}

bool Asura_Sound_System::StreamingSoundIsFinished(int iHandle)
{
    if (iHandle == -1)
        return false;
    return Platform_StreamingSoundIsFinished(iHandle);
}

float Asura_Sound_System::GetStreamingSoundPosition(int iHandle)
{
    if (iHandle == -1)
        return 0.0f;
    return Platform_GetStreamingSoundPosition(iHandle);
}

float Asura_Sound_System::GetStreamingSoundLength(int iHandle)
{
    if (iHandle == -1)
        return 0.0f;
    return Platform_GetStreamingSoundLength(iHandle);
}

// The properties of a loaded sound ID (none when it is not loaded).
Asura_SoundProperties *Asura_Sound_System::GetSoundPropertiesByID(const Asura_Sound_ID eSoundID)
{
    int iLoadedSoundIndex = -1;
    if (FindSoundIDInHandler(eSoundID, iLoadedSoundIndex))
        return GetSoundPropertiesByIndex(iLoadedSoundIndex);
    return 0;
}
