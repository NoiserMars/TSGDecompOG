#ifndef ASURA_HIERARCHY_H
#define ASURA_HIERARCHY_H

// Hierarchies as the hierarchy chunks load them. Skins: bones, rest pose, sections, marker points, sounds.
// Animations: per-bone key frames, flags, sounds.
#include "Asura_StringView.h"
#include "Asura_Bounding_Box.h"
#include "Asura_StreamValueViews.h"   // Asura_Quat

class Asura_CollisionMesh;

// Skinned vertex: offset from each of up to four bones, the bones and their weights.
class Asura_Hierarchy_Skin_Vertex {
public:
    Asura_Vector_3 Offset[4];                               // 0x0
    short BoneID[4];                                        // 0x30
    float Weight[4];                                        // 0x38
};
typedef char AsuraHierarchySkinVertexSize[sizeof(Asura_Hierarchy_Skin_Vertex) == 0x48 ? 1 : -1];

// One skinned vertex's normal relative to each of its bones.
class Asura_Hierarchy_Skin_Normal {
public:
    Asura_Vector_3 VertexNormal[4];                         // 0x0
};
typedef char AsuraHierarchySkinNormalSize[sizeof(Asura_Hierarchy_Skin_Normal) == 0x30 ? 1 : -1];

// Bone rotation key frame: rotation + time.
class Asura_Hierarchy_Bone_QuatKeyFrame {
public:
    Asura_Hierarchy_Bone_QuatKeyFrame() {}
    Asura_Quat Quat;                                        // 0x0
    float Time;                                             // 0x10
};

// Per-bone animation: rotation key frames and positions, or a constant offset.
class Asura_Hierarchy_Bone_Anim {
public:
    Asura_Hierarchy_Bone_Anim() { KeyFrames = 0; Positions = 0; ConstantOffset = false; NumberOfKeyFrames = 0; }
    // Defined in Asura_Chunk_Hierarchy.h.
    ~Asura_Hierarchy_Bone_Anim();
    void Initialise(int numberOfKeyFrames, bool constantOffset);
    int NumberOfKeyFrames;                                  // 0x0
    bool ConstantOffset;                                    // 0x4
    Asura_Hierarchy_Bone_QuatKeyFrame *KeyFrames;           // 0x8
    Asura_Vector_3 *Positions;                              // 0xC
};
typedef char AsuraHierarchyBoneAnimSize[sizeof(Asura_Hierarchy_Bone_Anim) == 16 ? 1 : -1];

// Compressed animation's key-frame and offset ranges for one bone.
class Asura_Hierarchy_Bone {
public:
    unsigned short m_usNumberOfKeyFrames;                   // 0x0
    unsigned short m_usFirstKeyFrameIndex;                  // 0x2
    unsigned short m_usNumberOfBoneOffsets;                 // 0x4
    unsigned short m_usFirstBoneOffsetIndex;                // 0x6
};

// An animation flag set between two times.
class Asura_Animation_Flag_Interval {
public:
    int Flag;                                               // 0x0
    float StartTime;                                        // 0x4
    float EndTime;                                          // 0x8
};
// A sound played at a time in an animation.
class Asura_Animation_Sound {
public:
    float m_fTime;                                          // 0x0
    int m_iAnimSoundID;                                     // 0x4
};

// Animation sound definition: sound, volume, radii, pitch, sound event.
class Asura_Hierarchy_Sound {
public:
    int m_iAnimSoundID;                                     // 0x0
    unsigned int m_uSoundHash;                              // 0x4
    float m_fVolume;                                        // 0x8
    float m_fInnerRadius;                                   // 0xC
    float m_fOuterRadius;                                   // 0x10
    float m_fPitch;                                         // 0x14
    unsigned int m_uSoundEvent;                             // 0x18
};
typedef char AsuraHierarchySoundSize[sizeof(Asura_Hierarchy_Sound) == 28 ? 1 : -1];

// One section of a skin and its collision mesh.
class Asura_Hierarchy_Section {
public:
    Asura_Hierarchy_Section();
    ~Asura_Hierarchy_Section();
    Asura_CollisionMesh *m_pxCollisionMesh;                 // 0x0
};

