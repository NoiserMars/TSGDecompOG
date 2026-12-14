#ifndef ASURA_STREAMINGBACKGROUNDSOUND_SYSTEM_H
#define ASURA_STREAMINGBACKGROUNDSOUND_SYSTEM_H

// Streaming background-sound system, its sounds and its flags message.
#include "Asura_StringView.h"
#include "Asura_Bounding_Box.h"
#include "Asura_StreamValueViews.h"

class Asura_Message;
class Asura_AABB_Tree;

// Sound played where no streaming background sound's volume applies.
class Asura_DefaultStreamingBackgroundSound {
public:
    Asura_String m_xFilename;                   // 0x00
    unsigned int m_uFilenameHash;               // 0x0C
    float m_fVolume;                            // 0x10
    unsigned int m_uMixer;                      // 0x14
};
typedef char AsuraDefaultStreamingBackgroundSoundSize[sizeof(Asura_DefaultStreamingBackgroundSound) == 24 ? 1 : -1];

// Streaming background sound: file to stream, volume, and the boxes it plays in.
class Asura_StreamingBackgroundSound {
public:
    float GetVolumeWeighting(const Asura_Vector_3 &xPosition) const;
    bool IsActive() const { return m_uFlags & 1; }
    bool IsSphere() const { return (m_uFlags & 2) != 0; }
    inline bool Contains(const Asura_Vector_3 &xPosition) const;
    Asura_String m_xFilename;                   // 0x00
    unsigned int m_uFilenameHash;               // 0x0C
    float m_fVolume;                            // 0x10
    Asura_Bounding_Box m_xInnerBox;             // 0x14
    Asura_Bounding_Box m_xOuterBox;             // 0x2C
    Asura_Quat m_xOrient;                       // 0x44
    float m_fInnerRadius;                       // 0x54
    float m_fOuterRadius;                       // 0x58
    Asura_Vector_3 m_xPosition;                 // 0x5C
    unsigned int m_uMixer;                      // 0x68
    unsigned int m_uFlags;                      // 0x6C bit 0 set while the sound is active
    unsigned int m_uID;                         // 0x70
    unsigned int m_uGuid;                       // 0x74
};
typedef char AsuraStreamingBackgroundSoundSize[sizeof(Asura_StreamingBackgroundSound) == 120 ? 1 : -1];

// Is a position inside the sound's outer volume? The sphere, or the outer box (rotated by the orientation about
// its centre).
inline bool Asura_StreamingBackgroundSound::Contains(const Asura_Vector_3 &xPos) const
{
    if (IsSphere()) {
        return (xPos - m_xPosition).MagnitudeSquared() <= m_fOuterRadius * m_fOuterRadius;
    }
    if (m_xOrient.w != 1.0f) {
        Asura_Vector_3 xCentre = m_xOuterBox.CalculateCentre();
        Asura_Vector_3 xRelative = xPos - xCentre;
        Asura_Quat xOrientInverse = m_xOrient;
        xOrientInverse.x = -xOrientInverse.x;
        xOrientInverse.y = -xOrientInverse.y;
        xOrientInverse.z = -xOrientInverse.z;
        xOrientInverse.RotateVector(xRelative, xRelative);
        Asura_Vector_3 xRotatedPosition = xRelative + xCentre;
        return m_xOuterBox.Contains(xRotatedPosition);
    }
    return m_xOuterBox.Contains(xPos);
}

// Streaming-background-sound flags message. The sound with ID m_uSoundID has the m_uFlagsToSet bits of its flags
// replaced by those of m_uFlags (mask 1 with 1 or 0 switches a sound on or off).
class Asura_Message_StreamingBackgroundSoundFlags {
public:
    unsigned int m_uFlagsToSet;                 // 0x00
    unsigned int m_uFlags;                      // 0x04
    unsigned int m_uSoundID;                    // 0x08
};
typedef char AsuraMessageStreamingBackgroundSoundFlagsSize[sizeof(Asura_Message_StreamingBackgroundSoundFlags) == 12 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Plays the streaming background sounds (picked by testing a tree of their volumes) and fades between them.
//-----------------------------------------------------------------------------
class Asura_StreamingBackgroundSound_System {
    friend class Asura_Chunk_StreamingBackgroundSound;
    friend class Asura_Chunk_StreamingBackgroundSound_InGame;
    static char *Platform_ConvertFilename(const char *filename);
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Unpause();
    static void Pause();
    static void Update();
private:
    static void TestVolumeTree();
    static bool VolumeTreeCallback(unsigned short usIndex);
public:
    static void PlaySound(int iIndex);
    static void StopAll();
    static void NotifyMusicStarting(bool bCrossFade);
    static int GenerateID() { return s_uNextID++; }
    // Sound with this ID, or null.
    static Asura_StreamingBackgroundSound *GetSoundByID(unsigned int uID)
    {
        for (int i = 0; i < s_iNumberOfSounds; ++i) {
            if (uID == s_pxSounds[i].m_uID) {
                return &s_pxSounds[i];
            }
        }
        return 0;
    }
    static void HandleMessage(const Asura_Message *pxMessage);

private:
    static Asura_DefaultStreamingBackgroundSound s_xDefaultSound;
    static unsigned int s_uNextID;
    static int s_iNumberOfSounds;
    static Asura_StreamingBackgroundSound *s_pxSounds;
    static Asura_AABB_Tree *s_pxVolumeTree;
    static unsigned int s_uFlags;
    static float s_fFadeTimer;
    static bool s_bFadeOut;
};

#endif
