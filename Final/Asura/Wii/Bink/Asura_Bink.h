#ifndef ASURA_BINK_H
#define ASURA_BINK_H

// Wii Bink player. Streams and plays Bink movies with their sound; also full-screen FMVs.
#include "Asura_Sound_System.h"
#include "Asura_WiiThreadTypes.h"
#include "RVL_DVD.h"

struct BINK;

// Movie queued for the open thread. Disc file, handle once opened, an opened flag and a released-meanwhile flag, all
// guarded by its own mutex.
class Asura_Wii_Bink_Open_Task {
public:
    Asura_Wii_Bink_Open_Task() : m_pxBinkHandle(0), m_bCancelled(false), m_bOpened(false) {}
    ~Asura_Wii_Bink_Open_Task() {}

    BINK *m_pxBinkHandle;                           // 0x00
    DVDFileInfo m_xFileInfo;                        // 0x04
    Asura_Mutex m_xMutex;                           // 0x40
    bool m_bCancelled;                          // 0x60 the movie was released before it opened
    bool m_bOpened;                             // 0x61 the open has finished
};
typedef char AsuraWiiBinkOpenTaskSize[sizeof(Asura_Wii_Bink_Open_Task) == 100 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: One Bink movie.
//-----------------------------------------------------------------------------
// Handle, volume, length, sound group; flags for looping, finishing, and starting playback once the background open
// of the file is done.
class Asura_Wii_Bink {
public:
    // On-screen movie layout. Size callback: first flag set -> rectangle left alone; otherwise widens or narrows the
    // displayed width or height around the screen centre. Only the fields it uses are known.
    struct Movie_Render_Params {
        bool m_bWideScreen;                     // 0x00 keep the rectangle (set on a 16:9 display)
        float m_fMovieWidth;                    // 0x04 the movie width
        float m_fMovieHeight;                   // 0x08 the movie height
        float m_fMovieX;                        // 0x0C half of (screen width - movie width)
        float m_fMovieY;                        // 0x10 half of (screen height - movie height)
        float m_fFrameWidth;                    // 0x14
        float m_fFrameHeight;                   // 0x18
        float m_fDisplayLeft;                   // 0x1C
        float m_fDisplayTop;                    // 0x20
        float m_fDisplayWidth;                  // 0x24
        float m_fDisplayHeight;                 // 0x28
    };

    Asura_Wii_Bink()
        : m_pxBinkHandle(0), m_fVolume(0.0f), m_fLength(0.0f), m_eSoundGroup(Asura_Sound_System::SoundGroup_SoundFX),
          m_uBinkFlags(0), m_pxOpenTask(0)
    {
    }

    static void Initialise();
    void Update();
    bool Create(const char *pcFilename);
    bool CreateFromResource(int iEntryNum, int iOffset);
    void Play(bool bLooping);
    void Stop();
    void Release();
    void Pause();
    void Resume();
    void SetVolume(float fVolume);
    // Plays a full-screen movie, optionally skippable, with callbacks for the picture size and the subtitles.
    static int PlayFMV(const char *pcFileName, unsigned int uTrackNo, bool bSkippable,
                        void (*pfnVideoSizeCallback)(Movie_Render_Params &),
                        void (*pfnSubtitleCallback)(float));
    void UpdateVolume();
    float GetLength();
    float GetPosition();
    bool IsFinished();

    static void *OpenThreadFunc(void *);

    static bool s_bInitialised;
    static Asura_Wii_Bink_Open_Task s_axOpenQueue[8];
    static unsigned int s_uQueueHead;
    static unsigned int s_uQueueTail;
    static OSThread s_xOpenThread;
    static char s_acOpenThreadStack[8192];
    static Asura_Mutex s_xQueueMutex;

    BINK *m_pxBinkHandle;                           // 0x00
    DVDFileInfo m_xFileInfo;                        // 0x04
    float m_fVolume;                            // 0x40
    float m_fLength;                            // 0x44
    Asura_Sound_System::SoundGroup m_eSoundGroup;   // 0x48
    unsigned char m_aucUnused4C[44];            // 0x4C
    union {
        unsigned int m_uBinkFlags;                  // 0x78
        struct {
            unsigned int m_bLooping : 1;            // the movie loops
            unsigned int m_bFinished : 1;           // playback has ended
            unsigned int m_bPlayWhenOpened : 1;     // start playing once the open task finishes
        };
    };
    Asura_Wii_Bink_Open_Task *m_pxOpenTask;     // 0x7C the pending background open, if any
};
typedef char AsuraWiiBinkSize[sizeof(Asura_Wii_Bink) == 128 ? 1 : -1];
// Layout checks
typedef char MovieRenderParamsLeft[(unsigned int)&((Asura_Wii_Bink::Movie_Render_Params *)0)->m_fDisplayLeft == 0x1c ? 1 : -1];
typedef char MovieRenderParamsHeight[(unsigned int)&((Asura_Wii_Bink::Movie_Render_Params *)0)->m_fDisplayHeight == 0x28 ? 1 : -1];

#endif
