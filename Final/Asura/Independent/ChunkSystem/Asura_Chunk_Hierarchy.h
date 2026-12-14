#ifndef ASURA_CHUNK_HIERARCHY_H
#define ASURA_CHUNK_HIERARCHY_H

// Hierarchy chunks (animations, skins and their LODs, marker points, section boxes, sounds, compressed animations),
// read by Asura_Chunk_Hierarchy.cpp.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// Animation chunk.
class Asura_Chunk_Hierarchy_Anim : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;
};

// Skin chunk; vertex and bone counts follow the header.
class Asura_Chunk_Hierarchy_Skin : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle);

    int NumberOfVertices;                       // 0x10
    int NumberOfBones;                          // 0x14
};
typedef char AsuraChunkHierarchySkinSize[sizeof(Asura_Chunk_Hierarchy_Skin) == 24 ? 1 : -1];

// Skin LOD chunk. Nothing past the header is read.
class Asura_Chunk_Hierarchy_SkinLOD : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

// Marker-point chunk; marker point count follows the header.
class Asura_Chunk_Hierarchy_MarkerPoints : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    int NumberOfMarkerPoints;                   // 0x10
};

// Section bounding-box chunk; nothing past the header is read.
class Asura_Chunk_Hierarchy_SectionBBs : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

// Hierarchy sound chunk. Sound definition count follows the header.
class Asura_Chunk_Hierarchy_Sounds : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

private:
    int m_iNumberOfSoundDefns;                  // 0x10
};

// Compressed animation chunk. Bone count, duration, speed, direction, then the key-frame, bone-offset and
// animation-flag counts.
class Asura_Chunk_Hierarchy_CompressedAnim : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

private:
    unsigned int m_uNumberOfBones;              // 0x10
    float m_fDuration;                          // 0x14
    float m_fSpeed;                             // 0x18
    float m_fDirection;                         // 0x1C
    unsigned int m_uTotalNumberOfKeyFrames;     // 0x20
    unsigned int m_uTotalNumberOfBoneOffsets;   // 0x24
    unsigned int m_uNumberOfAnimationFlags;     // 0x28
};
typedef char AsuraChunkHierarchyCompressedAnimSize[sizeof(Asura_Chunk_Hierarchy_CompressedAnim) == 44 ? 1 : -1];

// Bodies of Asura_Hierarchy.h's loader inlines. Kept here, in the only file including this header, so
// Asura_Hierarchy.h doesn't need these includes for its other users.
#include "Asura_Hierarchy.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Maths.h"   // ClampToRange (Asura_Hierarchy_Anim::SetLoopPoint)
#include "Asura_Hash.h"   // Asura_GetHashID (Asura_Hierarchy_Marker_Point::SetName)
#include "Asura_NewArray.h"


inline Asura_Hierarchy_Bone_Anim::~Asura_Hierarchy_Bone_Anim()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);
    if (KeyFrames) {
        delete[] KeyFrames;
        KeyFrames = 0;
    }
    if (Positions) {
        delete[] Positions;
        Positions = 0;
    }
    Asura_ResourceAllocator::PopResource();
}

inline void Asura_Hierarchy_Bone_Anim::Initialise(int numberOfKeyFrames, bool constantOffset)
{
    NumberOfKeyFrames = numberOfKeyFrames;
    ConstantOffset = constantOffset;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);
    if (numberOfKeyFrames == 0) KeyFrames = 0;
    else KeyFrames = new Asura_Hierarchy_Bone_QuatKeyFrame[numberOfKeyFrames];
    int iNumberOfPositions = ConstantOffset ? 1 : numberOfKeyFrames;
    AsuraNewArray(Positions, iNumberOfPositions);
    Asura_ResourceAllocator::PopResource();
}

inline void Asura_Hierarchy_Marker_Point::SetName(const char *pcName)
{
    xName = pcName;
    uNameHash = Asura_GetHashID(pcName);
}

inline void Asura_Hierarchy_Skin::Initialise(int iNumberOfVertices, int iNumberOfBones)
{
    NumberOfVertices = iNumberOfVertices;
    NumberOfBones = iNumberOfBones;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);
    AsuraNewArray(ParentBone, iNumberOfBones);
    AsuraNewArray(BoneRestPose, NumberOfBones);
    AsuraNewArray(BoneRestPosition, NumberOfBones);
    AsuraNewArray(BoneRestOrientation, NumberOfBones);
    Asura_ResourceAllocator::PopResource();
}

inline void Asura_Hierarchy_Anim::SetLoopPoint(float fLoopPoint)
{
    m_fLoopPoint = Asura_Maths::ClampToRange(fLoopPoint, 0.0f, 1.0f);
}


#endif
