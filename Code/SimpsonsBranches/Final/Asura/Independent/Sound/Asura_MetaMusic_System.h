#ifndef ASURA_METAMUSIC_SYSTEM_H
#define ASURA_METAMUSIC_SYSTEM_H

class Asura_Message;
class Asura_MetaMusic;

// Meta-music states: intro, ambient, tension, action, plus the transitions between them and their outros.
enum Asura_MetaMusicState {
    ASURA_METAMUSIC_NOSTATE = -1,
    ASURA_METAMUSIC_INTRO = 0,
    ASURA_METAMUSIC_AMBIENTOUTRO,
    ASURA_METAMUSIC_TENSIONOUTRO,
    ASURA_METAMUSIC_ACTIONOUTRO,
    ASURA_METAMUSIC_AMBIENT,
    ASURA_METAMUSIC_AMBIENT_TO_TENSION,
    ASURA_METAMUSIC_AMBIENT_TO_ACTION,
    ASURA_METAMUSIC_TENSION,
    ASURA_METAMUSIC_TENSION_TO_AMBIENT,
    ASURA_METAMUSIC_TENSION_TO_ACTION,
    ASURA_METAMUSIC_ACTION,
    ASURA_METAMUSIC_ACTION_TO_AMBIENT,
    ASURA_METAMUSIC_ACTION_TO_TENSION,
    ASURA_METAMUSIC_NUMSTATES,
    ASURA_METAMUSIC_FORCETOINT = 0x7fffffff
};

// Meta-music message payloads: play a track, restart the last track, change state.
class Asura_MsgData_MetaMusic_Play {
public:
    unsigned int m_uTrackID;
    unsigned char m_ucHighPriority;
};
typedef char AsuraMsgDataMetaMusicPlaySize[sizeof(Asura_MsgData_MetaMusic_Play) == 8 ? 1 : -1];

class Asura_MsgData_MetaMusic_Restart {
public:
    unsigned char m_ucHighPriority;
};

class Asura_MsgData_MetaMusic_ChangeState {
public:
    unsigned char m_ucState;
    unsigned char m_ucHighPriority;
};

// Index into the loaded meta-music tracks.
class Asura_MetaMusic_TrackIndex {
public:
    Asura_MetaMusic_TrackIndex() : m_iTrack(-1) {}
    Asura_MetaMusic_TrackIndex(const Asura_MetaMusic_TrackIndex &xOther) : m_iTrack(xOther.m_iTrack) {}
    Asura_MetaMusic_TrackIndex(const int iTrack) : m_iTrack(iTrack) {}
    void Reset() { m_iTrack = -1; }
    int GetTrack() const { return m_iTrack; }
    // Tracks belong to the one loaded handler.
    unsigned int GetHandlerHash() const { return 0; }
    bool IsNull() const { return m_iTrack < 0; }
    bool operator==(const Asura_MetaMusic_TrackIndex &xOther) const { return m_iTrack == xOther.m_iTrack; }
    bool operator!=(const Asura_MetaMusic_TrackIndex &xOther) const { return m_iTrack != xOther.m_iTrack; }
private:
    int m_iTrack;
};

// Queued track change: track, state, and whether it's immediate.
class Asura_MetaMusic_QueueEntry {
public:
    Asura_MetaMusic_TrackIndex m_xTrackIndex;
    Asura_MetaMusicState m_eState;
    bool m_bImmediate;
};

class Asura_Chunk_Stream;

// Loaded meta-music tracks and their zone. The tracks themselves are declared in Asura_Chunk_MetaMusic.h.
class Asura_MetaMusic_Handler {
public:
    Asura_MetaMusic_Handler() : m_iNumberOfMusicTracks(0), m_pxMusicTracks(0), m_uZoneHashID(0) {}
    ~Asura_MetaMusic_Handler();
    Asura_MetaMusic *Initialise(const int iNumberOfTracks);
    inline void Reset();
    inline Asura_MetaMusic_TrackIndex GetTrackIndexFromHash(unsigned int uHash) const;
    inline const Asura_MetaMusic *GetTrack(const Asura_MetaMusic_TrackIndex &xTrackIndex) const;
    void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    int m_iNumberOfMusicTracks;
protected:
    Asura_MetaMusic *m_pxMusicTracks;
    unsigned int m_uZoneHashID;
};

