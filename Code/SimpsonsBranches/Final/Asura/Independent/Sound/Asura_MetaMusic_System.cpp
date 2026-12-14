// Meta-music. Plays the level's music tracks: intro, looping ambient / tension / action states, transitions between
// them, outros. Track changes queue (up to eight entries); the next entry starts when the current file reaches its
// transition point (on a beat, or before the file's end).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_MetaMusic_System.h"
#include "Asura_Chunk_MetaMusic.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Music_System.h"
#include "Asura_Message.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Hash.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_MetaMusic_Handler Asura_MetaMusic_System::s_xHandler;
Asura_MetaMusic_TrackIndex Asura_MetaMusic_System::s_xCurrentTrack;
Asura_MetaMusic_TrackIndex Asura_MetaMusic_System::s_xLastTrackRequested;
Asura_MetaMusicState Asura_MetaMusic_System::s_eCurrentState;
unsigned int Asura_MetaMusic_System::s_uCurrentFilenameHash;
float Asura_MetaMusic_System::s_fIdleTimer;
float Asura_MetaMusic_System::s_fTransitionPosition;
float Asura_MetaMusic_System::s_fPreviousPosition;
int Asura_MetaMusic_System::s_iQueuePosition;
int Asura_MetaMusic_System::s_iQueueLength;
Asura_MetaMusic_QueueEntry Asura_MetaMusic_System::s_axQueue[8];
int Asura_MetaMusic_System::s_iPauseCount;
bool Asura_MetaMusic_System::s_bPausedMusicSystem;

// Whether a string is unset or empty.
static inline bool IsBlank(const Asura_String &xString)
{
    if (!xString.GetString())
        return true;
    return xString.GetString()[0] == 0;
}

// Frees the tracks.
inline void Asura_MetaMusic_Handler::Reset()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_META_MUSIC);
    if (m_pxMusicTracks)
    {
        delete[] m_pxMusicTracks;
        m_pxMusicTracks = 0;
    }
    m_pxMusicTracks = 0;
    m_iNumberOfMusicTracks = 0;
    Asura_ResourceAllocator::PopResource();
}

// Track index for a name hash, or a null index.
inline Asura_MetaMusic_TrackIndex Asura_MetaMusic_Handler::GetTrackIndexFromHash(unsigned int uHash) const
{
    for (int i = 0; i < m_iNumberOfMusicTracks; i++)
    {
        if (m_pxMusicTracks[i].m_uNameHash == uHash)
            return Asura_MetaMusic_TrackIndex(i);
    }
    return Asura_MetaMusic_TrackIndex(-1);
}

// Track for an index, if it belongs to this handler and is in range.
inline const Asura_MetaMusic *Asura_MetaMusic_Handler::GetTrack(const Asura_MetaMusic_TrackIndex &xTrackIndex) const
{
    if (xTrackIndex.GetHandlerHash() != m_uZoneHashID)
        return 0;
    int iTrack = xTrackIndex.GetTrack();
    if (iTrack >= 0 && iTrack < m_iNumberOfMusicTracks)
        return &m_pxMusicTracks[iTrack];
    return 0;
}

// Shortens the queue to at most iLength entries.
inline void Asura_MetaMusic_System::ClearQueue(int iLength)
{
    int iNewLength = s_iQueueLength;
    if (iLength < iNewLength)
        iNewLength = iLength;
    s_iQueueLength = iNewLength;
    if (!s_iQueueLength)
        s_fTransitionPosition = -1.0f;
}

// Empties the queue.
inline void Asura_MetaMusic_System::ClearQueue()
{
    s_iQueueLength = (0 < s_iQueueLength) ? 0 : s_iQueueLength;
    if (!s_iQueueLength)
        s_fTransitionPosition = -1.0f;
}

inline Asura_MetaMusic_QueueEntry *Asura_MetaMusic_System::GetFromQueue(int iPosition)
{
    return &s_axQueue[(s_iQueuePosition + iPosition) % 8];
}

inline void Asura_MetaMusic_System::AddToQueue(const Asura_MetaMusic_TrackIndex &xTrackIndex, Asura_MetaMusicState eState,
                                               bool bImmediate)
{
    if (s_iQueueLength < 8)
    {
        Asura_MetaMusic_QueueEntry *pxEntry = GetFromQueue(s_iQueueLength);
        pxEntry->m_xTrackIndex = xTrackIndex;
        s_iQueueLength++;
        pxEntry->m_eState = eState;
        pxEntry->m_bImmediate = bImmediate;
    }
}

inline void Asura_MetaMusic_System::AddToStartOfQueue(const Asura_MetaMusic_TrackIndex &xTrackIndex,
                                                      Asura_MetaMusicState eState, bool bImmediate)
{
    if (s_iQueueLength < 8)
    {
        s_iQueuePosition = (s_iQueuePosition + 7) % 8;
        Asura_MetaMusic_QueueEntry *pxEntry = GetFromQueue(0);
        pxEntry->m_xTrackIndex = xTrackIndex;
        pxEntry->m_eState = eState;
        pxEntry->m_bImmediate = bImmediate;
        s_iQueueLength++;
    }
}