// Skin section bounding box, with valid and ignore-for-line-of-sight flags. Ctor resets the box.
class Asura_Hierarchy_SectionBoundingBox {
public:
    Asura_Hierarchy_SectionBoundingBox()
    {
        m_xBB.Reset();
        m_uFlags = 0;
    }
    Asura_Bounding_Box m_xBB;                               // 0x0
    union {                                                 // 0x18
        struct {
            unsigned int m_uValid : 1;
            unsigned int m_uIgnoreForLOS : 1;
            unsigned int _pad : 30;
        };
        unsigned int m_uFlags;
    };
};
typedef char AsuraHierarchySectionBBSize[sizeof(Asura_Hierarchy_SectionBoundingBox) == 28 ? 1 : -1];
// One bone's rest pose: position and rotation.
class Asura_Hierarchy_Bone_RestFrame {
public:
    Asura_Vector_3 Position;                                // 0x0
    Asura_Quat Quat;                                        // 0xC
};
// Named marker point on a skin; position and orientation relative to a bone.
class Asura_Hierarchy_Marker_Point {
public:
    // Stores the name and its hash; defined in Asura_Chunk_Hierarchy.h.
    void SetName(const char *pcName);
    Asura_Vector_3 Position;                                // 0x0
    Asura_Matrix_3x3 Matrix;                                // 0xC
    int BoneIndex;                                          // 0x30
    unsigned int uNameHash;                                 // 0x34
private:
    Asura_String xName;                                     // 0x38
};
typedef char AsuraHierarchyMarkerPointSize[sizeof(Asura_Hierarchy_Marker_Point) == 68 ? 1 : -1];
class Asura_NameTree;
class Asura_Collision_Object;
class Asura_Mesh;
class Asura_Vector_3;
class Asura_Matrix_3x3;
class Asura_Quat;