//-----------------------------------------------------------------------------
// Purpose: Meta-music system (static service).
//-----------------------------------------------------------------------------
// Plays tracks that move between ambient, tension and action states through transitions. Queue of up to eight
// track changes, fades between them, pausing.
class Asura_MetaMusic_System {
    friend class Asura_MetaMusic_Handler;
public:
    static void HandleMessage(const Asura_Message *pxMessage);
    static void PlayTrackByIndex(const Asura_MetaMusic_TrackIndex &xTrackIndex, bool bHighPriority);
    static void ChangeState(Asura_MetaMusicState eDestState);
protected:
    static void PlayNextInQueue();
    static Asura_MetaMusicState GetTransitionState(Asura_MetaMusicState eCurrentState, Asura_MetaMusicState eNextState);
    static float GetFadeTime(const Asura_MetaMusic_TrackIndex &xCurrentTrack, Asura_MetaMusicState eCurrentState,
                             const Asura_MetaMusic_TrackIndex &xNextTrack, Asura_MetaMusicState eNextState, bool bImmediate);
    static inline void ClearQueue(int iLength);
    static inline void ClearQueue();
    static inline void AddToQueue(const Asura_MetaMusic_TrackIndex &xTrackIndex, Asura_MetaMusicState eState, bool bImmediate);
    static inline void AddToStartOfQueue(const Asura_MetaMusic_TrackIndex &xTrackIndex, Asura_MetaMusicState eState,
                                         bool bImmediate);
    static inline Asura_MetaMusic_QueueEntry *GetFromQueue(int iPosition);
    static inline Asura_MetaMusic_Handler *GetCurrentHandler();
    static inline const Asura_MetaMusic *GetTrack(const Asura_MetaMusic_TrackIndex &xTrackIndex);
    static inline Asura_MetaMusicState GetOutroState(const Asura_MetaMusic_TrackIndex &xTrack, Asura_MetaMusicState eCurrentState);
    static inline Asura_MetaMusicState GetIntroLoopState(const Asura_MetaMusic_TrackIndex &xTrack);
    static inline bool ShouldStateBeLooped(const Asura_MetaMusic_TrackIndex &xTrackIndex, Asura_MetaMusicState eState);
    static inline bool IsTimeLeftForFade(const Asura_MetaMusic_TrackIndex &xNextTrack, Asura_MetaMusicState eNextState,
                                         bool bImmediate);
    static inline const Asura_MetaMusic_QueueEntry *GetNextInQueueWithFiles();
    static inline bool TrackHasState(const Asura_MetaMusic_TrackIndex &xTrack, Asura_MetaMusicState eState);
    static inline bool IsLoopingState(Asura_MetaMusicState eState);
    static inline bool IsOutroState(Asura_MetaMusicState eState);
    static inline bool IsTransitionState(Asura_MetaMusicState eState);
public:
    static Asura_MetaMusic_Handler s_xHandler;
protected:
    static Asura_MetaMusic_TrackIndex s_xCurrentTrack;
    static Asura_MetaMusic_TrackIndex s_xLastTrackRequested;
    static Asura_MetaMusicState s_eCurrentState;
    static unsigned int s_uCurrentFilenameHash;
    static float s_fIdleTimer;
    static float s_fTransitionPosition;
    static float s_fPreviousPosition;
    static int s_iQueuePosition;
    static int s_iQueueLength;
    static int s_iPauseCount;
    static bool s_bPausedMusicSystem;
    static Asura_MetaMusic_QueueEntry s_axQueue[8];

public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Pause(bool bImmediate);
    static void PauseAndReleaseSound(bool bImmediate);
    static void Unpause();
    static void Update();
    static void StopTrack(bool bHighPriority);
    static void PlayTrack(unsigned int uHash, bool bHighPriority);
    static inline void RestartLastTrack();
    static inline float GetBeatTimer(const Asura_MetaMusic *pxMusic);
};

#endif