inline Asura_MetaMusic_Handler *Asura_MetaMusic_System::GetCurrentHandler()
{
    return &s_xHandler;
}

inline const Asura_MetaMusic *Asura_MetaMusic_System::GetTrack(const Asura_MetaMusic_TrackIndex &xTrackIndex)
{
    const Asura_MetaMusic_Handler *pxHandler = GetCurrentHandler();
    if (pxHandler)
        return pxHandler->GetTrack(xTrackIndex);
    return 0;
}

inline bool Asura_MetaMusic_System::IsLoopingState(Asura_MetaMusicState eState)
{
    return eState == ASURA_METAMUSIC_AMBIENT ||
           eState == ASURA_METAMUSIC_TENSION ||
           eState == ASURA_METAMUSIC_ACTION;
}

inline bool Asura_MetaMusic_System::IsOutroState(Asura_MetaMusicState eState)
{
    return eState == ASURA_METAMUSIC_AMBIENTOUTRO ||
           eState == ASURA_METAMUSIC_TENSIONOUTRO ||
           eState == ASURA_METAMUSIC_ACTIONOUTRO;
}

inline bool Asura_MetaMusic_System::IsTransitionState(Asura_MetaMusicState eState)
{
    return eState == ASURA_METAMUSIC_AMBIENT_TO_TENSION ||
           eState == ASURA_METAMUSIC_AMBIENT_TO_ACTION ||
           eState == ASURA_METAMUSIC_TENSION_TO_AMBIENT ||
           eState == ASURA_METAMUSIC_TENSION_TO_ACTION ||
           eState == ASURA_METAMUSIC_ACTION_TO_AMBIENT ||
           eState == ASURA_METAMUSIC_ACTION_TO_TENSION;
}

// Looping state a track's intro leads into (ambient if the track is unknown).
inline Asura_MetaMusicState Asura_MetaMusic_System::GetIntroLoopState(const Asura_MetaMusic_TrackIndex &xTrack)
{
    const Asura_MetaMusic *pxMusic = GetTrack(xTrack);
    if (pxMusic)
        return pxMusic->m_eIntroLoopState;
    return ASURA_METAMUSIC_AMBIENT;
}

// The outro that ends a state.
inline Asura_MetaMusicState Asura_MetaMusic_System::GetOutroState(const Asura_MetaMusic_TrackIndex &xTrack,
                                                                  Asura_MetaMusicState eCurrentState)
{
    if (eCurrentState == ASURA_METAMUSIC_INTRO)
        eCurrentState = GetIntroLoopState(xTrack);
    switch (eCurrentState)
    {
    case ASURA_METAMUSIC_AMBIENTOUTRO:
    case ASURA_METAMUSIC_AMBIENT:
    case ASURA_METAMUSIC_TENSION_TO_AMBIENT:
    case ASURA_METAMUSIC_ACTION_TO_AMBIENT:
        return ASURA_METAMUSIC_AMBIENTOUTRO;
    case ASURA_METAMUSIC_TENSIONOUTRO:
    case ASURA_METAMUSIC_AMBIENT_TO_TENSION:
    case ASURA_METAMUSIC_TENSION:
    case ASURA_METAMUSIC_ACTION_TO_TENSION:
        return ASURA_METAMUSIC_TENSIONOUTRO;
    case ASURA_METAMUSIC_ACTIONOUTRO:
    case ASURA_METAMUSIC_AMBIENT_TO_ACTION:
    case ASURA_METAMUSIC_TENSION_TO_ACTION:
    case ASURA_METAMUSIC_ACTION:
        return ASURA_METAMUSIC_ACTIONOUTRO;
    default:
        return ASURA_METAMUSIC_AMBIENTOUTRO;
    }
}

// True if the track has files for the state.
inline bool Asura_MetaMusic_System::TrackHasState(const Asura_MetaMusic_TrackIndex &xTrack, Asura_MetaMusicState eState)
{
    const Asura_MetaMusic *pxMusic = GetTrack(xTrack);
    if (pxMusic)
        return pxMusic->m_axStates[eState].m_iNumberOfFiles != 0;
    return false;
}

// A looping state loops one file unless the track picks a new file for each loop and has more than one.
inline bool Asura_MetaMusic_System::ShouldStateBeLooped(const Asura_MetaMusic_TrackIndex &xTrackIndex,
                                                        Asura_MetaMusicState eState)
{
    const Asura_MetaMusic *pxMusic = GetTrack(xTrackIndex);
    if (pxMusic)
    {
        if (IsLoopingState(eState))
        {
            if (pxMusic->m_bChooseNewFileAfterEachLoop && pxMusic->m_axStates[eState].m_iNumberOfFiles > 1)
                return false;
            return true;
        }
        return false;
    }
    return false;
}

// Playing file still has time left to fade into the given entry?
inline bool Asura_MetaMusic_System::IsTimeLeftForFade(const Asura_MetaMusic_TrackIndex &xNextTrack,
                                                      Asura_MetaMusicState eNextState, bool bImmediate)
{
    if (!Asura_Music_System::GetCurrentTrackHash())
        return true;
    Asura_Music_TrackID eTrack;
    bool bLoop;
    Asura_Music_System::GetCurrentTrackData(eTrack, bLoop);
    if (bLoop)
        return true;
    float fFadeTime = GetFadeTime(s_xCurrentTrack, s_eCurrentState, xNextTrack, eNextState, bImmediate);
    float fTrackLength = Asura_Music_System::GetCurrentTrackLength();
    return fFadeTime <= fTrackLength - Asura_Music_System::GetCurrentTrackPosition();
}