//-----------------------------------------------------------------------------
// Purpose: Skin. The name hash is the key the renderers look skins up by.
//-----------------------------------------------------------------------------
// Vertices, normals, bones (parents, rest pose, mirroring), sections, marker points, sound definitions, bounding box
// and collision, plus links to the next higher / lower detail skins.
class Asura_Hierarchy_Skin {
public:
    Asura_Hierarchy_Skin();
    virtual ~Asura_Hierarchy_Skin();
    // Bone this one mirrors onto; itself if the skin has no mirroring table.
    virtual int GetMirroredBone(int iBone) const
    {
        if (m_piMirroredBone)
            return m_piMirroredBone[iBone];
        return iBone;
    }
    virtual void ApplyMirroring(int iBone, bool bDeltaAnim, Asura_Quat &xQuat, Asura_Vector_3 &xPos) const;
    int Platform_GetTextureIndex() const;
    bool Platform_IsOpaque() const;
    Asura_Collision_Object *GetCollisionObject() const;
    const Asura_Bounding_Box &GetCollisionBB() const;
    float GetBoundingRadius() const { return m_fBoundingRadius; }
private:
    void Initialise();
    void Shutdown();
public:
    // Defined in Asura_Chunk_Hierarchy.h.
    void Initialise(int iNumberOfVertices, int iNumberOfBones);
    // True if the skin has vertices (then bone 0 is the root and holds no section).
    bool IsSkinnedModel() const { return NumberOfVertices != 0; }
    inline bool GetMarkerPointIndex(unsigned int uHash, int &iIndex) const;
    // Marker point's name hash, 0 if out of range.
    unsigned int GetMarkerPointHashID(int iIndex) const
    {
        if (iIndex < 0 || iIndex >= NumberOfMarkerPoints)
            return 0;
        return MarkerPoint[iIndex].uNameHash;
    }
    bool GetMarkerPositionInRestPose(unsigned int uHash, Asura_Vector_3 *pxPosition, Asura_Matrix_3x3 *pxOrientation) const;
    void CalculateRestPose();
    void CalcRestPoseBone(int bone, const Asura_Matrix_3x3 &parentMat, const Asura_Vector_3 &parentPos);
    const Asura_Hierarchy_Sound *GetSoundPropertiesFromAnimSoundID(int iAnimSoundID) const;
    void SetupBB(bool bUseRestPose);
    void CopyFromRootSkin(const Asura_Hierarchy_Skin *pxRootSkin);
    void SetCollisionBB(const Asura_Bounding_Box &xBB);
    void SetCollisionMesh(Asura_CollisionMesh *pxCollMesh);
    int NumberOfBones;                                      // 0x4
    int NumberOfVertices;                                   // 0x8
    Asura_Hierarchy_Skin_Vertex *VertexData;                // 0xC
    Asura_Hierarchy_Skin_Normal *NormalData;                // 0x10
    Asura_Hierarchy_Section *SectionData;                   // 0x14
    Asura_Hierarchy_SectionBoundingBox *m_pxSectionBoundingBoxData;   // 0x18
    int *ParentBone;                                        // 0x1C
    Asura_Hierarchy_Bone_RestFrame *BoneRestPose;           // 0x20
    Asura_Vector_3 *BoneRestPosition;                       // 0x24
    Asura_Matrix_3x3 *BoneRestOrientation;                  // 0x28
    int *m_piMirroredBone;                                  // 0x2C
    Asura_String Name;                                      // 0x30
    unsigned int m_uNameHashID;                             // 0x3C
    int NumberOfMarkerPoints;                               // 0x40
    Asura_Hierarchy_Marker_Point *MarkerPoint;              // 0x44
    Asura_Hierarchy_Skin *m_pxNextHigherSkin;               // 0x48
    Asura_Hierarchy_Skin *m_pxNextLowerSkin;                // 0x4C
    float m_fMinDistance;                                   // 0x50
    int m_iNumberOfSoundDefns;                              // 0x54
    Asura_Hierarchy_Sound *m_pxSoundDefns;                  // 0x58
    Asura_NameTree *BoneTree;                               // 0x5C
private:
    float m_fBoundingRadius;                                // 0x60
public:
    Asura_Bounding_Box m_xBB;                               // 0x64
private:
    Asura_Collision_Object *m_pxCollisionObject;            // 0x7C
    unsigned int m_bHasCollisionBox:1, m_bHasCollisionMesh:1, m_bHasCustomCollisionBox:1;   // 0x80
public:
    Asura_Mesh *m_pxMesh;                                   // 0x84
};
// Layout checks
typedef char AsuraHierarchySkinSize[sizeof(Asura_Hierarchy_Skin) == 0x88 ? 1 : -1];
typedef char AsuraHierarchySkinName[(unsigned int)&((Asura_Hierarchy_Skin *)0)->Name == 48 ? 1 : -1];
typedef char AsuraHierarchySkinBB[(unsigned int)&((Asura_Hierarchy_Skin *)0)->m_xBB == 100 ? 1 : -1];
typedef char AsuraHierarchySkinMesh[(unsigned int)&((Asura_Hierarchy_Skin *)0)->m_pxMesh == 132 ? 1 : -1];
typedef char AsuraHierarchySkinNameHash[(unsigned int)&((Asura_Hierarchy_Skin *)0)->m_uNameHashID == 60 ? 1 : -1];

// Finds a marker point by its name hash.
inline bool Asura_Hierarchy_Skin::GetMarkerPointIndex(unsigned int uHash, int &iIndex) const
{
    for (int i = 0; i < NumberOfMarkerPoints; i++) {
        if (MarkerPoint[i].uNameHash == uHash) {
            iIndex = i;
            return true;
        }
    }
    return false;
}

class Asura_Comp_Quat_Fast;

