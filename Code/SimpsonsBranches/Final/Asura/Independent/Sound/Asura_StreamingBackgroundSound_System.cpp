// Streaming background sounds. A sound streams its file while the camera is inside its volume: a sphere, or a box
// (possibly rotated) with an inner box at full volume and an outer box it fades out across. Where no volume applies
// the default sound plays. Two can play at once so one can fade into the next. Stopped by music that needs the
// streaming handles, a cutscene soundtrack, or disabled phonons.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_StreamingBackgroundSound_System.h"
#include "Asura_AABB_Tree.h"
#include "Asura_Camera.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Handle.h"
#include "Asura_Maths.h"
#include "Asura_Message.h"
#include "Asura_Music_System.h"
#include "Asura_Phonon_System.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Sound_Mixer.h"
#include "Asura_Sound_System.h"
#include "Asura_Timers.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_DefaultStreamingBackgroundSound Asura_StreamingBackgroundSound_System::s_xDefaultSound;
unsigned int Asura_StreamingBackgroundSound_System::s_uNextID = 1;
int Asura_StreamingBackgroundSound_System::s_iNumberOfSounds;
Asura_StreamingBackgroundSound *Asura_StreamingBackgroundSound_System::s_pxSounds;
Asura_AABB_Tree *Asura_StreamingBackgroundSound_System::s_pxVolumeTree;
unsigned int Asura_StreamingBackgroundSound_System::s_uFlags;
float Asura_StreamingBackgroundSound_System::s_fFadeTimer;
bool Asura_StreamingBackgroundSound_System::s_bFadeOut;

// A sound the volume test found and its weighting; index -2 is the default sound.
struct FoundBackgroundSound {
    int m_iIndex;
    float m_fWeight;
    unsigned int m_uFilenameHash;
};

// A playing sound: its index (-1 none, -2 the default sound), its streaming handle and its volume and fade-in.
struct ActiveBackgroundSound {
    int m_iIndex;
    unsigned int m_uFilenameHash;
    unsigned int m_uMixer;
    int m_iSoundHandle;
    float m_fVolume;
    float m_fFadeInTimer;
};

// Test position (the camera), what the last test found, and what's playing.
static Asura_Vector_3 g_xTestPosition;
static FoundBackgroundSound g_axFoundSound[2];
static ActiveBackgroundSound g_axActiveSound[2];

// The number of streaming handles in use.
inline int Asura_Handle_List::GetNumberOfActiveHandles() const
{
    return Position;
}

void Asura_StreamingBackgroundSound_System::Initialise()
{
    s_xDefaultSound.m_xFilename.Clear();
    s_xDefaultSound.m_uFilenameHash = 0;
    s_xDefaultSound.m_fVolume = 1.0f;
    s_xDefaultSound.m_uMixer = 0;
    for (int i = 0; i < 2; ++i) {
        g_axActiveSound[i].m_iIndex = -1;
        g_axActiveSound[i].m_iSoundHandle = -1;
        g_axActiveSound[i].m_uFilenameHash = 0;
    }
    s_uFlags = 0;
    s_fFadeTimer = 0.0f;
    s_bFadeOut = false;
}

// Reset inlines Shutdown as well as Initialise.
#pragma inline_max_auto_size(20)
void Asura_StreamingBackgroundSound_System::Shutdown()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STREAMING_BACKGROUND_SOUND);
    for (int i = 0; i < 2; ++i) {
        if (g_axActiveSound[i].m_iSoundHandle != -1) {
            Asura_Sound_System::ReleaseStreamingSound(g_axActiveSound[i].m_iSoundHandle);
            g_axActiveSound[i].m_iSoundHandle = -1;
        }
        g_axActiveSound[i].m_iIndex = -1;
        g_axActiveSound[i].m_uFilenameHash = 0;
    }
    if (s_pxSounds) {
        delete[] s_pxSounds;
    }
    s_pxSounds = 0;
    s_iNumberOfSounds = 0;
    delete s_pxVolumeTree;
    s_pxVolumeTree = 0;
    Asura_ResourceAllocator::PopResource();
}

#pragma inline_max_auto_size reset
void Asura_StreamingBackgroundSound_System::Reset()
{
    Shutdown();
    Initialise();
}

void Asura_StreamingBackgroundSound_System::Unpause()
{
    for (int i = 0; i < 2; ++i) {
        if (g_axActiveSound[i].m_iSoundHandle != -1) {
            Asura_Sound_System::ResumeStreamingSound(g_axActiveSound[i].m_iSoundHandle);
        }
    }
}