// The first queued entry whose state has files.
inline const Asura_MetaMusic_QueueEntry *Asura_MetaMusic_System::GetNextInQueueWithFiles()
{
    for (int i = 0; i < s_iQueueLength; i++)
    {
        const Asura_MetaMusic_QueueEntry *pxEntry = GetFromQueue(i);
        const Asura_MetaMusic *pxMusic = GetTrack(pxEntry->m_xTrackIndex);
        if (pxMusic && pxMusic->m_axStates[pxEntry->m_eState].m_iNumberOfFiles)
            return pxEntry;
    }
    return 0;
}

// Loop length of the current looping state, from its tempo; 0 when unknown.
inline float Asura_MetaMusic_System::GetBeatTimer(const Asura_MetaMusic *pxMusic)
{
    if (pxMusic)
    {
        switch (s_eCurrentState)
        {
        case ASURA_METAMUSIC_AMBIENT:
            if (!pxMusic->m_fAmbientBeatsPerMinute)
                return 0.0f;
            return (60.0f / pxMusic->m_fAmbientBeatsPerMinute) * pxMusic->m_fAmbientLoopBeats;
        case ASURA_METAMUSIC_TENSION:
            if (!pxMusic->m_fTensionBeatsPerMinute)
                return 0.0f;
            return (60.0f / pxMusic->m_fTensionBeatsPerMinute) * pxMusic->m_fTensionLoopBeats;
        case ASURA_METAMUSIC_ACTION:
            if (!pxMusic->m_fActionBeatsPerMinute)
                return 0.0f;
            return (60.0f / pxMusic->m_fActionBeatsPerMinute) * pxMusic->m_fActionLoopBeats;
        default:
            return 0.0f;
        }
    }
    return 0.0f;
}

inline void Asura_MetaMusic_System::RestartLastTrack()
{
    if (s_xCurrentTrack.IsNull() && !s_xLastTrackRequested.IsNull())
        PlayTrackByIndex(s_xLastTrackRequested, false);
}

Asura_MetaMusic_Handler::~Asura_MetaMusic_Handler()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_META_MUSIC);
    if (m_pxMusicTracks)
    {
        delete[] m_pxMusicTracks;
        m_pxMusicTracks = 0;
    }
    Asura_ResourceAllocator::PopResource();
}

// Replaces the tracks with iNumberOfTracks new ones.
Asura_MetaMusic *Asura_MetaMusic_Handler::Initialise(const int iNumberOfTracks)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_META_MUSIC);
    if (m_pxMusicTracks)
    {
        delete[] m_pxMusicTracks;
        m_pxMusicTracks = 0;
    }
    if (!iNumberOfTracks)
        m_pxMusicTracks = 0;
    else
        m_pxMusicTracks = new Asura_MetaMusic[iNumberOfTracks];
    m_iNumberOfMusicTracks = iNumberOfTracks;
    Asura_ResourceAllocator::PopResource();
    return m_pxMusicTracks;
}

// Saves the track and state the music will end up in.
void Asura_MetaMusic_Handler::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
    int iState;
    Asura_MetaMusic_TrackIndex xTrack;
    if (Asura_MetaMusic_System::s_iQueueLength)
    {
        const Asura_MetaMusic_QueueEntry *pxEntry =
            &Asura_MetaMusic_System::s_axQueue[(Asura_MetaMusic_System::s_iQueuePosition +
                                                (Asura_MetaMusic_System::s_iQueueLength - 1)) % 8];
        iState = pxEntry->m_eState;
        xTrack = pxEntry->m_xTrackIndex;
    }
    else
    {
        iState = Asura_MetaMusic_System::s_eCurrentState;
        xTrack = Asura_MetaMusic_System::s_xCurrentTrack;
    }
    xStream << iState;
    xStream << xTrack.GetTrack();
}

// Stops the music and queues the saved track and state.
void Asura_MetaMusic_Handler::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    int iState, iTrackIndex;
    xStream >> iState;
    xStream >> iTrackIndex;
    Asura_MetaMusic_System::StopTrack(true);
    if (iTrackIndex != -1 && iState != -1)
    {
        if (Asura_MetaMusic_System::s_iQueueLength < 8)
        {
            Asura_MetaMusic_QueueEntry *pxEntry =
                &Asura_MetaMusic_System::s_axQueue[(Asura_MetaMusic_System::s_iQueuePosition +
                                                    Asura_MetaMusic_System::s_iQueueLength++) % 8];
            pxEntry->m_xTrackIndex = Asura_MetaMusic_TrackIndex(iTrackIndex);
            pxEntry->m_eState = (Asura_MetaMusicState)iState;
            pxEntry->m_bImmediate = true;
        }
    }
}