// Animation. Name and hash, duration, speed and direction, per-bone anims (plain or compressed), bone lengths, flag
// intervals, sounds, movement data, bounding box, loop point.
class Asura_Hierarchy_Anim {
public:
    // Defined in Asura_Animation.cpp, the handler's file.
    Asura_Hierarchy_Anim();
    ~Asura_Hierarchy_Anim();
    bool HasCompressedKeyFrames() const { return m_uTotalNumberOfCompressedKeyFrames != 0; }
    int GetNumberOfKeyFrames(const unsigned int uBone) const;
    void GetKeyFrameQuat(Asura_Quat &xQuat, const unsigned int uBone, const unsigned int uFrameNumber) const;
    float GetKeyFrameTime(const unsigned int uBone, const unsigned int uFrameNumber) const;
    const Asura_Vector_3 &GetKeyFramePosition(const unsigned int uBone, const unsigned int uFrameNumber) const;
    // Movement data is stored as one extra bone after the skin's bones.
    int GetMovementBoneIndex() const { return m_bHasMovementData ? NumberOfBones : -1; }
    // Animation's movement offset at a time.
    bool GetMovementOffset(const Asura_Hierarchy_Skin *pxSkin, float fTimer, Asura_Vector_3 *pxOutputPos, Asura_Quat *pxOutputQuat, bool bMirrored) const;
    bool GetVelocity(const Asura_Hierarchy_Skin *pxSkin, float fTimer, float fDuration, Asura_Vector_3 *pxOutput,
                     bool bMirrored, bool bReversed) const;
    bool GetAngularVelocity(float fTimer, float fDuration, Asura_Vector_3 *pxOutputAxis, float *pfOutputAngle,
                            bool bMirrored, bool bReversed) const;
    void GetRelativeBonePosition(int iBone, float fTimer, Asura_Vector_3 *pxOutputPos, Asura_Quat *pxOutputQuat) const;
    float GetMovementScale(const Asura_Hierarchy_Skin *pxSkin) const;
    // Defined in Asura_Chunk_Hierarchy.cpp, next to its only user.
    void Initialise(int iNumberOfBones, float fDuration, bool bHasMovementData);
    // One more bone entry when the animation carries movement data.
    int GetBoneArraySize() const { return m_bHasMovementData ? NumberOfBones + 1 : NumberOfBones; }
    void SetLoopPoint(float fLoopPoint);   // defined in Asura_Chunk_Hierarchy.h
    void SetBB(const Asura_Bounding_Box *pxBB);
    const Asura_Bounding_Box *GetBB() const { return m_pxBB; }
    void DetermineMovementScaleBone();
    const Asura_Hierarchy_Sound *GetSoundPropertiesFromAnimSoundID(int iAnimSoundID) const;

    Asura_String Name;                                      // 0x0
    unsigned int m_uHashID;                                 // 0xC
    int NumberOfBones;                                      // 0x10
    float Duration;                                         // 0x14
    float Speed;                                            // 0x18
    float Direction;                                        // 0x1C
    bool IsDeltaAnimation;                                  // 0x20
    bool m_bSharedAnimDeltaPos;                             // 0x21
    bool m_bSharedAnimDeltaOrient;                          // 0x22
    Asura_Hierarchy_Bone_Anim *BoneAnims;                   // 0x24
    float *BoneLengths;                                     // 0x28
    int m_iBoneForMovementScale;                            // 0x2C
    int NumberOfAnimationFlags;                             // 0x30
    Asura_Animation_Flag_Interval *AnimationFlags;          // 0x34
    int m_iNumberOfAnimationSounds;                         // 0x38
    Asura_Animation_Sound *m_pxAnimationSounds;             // 0x3C
    int m_iNumberOfSoundDefns;                              // 0x40
    Asura_Hierarchy_Sound *m_pxSoundDefns;                  // 0x44
    bool m_bHasMovementData;                                // 0x48
    Asura_Hierarchy_Bone *m_pxCompressedBoneData;           // 0x4C
    unsigned int m_uTotalNumberOfCompressedKeyFrames;       // 0x50
    unsigned int m_uTotalNumberOfCompressedBoneOffsets;     // 0x54
    Asura_Comp_Quat_Fast *m_pxCompressedQuatKeyFrames;      // 0x58
    unsigned short *m_pxCompressedTimeKeyFrames;            // 0x5C
    Asura_Vector_3 *m_pxCompressedBoneOffsets;              // 0x60
private:
    Asura_Bounding_Box *m_pxBB;                             // 0x64
    float m_fBoundingRadius;                                // 0x68
    float m_fLoopPoint;                                     // 0x6C
};
typedef char AsuraHierarchyAnimSize[sizeof(Asura_Hierarchy_Anim) == 112 ? 1 : -1];

#endif