void Asura_StreamingBackgroundSound_System::Pause()
{
    for (int i = 0; i < 2; ++i) {
        if (g_axActiveSound[i].m_iSoundHandle != -1) {
            Asura_Sound_System::PauseStreamingSound(g_axActiveSound[i].m_iSoundHandle);
        }
    }
}

void Asura_StreamingBackgroundSound_System::Update()
{
    Asura_DefaultStreamingBackgroundSound *pxDefaultSound = &s_xDefaultSound;
    if (pxDefaultSound->m_xFilename.IsNull() && !s_iNumberOfSounds) {
        return;
    }

    bool bDisabled = false;
    if (Asura_Phonon_System::s_bDisablePhonons) {
        bDisabled = true;
    }
    if (Asura_Cutscene_System::s_bPlayingSoundTrack) {
        bDisabled = true;
    }
    if (bDisabled) {
        StopAll();
        return;
    }

    Asura_Camera::SetCameraIndex(0);
    g_xTestPosition = Asura_Camera::GetPosition();

    if (!s_bFadeOut) {
        if ((s_uFlags & 1) && Asura_Music_System::GetNumberOfSoundHandlesUsed()) {
            StopAll();
        } else {
            // Retest the volumes when a playing sound has left its volume or been switched off, or every quarter of a second.
            bool bAnyStopped = false;
            for (int i = 0; i < 2; ++i) {
                int iIndex = g_axActiveSound[i].m_iIndex;
                if (iIndex >= 0) {
                    Asura_StreamingBackgroundSound *pxSound = &s_pxSounds[iIndex];
                    if (!pxSound->Contains(g_xTestPosition)) {
                        bAnyStopped = true;
                    }
                    if (!pxSound->IsActive()) {
                        bAnyStopped = true;
                    }
                }
            }
            static float s_fTimer;
            s_fTimer -= Asura_Timers::GetFrameTime();
            if (bAnyStopped || s_fTimer < 0.0f) {
                TestVolumeTree();
                s_fTimer = 0.25f;
            }
        }
    }

    // Set each playing sound's volume from its weighting, the other sound's and the fades.
    for (int i = 0; i < 2; ++i) {
        if (g_axActiveSound[i].m_iIndex != -1) {
            float fVolume;
            if (g_axActiveSound[i].m_iIndex == -2) {
                int iIndex2 = g_axActiveSound[1 - i].m_iIndex;
                float fOtherWeight =
                    iIndex2 >= 0 ? 1.0f - s_pxSounds[iIndex2].GetVolumeWeighting(g_xTestPosition) : 1.0f;
                fVolume = fOtherWeight * pxDefaultSound->m_fVolume;
            } else {
                int iIndex = g_axActiveSound[i].m_iIndex;
                float fWeight = s_pxSounds[iIndex].GetVolumeWeighting(g_xTestPosition);
                fVolume = fWeight * s_pxSounds[iIndex].m_fVolume;
                if (pxDefaultSound->m_uFilenameHash == g_axActiveSound[i].m_uFilenameHash &&
                    g_axActiveSound[1 - i].m_iIndex < 0) {
                    fVolume += (1.0f - fWeight) * pxDefaultSound->m_fVolume;
                }
                int iIndex2 = g_axActiveSound[1 - i].m_iIndex;
                if (iIndex2 >= 0 && !g_axActiveSound[1 - i].m_uFilenameHash) {
                    float fOtherWeight = s_pxSounds[iIndex2].GetVolumeWeighting(g_xTestPosition);
                    fVolume *= 1.0f - fOtherWeight;
                }
            }
            if (g_axActiveSound[i].m_fFadeInTimer > 0.0f) {
                fVolume *= (0.5f - g_axActiveSound[i].m_fFadeInTimer) / 0.5f;
                g_axActiveSound[i].m_fFadeInTimer -= Asura_Timers::GetFrameTime();
            }
            if (s_bFadeOut) {
                fVolume *= s_fFadeTimer / 0.5f;
            }
            unsigned int uMixer = g_axActiveSound[i].m_iIndex < 0 ? s_xDefaultSound.m_uMixer
                                                                : s_pxSounds[g_axActiveSound[i].m_iIndex].m_uMixer;
            if (!uMixer) {
                uMixer = 0x248fd6c2;
            }
            fVolume *= Asura_Sound_Mixer_System::GetMixerVolume(Asura_Sound_Mixer_System::FindChannelInternal(uMixer));
            if (fVolume != g_axActiveSound[i].m_fVolume && g_axActiveSound[i].m_iSoundHandle != -1) {
                g_axActiveSound[i].m_fVolume = fVolume;
                Asura_Sound_System::StreamingSoundSetVolume(g_axActiveSound[i].m_iSoundHandle, fVolume);
            }
        }
    }

    if (s_bFadeOut && s_fFadeTimer > 0.0f) {
        s_fFadeTimer -= Asura_Timers::GetFrameTime();
        if (s_fFadeTimer <= 0.0f) {
            StopAll();
        }
    }
}