void Asura_MetaMusic_System::Initialise()
{
    s_iQueuePosition = 0;
    s_iQueueLength = 0;
    s_fIdleTimer = 0.0f;
    s_fTransitionPosition = -1.0f;
    s_eCurrentState = ASURA_METAMUSIC_NOSTATE;
    s_xLastTrackRequested.Reset();
    s_iPauseCount = 0;
    s_bPausedMusicSystem = false;
}

void Asura_MetaMusic_System::Shutdown()
{
    StopTrack(true);
    Asura_MetaMusic_Handler &xHandler = *GetCurrentHandler();
    xHandler.Reset();
    s_iPauseCount = 0;
    s_xCurrentTrack.Reset();
    s_uCurrentFilenameHash = 0;
}

void Asura_MetaMusic_System::Reset()
{
    if (s_bPausedMusicSystem)
    {
        Asura_Music_System::Unpause(false);
        s_bPausedMusicSystem = false;
    }
    StopTrack(true);
    Asura_MetaMusic_Handler &xHandler = *GetCurrentHandler();
    xHandler.Reset();
    s_xCurrentTrack.Reset();
    s_uCurrentFilenameHash = 0;
    Initialise();
}

void Asura_MetaMusic_System::Pause(bool bImmediate)
{
    if (!s_iPauseCount)
    {
        Asura_Music_System::Pause(bImmediate);
        s_bPausedMusicSystem = true;
    }
    s_iPauseCount++;
}

// Stops the music instead of pausing it.
void Asura_MetaMusic_System::PauseAndReleaseSound(bool bImmediate)
{
    if (s_bPausedMusicSystem)
        Asura_Music_System::Unpause(false);
    if (bImmediate || s_bPausedMusicSystem)
        Asura_Music_System::Stop(0.0f);
    else
        Asura_Music_System::Stop(0.5f);
    s_bPausedMusicSystem = false;
    s_iPauseCount++;
}

// On the last unpause, resumes the paused music, or restarts the first looping state still due.
void Asura_MetaMusic_System::Unpause()
{
    if (--s_iPauseCount == 0)
    {
        if (s_bPausedMusicSystem)
        {
            Asura_Music_System::Unpause(false);
        }
        else
        {
            bool bFoundTrack = false;
            for (int iPos = -1; iPos < s_iQueueLength; iPos++)
            {
                const Asura_MetaMusic_TrackIndex &xTrack = (iPos == -1) ? s_xCurrentTrack : GetFromQueue(iPos)->m_xTrackIndex;
                Asura_MetaMusicState eState = (iPos == -1) ? s_eCurrentState : GetFromQueue(iPos)->m_eState;
                if ((IsLoopingState(eState) || eState == ASURA_METAMUSIC_INTRO) && TrackHasState(xTrack, eState))
                {
                    if (iPos == -1)
                    {
                        AddToStartOfQueue(xTrack, eState, true);
                    }
                    else if (iPos > 0)
                    {
                        s_iQueueLength -= iPos;
                        s_iQueuePosition = (s_iQueuePosition + iPos) % 8;
                    }
                    bFoundTrack = true;
                    break;
                }
            }
            if (!bFoundTrack)
                ClearQueue();
            s_xCurrentTrack.Reset();
            s_eCurrentState = ASURA_METAMUSIC_NOSTATE;
            PlayNextInQueue();
        }
        s_bPausedMusicSystem = false;
    }
    if (s_iPauseCount < 0)
        s_iPauseCount = 0;
}

void Asura_MetaMusic_System::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID())
    {
    case ASURA_MSG_METAMUSIC_PLAY:
    {
        const Asura_MsgData_MetaMusic_Play *pxData = (const Asura_MsgData_MetaMusic_Play *)pxMessage->GetData();
        bool bHighPriority = pxData->m_ucHighPriority != 0;
        unsigned int uTrackID = pxData->m_uTrackID;
        if (!uTrackID)
            StopTrack(bHighPriority);
        else
            PlayTrack(uTrackID, bHighPriority);
        break;
    }
    case ASURA_MSG_METAMUSIC_CHANGESTATE:
        ChangeState((Asura_MetaMusicState)((const Asura_MsgData_MetaMusic_ChangeState *)pxMessage->GetData())->m_ucState);
        break;
    case ASURA_MSG_METAMUSIC_RESTARTLASTTRACK:
        RestartLastTrack();
        break;
    }
}

