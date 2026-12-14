#ifndef ASURA_GUIMENU_ANIMATOR_H
#define ASURA_GUIMENU_ANIMATOR_H

// Animator sequences: keyframed values (floats, ints, 2D vectors or UV sets) animating menu elements.
class Asura_Chunk_Stream;

// Value kind held by each frame.
enum ASURA_GUIMENU_ANIMATOR_DATA_TYPE {
    ASURA_GUIMENU_ANIMATOR_DATA_TYPE_INVALID = 0,
    ASURA_GUIMENU_ANIMATOR_DATA_TYPE_FLOAT = 1,
    ASURA_GUIMENU_ANIMATOR_DATA_TYPE_INT = 2,
    ASURA_GUIMENU_ANIMATOR_DATA_TYPE_VECTOR2 = 3,
    ASURA_GUIMENU_ANIMATOR_DATA_TYPE_UVSET = 4,
    ASURA_GUIMENU_ANIMATOR_DATA_TYPE_RGBA = 5
};

// Animation sequence: what it modifies, frame times and data, duration, and the loop / interpolate / back-and-forth
// flags.
class Asura_GUIMenu_Animator_Sequence {
public:
    Asura_GUIMenu_Animator_Sequence(const char *pcName);
    // The store frees a sequence's frames before deleting it.
    friend class Asura_GUIMenu_Animator_Storage;
    ASURA_GUIMENU_ANIMATOR_DATA_TYPE GetDataType() const { return m_eDataType; }
    float GetDuration() const { return m_fDuration; }
    float GetFrameTime(unsigned int uFrame) const { return m_pfFrameTimes[uFrame]; }
    void *GetFrameData(unsigned int uFrame) const
    {
        return (char *)m_pFrameData + uFrame * GetFrameDataSize(m_eDataType);
    }
    unsigned int GetNumberOfFrames() const { return m_uNumberOfFrames; }
    unsigned int GetStateFlags() const { return m_uStateFlags; }
    unsigned int GetModifyType() const { return m_uModifyType; }
    bool GetLoop() const { return m_bLoop; }
    bool GetInterpolate() const { return m_bInterpolate; }
    bool GetLoopBackAndForth() const { return m_bLoopBackAndForth; }
    unsigned int GetHashID() const { return m_uHashID; }
    bool ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    static bool SkipChunkData(Asura_Chunk_Stream &xStream);

private:
    // Bytes per frame for each data kind.
    static unsigned int GetFrameDataSize(ASURA_GUIMENU_ANIMATOR_DATA_TYPE eDataType)
    {
        switch (eDataType) {
        case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_FLOAT:
            return sizeof(float);
        case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_INT:
            return sizeof(int);
        case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_VECTOR2:
            return 2 * sizeof(float);
        case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_UVSET:
            return 4 * sizeof(float);
        case ASURA_GUIMENU_ANIMATOR_DATA_TYPE_RGBA:
            return 4 * sizeof(float);
        default:
            return 0;
        }
    }
    // Zeroed frame storage; none for an invalid data type. Defined in Asura_GUIMenu_Animator.cpp.
    static inline void *AllocateFrameData(unsigned int uNumberOfFrames, ASURA_GUIMENU_ANIMATOR_DATA_TYPE eType);

    unsigned int m_uStateFlags;             // 0x00
    unsigned int m_uModifyType;             // 0x04
    ASURA_GUIMENU_ANIMATOR_DATA_TYPE m_eDataType;   // 0x08
    unsigned int m_uNumberOfFrames;         // 0x0C
    float *m_pfFrameTimes;                  // 0x10
    void *m_pFrameData;                     // 0x14
    float m_fDuration;                      // 0x18
    union {                                 // 0x1C
        unsigned int m_uFlags;
        struct {
            unsigned int m_bLoop : 1;
            unsigned int m_bInterpolate : 1;
            unsigned int m_bLoopBackAndForth : 1;
            unsigned int m_bPlayToEnd : 1;
        };
    };
    unsigned int m_uHashID;                 // 0x20
};
typedef char AsuraGUIMenuAnimatorSequenceSize[sizeof(Asura_GUIMenu_Animator_Sequence) == 36 ? 1 : -1];

// Static store of animator sequences, by hash.
class Asura_GUIMenu_Animator_Storage {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static const Asura_GUIMenu_Animator_Sequence *FindSequence(unsigned int uHash);
private:
    static void DeleteSequence(unsigned int uHash, Asura_GUIMenu_Animator_Sequence **ppxSeq);
};

#endif