// Finds the two strongest sounds at the test position (the default sound counts as found), stops any playing sound
// that was not found and plays the ones found.
void Asura_StreamingBackgroundSound_System::TestVolumeTree()
{
    g_axFoundSound[0].m_iIndex = -1;
    g_axFoundSound[1].m_iIndex = -1;
    if (!s_xDefaultSound.m_xFilename.IsNull()) {
        g_axFoundSound[0].m_iIndex = -2;
        g_axFoundSound[0].m_fWeight = 0.0f;
        g_axFoundSound[0].m_uFilenameHash = s_xDefaultSound.m_uFilenameHash;
    }
    if (s_pxVolumeTree) {
        Asura_Bounding_Box xTestBox;
        xTestBox.MinX = xTestBox.MaxX = g_xTestPosition.x;
        xTestBox.MinY = xTestBox.MaxY = g_xTestPosition.y;
        xTestBox.MinZ = xTestBox.MaxZ = g_xTestPosition.z;
        s_pxVolumeTree->TestTree(xTestBox, VolumeTreeCallback);
    }
    for (int i = 0; i < 2; ++i) {
        if (g_axActiveSound[i].m_iIndex != -1) {
            bool bStop = true;
            for (int j = 0; j < 2; ++j) {
                if (g_axFoundSound[j].m_iIndex != -1 &&
                    g_axFoundSound[j].m_uFilenameHash == g_axActiveSound[i].m_uFilenameHash) {
                    bStop = false;
                    break;
                }
            }
            if (bStop) {
                if (g_axActiveSound[i].m_iSoundHandle != -1) {
                    Asura_Sound_System::ReleaseStreamingSound(g_axActiveSound[i].m_iSoundHandle);
                    g_axActiveSound[i].m_iSoundHandle = -1;
                }
                g_axActiveSound[i].m_iIndex = -1;
                g_axActiveSound[i].m_uFilenameHash = 0;
            }
        }
    }
    for (int i = 0; i < 2; ++i) {
        if (g_axFoundSound[i].m_iIndex != -1) {
            PlaySound(g_axFoundSound[i].m_iIndex);
        }
    }
}

// Keeps the strongest weighting per file, and the two strongest files.
bool Asura_StreamingBackgroundSound_System::VolumeTreeCallback(unsigned short usIndex)
{
    if (usIndex >= s_iNumberOfSounds) {
        return true;
    }
    Asura_StreamingBackgroundSound *pxSound = &s_pxSounds[usIndex];
    if (!pxSound->IsActive()) {
        return true;
    }
    float fWeight = pxSound->GetVolumeWeighting(g_xTestPosition);
    if (fWeight <= 0.0f) {
        return true;
    }
    for (int iSlot = 0; iSlot < 2; ++iSlot) {
        if (g_axFoundSound[iSlot].m_iIndex != -1 && pxSound->m_uFilenameHash == g_axFoundSound[iSlot].m_uFilenameHash) {
            if (fWeight > g_axFoundSound[iSlot].m_fWeight) {
                g_axFoundSound[iSlot].m_iIndex = usIndex;
                g_axFoundSound[iSlot].m_fWeight = fWeight;
            }
            return true;
        }
    }
    for (int iSlot = 0; iSlot < 2; ++iSlot) {
        if (g_axFoundSound[iSlot].m_iIndex == -1 || fWeight > g_axFoundSound[iSlot].m_fWeight) {
            if (iSlot == 0) {
                g_axFoundSound[1] = g_axFoundSound[0];
            }
            g_axFoundSound[iSlot].m_iIndex = usIndex;
            g_axFoundSound[iSlot].m_uFilenameHash = pxSound->m_uFilenameHash;
            g_axFoundSound[iSlot].m_fWeight = fWeight;
            break;
        }
    }
    return true;
}