// Tracks the playing file: next queued entry starts at its transition point, a track whose file runs out ends, a
// looping track idle past its duration stops.
void Asura_MetaMusic_System::Update()
{
    if (s_iPauseCount)
        return;

    unsigned int uPlayingHash = Asura_Music_System::GetCurrentTrackHash();
    if (s_uCurrentFilenameHash && uPlayingHash && s_uCurrentFilenameHash != uPlayingHash)
    {
        s_uCurrentFilenameHash = 0;
        s_xCurrentTrack.Reset();
        s_eCurrentState = ASURA_METAMUSIC_NOSTATE;
        ClearQueue();
        return;
    }

    const Asura_MetaMusic *pxCurrentTrack = 0;
    if (!s_xCurrentTrack.IsNull())
        pxCurrentTrack = s_xHandler.GetTrack(s_xCurrentTrack);

    if (s_iQueueLength)
    {
        if (!pxCurrentTrack || !uPlayingHash)
        {
            PlayNextInQueue();
        }
        else
        {
            if (!Asura_Music_System::IsCurrentTrackFading())
            {
                float fCurrentPosition = Asura_Music_System::GetCurrentTrackPosition();
                if (s_fTransitionPosition < 0.0f)
                {
                    Asura_MetaMusic_TrackIndex xNextTrack;
                    const Asura_MetaMusic_QueueEntry *pxNext = GetNextInQueueWithFiles();
                    if (pxNext)
                        xNextTrack = pxNext->m_xTrackIndex;
                    Asura_MetaMusicState eNextState = pxNext ? pxNext->m_eState : ASURA_METAMUSIC_NOSTATE;
                    bool bImmediate = GetFromQueue(0)->m_bImmediate;
                    float fFadeTime = GetFadeTime(s_xCurrentTrack, s_eCurrentState, xNextTrack, eNextState, bImmediate);
                    if (bImmediate)
                    {
                        float fBeatTimer = GetBeatTimer(pxCurrentTrack);
                        if (fBeatTimer)
                        {
                            float fTransitionPoint = fBeatTimer * (float)(int)(fCurrentPosition / fBeatTimer);
                            if (fTransitionPoint + 0.05f < fCurrentPosition)
                                fTransitionPoint += fBeatTimer;
                            s_fTransitionPosition = fTransitionPoint;
                            if (!Asura_Music_System::IsCurrentTrackLooping())
                            {
                                float fTrackLength = Asura_Music_System::GetCurrentTrackLength();
                                if (fTrackLength > 0.0f)
                                {
                                    fTransitionPoint = (fTransitionPoint < fTrackLength - fFadeTime) ? fTransitionPoint : fTrackLength - fFadeTime;
                                    s_fTransitionPosition = fTransitionPoint;
                                }
                            }
                        }
                        else
                        {
                            s_fTransitionPosition = fCurrentPosition;
                        }
                    }
                    else
                    {
                        float fTrackLength = Asura_Music_System::GetCurrentTrackLength();
                        if (fTrackLength > 0.0f)
                            s_fTransitionPosition = fTrackLength - fFadeTime;
                    }
                    s_fPreviousPosition = fCurrentPosition;
                }
                if (s_fTransitionPosition >= 0.0f &&
                    (fCurrentPosition >= s_fTransitionPosition || fCurrentPosition < s_fPreviousPosition))
                {
                    PlayNextInQueue();
                }
                s_fPreviousPosition = fCurrentPosition;
            }
        }
    }
    else if (pxCurrentTrack && !Asura_Music_System::IsCurrentTrackFading() && !Asura_Music_System::IsCurrentTrackLooping())
    {
        if (uPlayingHash)
        {
            float fCurrentPosition = Asura_Music_System::GetCurrentTrackPosition();
            float fTrackLength = Asura_Music_System::GetCurrentTrackLength();
            float fTimeLeft = fTrackLength - fCurrentPosition;
            float fFadeTime = pxCurrentTrack->m_axStates[GetOutroState(s_xCurrentTrack, s_eCurrentState)].m_fFadeOutTime;
            if (fTimeLeft <= fFadeTime)
            {
                Asura_Music_System::Stop(fTimeLeft);
                uPlayingHash = 0;
            }
        }
        if (!uPlayingHash)
        {
            s_uCurrentFilenameHash = 0;
            s_xCurrentTrack.Reset();
            s_eCurrentState = ASURA_METAMUSIC_NOSTATE;
        }
    }

    if (pxCurrentTrack && IsLoopingState(s_eCurrentState))
    {
        s_fIdleTimer += Asura_Timers::GetGameTimeSlice();
        if (pxCurrentTrack->m_fDuration != 0.0f && s_fIdleTimer > pxCurrentTrack->m_fDuration)
        {
            StopTrack(false);
            s_fIdleTimer = 0.0f;
        }
    }
    else
    {
        s_fIdleTimer = 0.0f;
    }
}

void Asura_MetaMusic_System::PlayTrack(unsigned int uHash, bool bHighPriority)
{
    Asura_MetaMusic_TrackIndex xIndex = s_xHandler.GetTrackIndexFromHash(uHash);
    if (!xIndex.IsNull())
        PlayTrackByIndex(xIndex, bHighPriority);
}

// Already playing -> carries on in its looping state. Any other track stops the current one and queues its intro and
// intro loop.
void Asura_MetaMusic_System::PlayTrackByIndex(const Asura_MetaMusic_TrackIndex &xTrackIndex, bool bHighPriority)
{
    s_xLastTrackRequested = xTrackIndex;
    if (xTrackIndex == s_xCurrentTrack && !IsOutroState(s_eCurrentState))
    {
        for (int i = 0; i < s_iQueueLength; i++)
        {
            const Asura_MetaMusic_QueueEntry *pxEntry = GetFromQueue(i);
            if (IsOutroState(pxEntry->m_eState) || pxEntry->m_xTrackIndex != xTrackIndex)
            {
                ClearQueue(i);
                break;
            }
        }
        Asura_MetaMusicState eFinalState = s_iQueueLength ? GetFromQueue(s_iQueueLength - 1)->m_eState : s_eCurrentState;
        if (!IsLoopingState(eFinalState))
        {
            Asura_MetaMusicState eLoopState;
            switch (eFinalState)
            {
            case ASURA_METAMUSIC_INTRO:
                eLoopState = GetIntroLoopState(xTrackIndex);
                break;
            case ASURA_METAMUSIC_TENSION_TO_AMBIENT:
            case ASURA_METAMUSIC_ACTION_TO_AMBIENT:
                eLoopState = ASURA_METAMUSIC_AMBIENT;
                break;
            case ASURA_METAMUSIC_AMBIENT_TO_TENSION:
            case ASURA_METAMUSIC_ACTION_TO_TENSION:
                eLoopState = ASURA_METAMUSIC_TENSION;
                break;
            case ASURA_METAMUSIC_AMBIENT_TO_ACTION:
            case ASURA_METAMUSIC_TENSION_TO_ACTION:
                eLoopState = ASURA_METAMUSIC_ACTION;
                break;
            default:
                eLoopState = GetIntroLoopState(xTrackIndex);
                break;
            }
            AddToQueue(xTrackIndex, eLoopState, false);
        }
        s_fIdleTimer = 0.0f;
    }
    else
    {
        for (int i = 0; i < s_iQueueLength; i++)
        {
            if (GetFromQueue(i)->m_xTrackIndex == xTrackIndex)
                return;
        }
        StopTrack(bHighPriority);
        AddToQueue(xTrackIndex, ASURA_METAMUSIC_INTRO, false);
        AddToQueue(xTrackIndex, GetIntroLoopState(xTrackIndex), false);
    }
}

// Ends the current track: at once, or through the outro of the first looping or transition state still due.
void Asura_MetaMusic_System::StopTrack(bool bHighPriority)
{
    if (s_xCurrentTrack.IsNull())
    {
        ClearQueue();
        return;
    }
    if (!bHighPriority)
    {
        for (int iPos = -1; iPos < s_iQueueLength; iPos++)
        {
            const Asura_MetaMusic_TrackIndex &xTrack = (iPos == -1) ? s_xCurrentTrack : GetFromQueue(iPos)->m_xTrackIndex;
            Asura_MetaMusicState eState = (iPos == -1) ? s_eCurrentState : GetFromQueue(iPos)->m_eState;
            if (IsLoopingState(eState))
            {
                ClearQueue(iPos + 1);
                AddToQueue(xTrack, GetOutroState(xTrack, eState), true);
                return;
            }
            if (IsTransitionState(eState) || eState == ASURA_METAMUSIC_INTRO)
            {
                bool bImmediate = false;
                if (eState == ASURA_METAMUSIC_INTRO)
                {
                    if (!TrackHasState(xTrack, GetIntroLoopState(xTrack)))
                        bImmediate = true;
                }
                Asura_MetaMusicState eOutroState = GetOutroState(xTrack, eState);
                const bool bHasOutro = TrackHasState(xTrack, eOutroState);
                Asura_MetaMusic_TrackIndex xOutroTrack;
                if (bHasOutro)
                    xOutroTrack = xTrack;
                if (iPos >= 0 || IsTimeLeftForFade(xOutroTrack, eOutroState, bImmediate))
                {
                    ClearQueue(iPos + 1);
                    AddToQueue(xTrack, eOutroState, bImmediate);
                    return;
                }
            }
            else
            {
                ClearQueue(iPos + 1);
                return;
            }
        }
    }
    ClearQueue();
    if (bHighPriority)
    {
        Asura_Music_System::Stop(0.0f);
        s_xCurrentTrack.Reset();
        s_eCurrentState = ASURA_METAMUSIC_NOSTATE;
        s_uCurrentFilenameHash = 0;
    }
    else
    {
        PlayNextInQueue();
    }
}