// Plays a sound (-2 the default sound) in a free slot, unless its file is already playing.
void Asura_StreamingBackgroundSound_System::PlaySound(int iIndex)
{
    unsigned int uHashID = iIndex < 0 ? s_xDefaultSound.m_uFilenameHash : s_pxSounds[iIndex].m_uFilenameHash;
    int iFreeSlot = -1;
    for (int i = 0; i < 2; ++i) {
        if (uHashID == g_axActiveSound[i].m_uFilenameHash) {
            g_axActiveSound[i].m_iIndex = iIndex;
            return;
        }
        if (g_axActiveSound[i].m_iIndex == -1 && iFreeSlot == -1) {
            iFreeSlot = i;
        }
    }
    if (iFreeSlot == -1) {
        return;
    }
    const char *pszSoundName =
        iIndex < 0 ? s_xDefaultSound.m_xFilename.GetString() : s_pxSounds[iIndex].m_xFilename.GetString();
    if (pszSoundName) {
        pszSoundName = Platform_ConvertFilename(pszSoundName);
    }
    g_axActiveSound[iFreeSlot].m_iIndex = iIndex;
    g_axActiveSound[iFreeSlot].m_fVolume = 1.0f;
    g_axActiveSound[iFreeSlot].m_uFilenameHash = uHashID;
    g_axActiveSound[iFreeSlot].m_fFadeInTimer = 0.5f;
    if (pszSoundName) {
        g_axActiveSound[iFreeSlot].m_iSoundHandle =
            Asura_Sound_System::CreateStreamingSound(pszSoundName, Asura_Sound_System::SoundGroup_SoundFX);
        if (g_axActiveSound[iFreeSlot].m_iSoundHandle != -1) {
            Asura_Sound_System::PlayStreamingSound(g_axActiveSound[iFreeSlot].m_iSoundHandle, true, false);
            Asura_Sound_System::StreamingSoundSetVolume(g_axActiveSound[iFreeSlot].m_iSoundHandle,
                                                        g_axActiveSound[iFreeSlot].m_fVolume);
        }
    }
}

void Asura_StreamingBackgroundSound_System::StopAll()
{
    for (int i = 0; i < 2; ++i) {
        if (g_axActiveSound[i].m_iSoundHandle != -1) {
            Asura_Sound_System::ReleaseStreamingSound(g_axActiveSound[i].m_iSoundHandle);
            g_axActiveSound[i].m_iSoundHandle = -1;
        }
        g_axActiveSound[i].m_iIndex = -1;
        g_axActiveSound[i].m_uFilenameHash = 0;
    }
    s_bFadeOut = false;
    s_fFadeTimer = 0.0f;
}

// Music starting may need a streaming handle. All taken -> one playing sound is stopped (the quieter of two); the
// sounds fade out if flagged to.
void Asura_StreamingBackgroundSound_System::NotifyMusicStarting(bool bCrossFade)
{
    int iActiveSounds = 0;
    for (int i = 0; i < 2; ++i) {
        if (g_axActiveSound[i].m_iSoundHandle != -1) {
            ++iActiveSounds;
        }
    }
    if (!iActiveSounds) {
        return;
    }
    bool bMusicSystemNeedsAnotherHandle = true;
    if (bCrossFade && Asura_Music_System::GetNumberOfSoundHandlesUsed() == 2) {
        bMusicSystemNeedsAnotherHandle = false;
    } else if (Asura_Music_System::GetNumberOfSoundHandlesUsed()) {
        bMusicSystemNeedsAnotherHandle = false;
    }
    if (bMusicSystemNeedsAnotherHandle) {
        int iMaxStreamingSounds = Asura_Sound_System::Platform_GetMaxStreamingSounds();
        int iUsed = Asura_Sound_System::s_pxStreamingSoundList->GetNumberOfActiveHandles();
        if (iMaxStreamingSounds == iUsed) {
        if (iActiveSounds == 1) {
            StopAll();
            return;
        }
        if (g_axActiveSound[0].m_fVolume < g_axActiveSound[1].m_fVolume) {
            if (g_axActiveSound[0].m_iSoundHandle != -1) {
                Asura_Sound_System::ReleaseStreamingSound(g_axActiveSound[0].m_iSoundHandle);
                g_axActiveSound[0].m_iSoundHandle = -1;
            }
            g_axActiveSound[0].m_iIndex = -1;
            g_axActiveSound[0].m_uFilenameHash = 0;
        } else {
            if (g_axActiveSound[1].m_iSoundHandle != -1) {
                Asura_Sound_System::ReleaseStreamingSound(g_axActiveSound[1].m_iSoundHandle);
                g_axActiveSound[1].m_iSoundHandle = -1;
            }
            g_axActiveSound[1].m_iIndex = -1;
            g_axActiveSound[1].m_uFilenameHash = 0;
        }
        }
    }
    if ((s_uFlags & 1) && !s_bFadeOut) {
        s_fFadeTimer = 0.5f;
        s_bFadeOut = true;
    }
}