// Moves the music of the last queued track into a looping state, through a transition when one is needed.
void Asura_MetaMusic_System::ChangeState(Asura_MetaMusicState eDestState)
{
    if (eDestState == ASURA_METAMUSIC_AMBIENT || eDestState == ASURA_METAMUSIC_TENSION || eDestState == ASURA_METAMUSIC_ACTION)
    {
        Asura_MetaMusicState eFromState = ASURA_METAMUSIC_NOSTATE;
        s_fIdleTimer = 0.0f;

        Asura_MetaMusic_TrackIndex xFinalTrack;
        Asura_MetaMusicState eFinalState;
        if (s_iQueueLength)
        {
            const Asura_MetaMusic_QueueEntry *pxEntry = GetFromQueue(s_iQueueLength - 1);
            xFinalTrack = pxEntry->m_xTrackIndex;
            eFinalState = pxEntry->m_eState;
        }
        else
        {
            xFinalTrack = s_xCurrentTrack;
            eFinalState = s_eCurrentState;
        }
        if (IsOutroState(eFinalState) || eFinalState == ASURA_METAMUSIC_NOSTATE)
            return;
        {
            const Asura_MetaMusic *pxFinalMusic = GetTrack(xFinalTrack);
            if (pxFinalMusic)
            {
                Asura_MetaMusicState eToState = ASURA_METAMUSIC_NOSTATE;
                if (pxFinalMusic->m_axStates[eDestState].m_iNumberOfFiles)
                    eToState = eDestState;
                else if ((eDestState == ASURA_METAMUSIC_ACTION || eDestState == ASURA_METAMUSIC_AMBIENT) &&
                         pxFinalMusic->m_axStates[ASURA_METAMUSIC_TENSION].m_iNumberOfFiles)
                    eToState = ASURA_METAMUSIC_TENSION;
                if (eToState != ASURA_METAMUSIC_NOSTATE)
                {
                for (int iPos = -1; iPos < s_iQueueLength; iPos++)
                {
                    Asura_MetaMusic_TrackIndex xTrack = (iPos == -1) ? s_xCurrentTrack : GetFromQueue(iPos)->m_xTrackIndex;
                    Asura_MetaMusicState eState = (iPos == -1) ? s_eCurrentState : GetFromQueue(iPos)->m_eState;
                    if (xTrack == xFinalTrack)
                    {
                        switch (eState)
                        {
                        case ASURA_METAMUSIC_INTRO:
                            eFromState = GetIntroLoopState(xTrack);
                            break;
                        case ASURA_METAMUSIC_AMBIENT:
                        case ASURA_METAMUSIC_TENSION_TO_AMBIENT:
                        case ASURA_METAMUSIC_ACTION_TO_AMBIENT:
                            eFromState = ASURA_METAMUSIC_AMBIENT;
                            break;
                        case ASURA_METAMUSIC_AMBIENT_TO_TENSION:
                        case ASURA_METAMUSIC_TENSION:
                        case ASURA_METAMUSIC_ACTION_TO_TENSION:
                            eFromState = ASURA_METAMUSIC_TENSION;
                            break;
                        case ASURA_METAMUSIC_AMBIENT_TO_ACTION:
                        case ASURA_METAMUSIC_TENSION_TO_ACTION:
                        case ASURA_METAMUSIC_ACTION:
                            eFromState = ASURA_METAMUSIC_ACTION;
                            break;
                        default:
                            break;
                        }
                        if (eFromState != ASURA_METAMUSIC_NOSTATE)
                        {
                            if (eState == eToState)
                            {
                                ClearQueue(iPos + 1);
                            }
                            else
                            {
                                Asura_MetaMusicState eTransitionState = ASURA_METAMUSIC_NOSTATE;
                                if (eFromState != eToState)
                                    eTransitionState = GetTransitionState(eFromState, eToState);
                                const Asura_MetaMusic *pxMusic = GetTrack(xTrack);
                                bool bImmediate = false;
                                if (IsLoopingState(eState) && pxMusic)
                                    bImmediate = true;
                                ClearQueue(iPos + 1);
                                if (eFromState != eToState)
                                {
                                    AddToQueue(xFinalTrack, eTransitionState, bImmediate);
                                    bImmediate = false;
                                }
                                AddToQueue(xFinalTrack, eToState, bImmediate);
                            }
                            return;
                        }
                    }
                }
                }
            }
        }
    }
}

// Starts the next queued entry that has a playable file; with nothing left, fades the music out.
void Asura_MetaMusic_System::PlayNextInQueue()
{
    bool bImmediate = true;
    if (s_iQueueLength)
        bImmediate = GetFromQueue(0)->m_bImmediate;

    while (s_iQueueLength)
    {
        const Asura_MetaMusic_QueueEntry *pxQueue = &s_axQueue[s_iQueuePosition];
        s_iQueueLength--;
        s_iQueuePosition = (s_iQueuePosition + 1) % 8;

        const Asura_MetaMusic *pxMusic = GetTrack(pxQueue->m_xTrackIndex);
        const Asura_MetaMusic_File *pxFile;
        if (pxMusic)
        {
            const Asura_MetaMusic_StateDefinition &xState = pxMusic->m_axStates[pxQueue->m_eState];
            if (!xState.m_iNumberOfFiles)
            {
                pxFile = 0;
            }
            else
            {
                pxFile = &pxMusic->m_pxFiles[xState.m_iFirstIndex + Asura_Random::GetIntU() % xState.m_iNumberOfFiles];
                if (IsBlank(pxFile->m_xFilename))
                    pxFile = 0;
            }
        }
        else
        {
            pxFile = 0;
        }
        if (pxFile)
        {
            float fFade = GetFadeTime(s_xCurrentTrack, s_eCurrentState, pxQueue->m_xTrackIndex, pxQueue->m_eState, bImmediate);
            if (Asura_Music_System::GetCurrentTrackHash())
            {
                Asura_Music_TrackID eTrack;
                bool bLoop;
                Asura_Music_System::GetCurrentTrackData(eTrack, bLoop);
                if (!bLoop)
                {
                    float fTrackLength = Asura_Music_System::GetCurrentTrackLength();
                    float fTimeLeft = fTrackLength - Asura_Music_System::GetCurrentTrackPosition();
                    if (fFade > fTimeLeft)
                        fFade = fTimeLeft;
                    if (fFade < 0.0f)
                        fFade = 0.0f;
                }
            }
            s_xCurrentTrack = pxQueue->m_xTrackIndex;
            s_eCurrentState = pxQueue->m_eState;
            s_fTransitionPosition = -1.0f;
            s_uCurrentFilenameHash = Asura_GetHashID(pxFile->m_xFilename.GetString());
            float fVolume = pxMusic->m_fVolume * pxFile->m_fVolume;
            bool bLoop = ShouldStateBeLooped(s_xCurrentTrack, s_eCurrentState);
            Asura_Music_System::Play(pxFile->m_xFilename.GetString(), fVolume, bLoop, fFade);
            if (IsLoopingState(s_eCurrentState) && !bLoop && !s_iQueueLength)
                AddToQueue(s_xCurrentTrack, s_eCurrentState, false);
            return;
        }
    }

    Asura_MetaMusic_TrackIndex xNullTrack;
    float fFade = GetFadeTime(s_xCurrentTrack, s_eCurrentState, xNullTrack, ASURA_METAMUSIC_NOSTATE, bImmediate);
    Asura_Music_System::Stop(fFade);
    s_xCurrentTrack.Reset();
    s_eCurrentState = ASURA_METAMUSIC_NOSTATE;
    s_uCurrentFilenameHash = 0;
    s_fIdleTimer = 0.0f;
    s_fTransitionPosition = -1.0f;
}

// The transition between two looping states.
Asura_MetaMusicState Asura_MetaMusic_System::GetTransitionState(Asura_MetaMusicState eCurrentState,
                                                                Asura_MetaMusicState eNextState)
{
    if (eCurrentState == ASURA_METAMUSIC_AMBIENT)
    {
        if (eNextState == ASURA_METAMUSIC_TENSION)
            return ASURA_METAMUSIC_AMBIENT_TO_TENSION;
        if (eNextState == ASURA_METAMUSIC_ACTION)
            return ASURA_METAMUSIC_AMBIENT_TO_ACTION;
    }
    else if (eCurrentState == ASURA_METAMUSIC_TENSION)
    {
        if (eNextState == ASURA_METAMUSIC_AMBIENT)
            return ASURA_METAMUSIC_TENSION_TO_AMBIENT;
        if (eNextState == ASURA_METAMUSIC_ACTION)
            return ASURA_METAMUSIC_TENSION_TO_ACTION;
    }
    else if (eCurrentState == ASURA_METAMUSIC_ACTION)
    {
        if (eNextState == ASURA_METAMUSIC_TENSION)
            return ASURA_METAMUSIC_ACTION_TO_TENSION;
        if (eNextState == ASURA_METAMUSIC_AMBIENT)
            return ASURA_METAMUSIC_ACTION_TO_AMBIENT;
    }
    return ASURA_METAMUSIC_AMBIENT_TO_TENSION;
}

// The fade between the current file and the next entry's.
float Asura_MetaMusic_System::GetFadeTime(const Asura_MetaMusic_TrackIndex &xCurrentTrack, Asura_MetaMusicState eCurrentState,
                                          const Asura_MetaMusic_TrackIndex &xNextTrack, Asura_MetaMusicState eNextState,
                                          bool bImmediate)
{
    const Asura_MetaMusic *pxCurrentMusic = !xCurrentTrack.IsNull() ? GetTrack(xCurrentTrack) : 0;
    const Asura_MetaMusic *pxNextMusic = !xNextTrack.IsNull() ? GetTrack(xNextTrack) : 0;
    if (!pxCurrentMusic && !pxNextMusic)
        return 0.0f;

    if (pxCurrentMusic != pxNextMusic)
    {
        if (!pxCurrentMusic)
            return pxNextMusic->m_axStates[ASURA_METAMUSIC_INTRO].m_fFadeInTime;
        if (!pxNextMusic)
            return pxCurrentMusic->m_axStates[GetOutroState(xCurrentTrack, eCurrentState)].m_fFadeOutTime;
        if (bImmediate)
            return pxNextMusic->m_axStates[ASURA_METAMUSIC_INTRO].m_fFadeInTime;
        return pxCurrentMusic->m_axStates[GetOutroState(xCurrentTrack, eCurrentState)].m_fFadeOutTime;
    }

    if (IsLoopingState(eCurrentState))
    {
        if (IsLoopingState(eNextState))
        {
            if (eCurrentState == eNextState)
                return pxCurrentMusic->m_axStates[eCurrentState].m_fFadeInTime;
            Asura_MetaMusicState eTransition = GetTransitionState(eCurrentState, eNextState);
            return pxCurrentMusic->m_axStates[eTransition].m_fFadeInTime;
        }
        return pxCurrentMusic->m_axStates[eNextState].m_fFadeInTime;
    }
    if (bImmediate)
        return pxCurrentMusic->m_axStates[eNextState].m_fFadeInTime;
    return pxCurrentMusic->m_axStates[eCurrentState].m_fFadeOutTime;
}

// Frees the files.
Asura_MetaMusic::~Asura_MetaMusic()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_META_MUSIC);
    if (m_pxFiles)
    {
        delete[] m_pxFiles;
        m_pxFiles = 0;
    }
    Asura_ResourceAllocator::PopResource();
}