// The flags message: replaces the masked flag bits of the sound with that ID.
void Asura_StreamingBackgroundSound_System::HandleMessage(const Asura_Message *pxMessage)
{
    if ((int)pxMessage->GetMsgID() != ASURA_MSG_STREAMINGBACKGROUNDSOUND_FLAGS) {
        return;
    }
    const Asura_Message_StreamingBackgroundSoundFlags *pxData =
        (const Asura_Message_StreamingBackgroundSoundFlags *)pxMessage->GetData();
    Asura_StreamingBackgroundSound *pxSound = GetSoundByID(pxData->m_uSoundID);
    if (pxSound) {
        pxSound->m_uFlags &= ~pxData->m_uFlagsToSet;
        pxSound->m_uFlags |= pxData->m_uFlags & pxData->m_uFlagsToSet;
    }
}

// Weighting at a position. Sphere: fades between inner and outer radius. Box (rotated by the sound's orientation
// about its centre): full inside the inner box, fading to nothing across the outer one.
float Asura_StreamingBackgroundSound::GetVolumeWeighting(const Asura_Vector_3 &xPosition) const
{
    if (IsSphere()) {
        float fDistance = (xPosition - m_xPosition).Magnitude();
        if (fDistance <= m_fInnerRadius) {
            return 1.0f;
        }
        if (fDistance > m_fOuterRadius) {
            return 0.0f;
        }
        return Asura_Maths::ClampToRange((m_fOuterRadius - fDistance) / (m_fOuterRadius - m_fInnerRadius), 0.0f, 1.0f);
    }
    Asura_Vector_3 xRotatedPosition = xPosition;
    if (m_xOrient.w != 1.0f) {
        Asura_Vector_3 xCentre = m_xOuterBox.CalculateCentre();
        Asura_Vector_3 xRelative = xPosition - xCentre;
        Asura_Quat xOrientInverse = m_xOrient;
        xOrientInverse.x = -xOrientInverse.x;
        xOrientInverse.y = -xOrientInverse.y;
        xOrientInverse.z = -xOrientInverse.z;
        xOrientInverse.RotateVector(xRelative, xRelative);
        xRotatedPosition = xRelative + xCentre;
    }
    if (m_xInnerBox.Contains(xRotatedPosition)) {
        return 1.0f;
    }
    if (!m_xOuterBox.Contains(xRotatedPosition)) {
        return 0.0f;
    }
    float fVolume = 1.0f;
    if (xRotatedPosition.x > m_xInnerBox.MaxX) {
        fVolume *= (m_xOuterBox.MaxX - xRotatedPosition.x) / (m_xOuterBox.MaxX - m_xInnerBox.MaxX);
    } else if (xRotatedPosition.x < m_xInnerBox.MinX) {
        fVolume *= (m_xOuterBox.MinX - xRotatedPosition.x) / (m_xOuterBox.MinX - m_xInnerBox.MinX);
    }
    if (xRotatedPosition.y > m_xInnerBox.MaxY) {
        fVolume *= (m_xOuterBox.MaxY - xRotatedPosition.y) / (m_xOuterBox.MaxY - m_xInnerBox.MaxY);
    } else if (xRotatedPosition.y < m_xInnerBox.MinY) {
        fVolume *= (m_xOuterBox.MinY - xRotatedPosition.y) / (m_xOuterBox.MinY - m_xInnerBox.MinY);
    }
    if (xRotatedPosition.z > m_xInnerBox.MaxZ) {
        fVolume *= (m_xOuterBox.MaxZ - xRotatedPosition.z) / (m_xOuterBox.MaxZ - m_xInnerBox.MaxZ);
    } else if (xRotatedPosition.z < m_xInnerBox.MinZ) {
        fVolume *= (m_xOuterBox.MinZ - xRotatedPosition.z) / (m_xOuterBox.MinZ - m_xInnerBox.MinZ);
    }
    return fVolume;
}
