// Hierarchy chunks. Each reader fills one part of the animation system's skins and animations from a resource file:
// animations (plain and compressed), skins and their LODs, marker points, section bounding boxes, sounds.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Hierarchy.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_Animation_System.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_FileAccess.h"
#include "Asura_Hash.h"
#include "Asura_CollisionMesh.h"
#include "Asura_Comp_Quat_Fast.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Header of a version 5 or older animation chunk (264 bytes).
class HierarchyAnimChunk_V5 {
public:
    char szAnimName[128];                       // 0x0
    char szSkinName[128];                       // 0x80
    int iNumberOfBones;                         // 0x100
    float fDuration;                            // 0x104
};

// Older per-bone record of a compressed animation; narrowed into Asura_Hierarchy_Bone when read.
class Asura_Hierarchy_Bone_OldVersion {
public:
    unsigned int m_uNumberOfKeyFrames;          // 0x0
    unsigned int m_uFirstKeyFrameIndex;         // 0x4
    unsigned int m_uNumberOfBoneOffsets;        // 0x8
    unsigned int m_uFirstBoneOffsetIndex;       // 0xC
};

// Finds an animation by its hash.
inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

// Reads an animation chunk.
bool Asura_Chunk_Hierarchy_Anim::Process(int fileHandle) const
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);

    {
        Asura_Hierarchy_Anim *anim;
        int iNumberOfBones;
        float fDuration;

        if (Version >= 6) {
            Asura_FileAccess::ReadData(fileHandle, &iNumberOfBones, 4, false);
            Asura_FileAccess::ReadData(fileHandle, &fDuration, 4, false);

            unsigned int uAnimNameSizeInInts;
            const char *szAnimName = Asura_FileAccess::ReadString(fileHandle, 0, &uAnimNameSizeInInts);

            if (!Asura_Animation_System::s_xHandler.NewAnimation(szAnimName, anim)) {
                Asura_FileAccess::SkipData(fileHandle, Size - (uAnimNameSizeInInts * 4 + 24));
                Asura_ResourceAllocator::PopResource();
                return true;
            }

            anim->Name = szAnimName;
            anim->m_uHashID = Asura_GetHashID(szAnimName);
        } else {
            HierarchyAnimChunk_V5 xData;
            Asura_FileAccess::ReadData(fileHandle, &xData, sizeof(xData), false);
            iNumberOfBones = xData.iNumberOfBones;
            fDuration = xData.fDuration;

            if (!Asura_Animation_System::s_xHandler.NewAnimation(xData.szAnimName, anim)) {
                Asura_FileAccess::SkipData(fileHandle, Size - 280);
                Asura_ResourceAllocator::PopResource();
                return true;
            }

            anim->Name = xData.szAnimName;
            anim->m_uHashID = Asura_GetHashID(xData.szAnimName);
        }

        anim->Initialise(iNumberOfBones, fDuration, (Flags & 0x10) != 0);

        int iBoneArraySize = anim->GetBoneArraySize();
        for (int i = 0; i < iBoneArraySize; i++) {
            int numberOfFrames;

            Asura_FileAccess::ReadData(fileHandle, &numberOfFrames, 4, false);

            if (Version <= 2) {
                anim->BoneAnims[i].Initialise(numberOfFrames, false);
                for (int j = 0; j < numberOfFrames; j++) {
                    Asura_FileAccess::ReadData(fileHandle, &anim->BoneAnims[i].Positions[j], 12, false);
                    Asura_FileAccess::ReadData(fileHandle, &anim->BoneAnims[i].KeyFrames[j].Quat, 16, false);
                    Asura_FileAccess::ReadData(fileHandle, &anim->BoneAnims[i].KeyFrames[j].Time, 4, false);
                }
            } else {
                unsigned char constantOffset;
                Asura_FileAccess::ReadData(fileHandle, &constantOffset, 1, false);
                if (numberOfFrames) {
                    anim->BoneAnims[i].Initialise(numberOfFrames, constantOffset);
                    Asura_FileAccess::ReadData(fileHandle, anim->BoneAnims[i].KeyFrames,
                                               numberOfFrames * sizeof(Asura_Hierarchy_Bone_QuatKeyFrame), false);
                    Asura_FileAccess::ReadData(fileHandle, anim->BoneAnims[i].Positions,
                                               (constantOffset ? 1 : numberOfFrames) * sizeof(Asura_Vector_3), false);
                }
            }
        }

        if (Version >= 2) {
            Asura_FileAccess::ReadData(fileHandle, &anim->Speed, 4, false);
            Asura_FileAccess::ReadData(fileHandle, &anim->Direction, 4, false);
        }

        if (Flags & 1) {
            AsuraNewArray(anim->BoneLengths, anim->NumberOfBones);
            Asura_FileAccess::ReadData(fileHandle, anim->BoneLengths, anim->NumberOfBones * sizeof(float), false);
            anim->DetermineMovementScaleBone();
        }

        if (Version >= 5) {
            Asura_FileAccess::ReadData(fileHandle, &anim->NumberOfAnimationFlags, 4, false);
            if (anim->NumberOfAnimationFlags) {
                AsuraNewArray(anim->AnimationFlags, anim->NumberOfAnimationFlags);
                Asura_FileAccess::ReadData(fileHandle, anim->AnimationFlags,
                                           anim->NumberOfAnimationFlags * sizeof(Asura_Animation_Flag_Interval), false);
            }
        }

        if (Flags & 2) anim->IsDeltaAnimation = true;
        if (Flags & 0x100) anim->m_bSharedAnimDeltaPos = true;
        if (Flags & 0x200) anim->m_bSharedAnimDeltaOrient = true;

        if (Version >= 7) {
            if (Flags & 8) {
                Asura_Bounding_Box xBB;
                Asura_FileAccess::ReadData(fileHandle, &xBB, sizeof(xBB), false);
                anim->SetBB(&xBB);
            }
        }

        if (Version >= 8) {
            float fLoop;
            Asura_FileAccess::ReadData(fileHandle, &fLoop, 4, false);
            anim->SetLoopPoint(fLoop);
        }

        if (Version >= 9) {
            Asura_FileAccess::ReadData(fileHandle, &anim->m_iNumberOfAnimationSounds, 4, false);
            if (anim->m_iNumberOfAnimationSounds) {
                AsuraNewArray(anim->m_pxAnimationSounds, anim->m_iNumberOfAnimationSounds);
                Asura_FileAccess::ReadData(fileHandle, anim->m_pxAnimationSounds,
                                           anim->m_iNumberOfAnimationSounds * sizeof(Asura_Animation_Sound), false);
            }
        }

        if (Version >= 11) {
            if (Flags & 0x40) {
                Asura_FileAccess::SkipData(fileHandle, anim->NumberOfBones * 4);
                for (int i = 0; i < anim->NumberOfBones; i++) {
                    Asura_FileAccess::ReadString(fileHandle, 0, 0);
                }
            }
        }

        if (Version >= 12) {
            if (Flags & 0x80) {
                Asura_FileAccess::SkipData(fileHandle, anim->NumberOfBones * 16);
            }
        }

        if (Version >= 13) {
            if (Flags & 0x400) {
                Asura_FileAccess::SkipData(fileHandle, anim->NumberOfBones * 28);
            }
        }

        if (Version >= 14) {
            if (Flags & 0x800) {
                Asura_FileAccess::SkipData(fileHandle, anim->NumberOfBones * 28);
            }
        }
    }

    Asura_ResourceAllocator::PopResource();
    return true;
}

// Sets up an animation's bones, duration and movement data.
inline void Asura_Hierarchy_Anim::Initialise(int iNumberOfBones, float fDuration, bool bHasMovementData)
{
    NumberOfBones = iNumberOfBones;
    Duration = fDuration;
    m_bHasMovementData = bHasMovementData;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);
    int iBoneArraySize = GetBoneArraySize();
    if (iBoneArraySize == 0) BoneAnims = 0;
    else BoneAnims = new Asura_Hierarchy_Bone_Anim[iBoneArraySize];
    Asura_ResourceAllocator::PopResource();
}

// Reads a skin chunk.
bool Asura_Chunk_Hierarchy_Skin::Process(int fileHandle)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);

    {
        char *pcBuffer;
        char *pcCollisionBuffer;
        const char *skinname = Asura_FileAccess::ReadString(fileHandle, 0, 0);

        Asura_Hierarchy_Skin *skin;
        if (!Asura_Animation_System::s_xHandler.NewSkin(skinname, skin)) {
            Asura_ResourceAllocator::PopResource();
            return false;
        }

        skin->Initialise(NumberOfVertices, NumberOfBones);

        if (NumberOfVertices) {
            Asura_FileAccess::SkipData(fileHandle, NumberOfVertices * 72);
        }

        Asura_FileAccess::ReadData(fileHandle, skin->ParentBone, NumberOfBones * sizeof(int), false);
        Asura_FileAccess::ReadData(fileHandle, skin->BoneRestPose, NumberOfBones * sizeof(Asura_Hierarchy_Bone_RestFrame),
                                   false);

        if (Flags & 1) {
            AsuraNewArray(skin->SectionData, skin->NumberOfBones);
            for (int i = 0; i < skin->NumberOfBones; i++) {
                Asura_FileAccess::ReadString(fileHandle, 0, 0);

                int iSize;
                Asura_FileAccess::ReadData(fileHandle, &iSize, 4, false);
                if (iSize) {
                    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_TEMPORARY);
                    Asura_ResourceAllocator::AllocateMemoryBlock(pcBuffer, iSize, 1, ASURA_ALIGN_4_BYTE);
                    Asura_FileAccess::ReadData(fileHandle, pcBuffer, iSize, false);
                    {
                        const char *pcChunkBufferPos = pcBuffer;
                        skin->SectionData[i].m_pxCollisionMesh = new Asura_CollisionMesh(pcChunkBufferPos);
                    }
                    Asura_ResourceAllocator::DeallocateMemoryBlock(pcBuffer);
                    Asura_ResourceAllocator::PopResource();
                }
            }
        }

        skin->CalculateRestPose();

        if (Version >= 5) {
            if (Flags & 2) {
                Asura_Bounding_Box xBB;
                Asura_FileAccess::ReadData(fileHandle, &xBB, sizeof(xBB), false);
                skin->SetCollisionBB(xBB);
            }
        }

        if (Version >= 6) {
            if (Flags & 4) {
                int iCollisionChunkSize = 0;
                Asura_FileAccess::ReadData(fileHandle, &iCollisionChunkSize, 4, false);
                Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_TEMPORARY);
                Asura_ResourceAllocator::AllocateMemoryBlock(pcCollisionBuffer, iCollisionChunkSize, 1, ASURA_ALIGN_4_BYTE);
                Asura_FileAccess::ReadData(fileHandle, pcCollisionBuffer, iCollisionChunkSize, false);
                {
                    const char *pcBufferCopy = pcCollisionBuffer;
                    skin->SetCollisionMesh(new Asura_CollisionMesh(pcBufferCopy));
                }
                Asura_ResourceAllocator::DeallocateMemoryBlock(pcCollisionBuffer);
                Asura_ResourceAllocator::PopResource();
            }
        }

        if (Version >= 7) {
            AsuraNewArray(skin->m_piMirroredBone, skin->NumberOfBones);
            Asura_FileAccess::ReadData(fileHandle, skin->m_piMirroredBone, NumberOfBones * sizeof(int), false);
        }

        if ((Flags & 0x10) && Version >= 8) {
            Asura_FileAccess::SkipData(fileHandle, NumberOfBones * 28);
        }

        if ((Flags & 0x20) && Version >= 9) {
            Asura_FileAccess::SkipData(fileHandle, NumberOfBones * 4);
        }
    }

    Asura_ResourceAllocator::PopResource();
    return true;
}

// Reads a skin's LOD and attaches it to its root skin.
bool Asura_Chunk_Hierarchy_SkinLOD::Process(int iFileHandle) const
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);

    {
        const char *szRootSkinName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
        Asura_Hierarchy_Skin *pxSkin;
        Asura_Hierarchy_Skin *pxRootSkin = Asura_Animation_System::s_xHandler.GetSkin(szRootSkinName);

        pxSkin = Asura_Hierarchy_System::Project_AllocateSkin();
        pxSkin->CopyFromRootSkin(pxRootSkin);

        pxSkin->Name = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
        pxSkin->m_uNameHashID = Asura_GetHashID(pxSkin->Name.Buffer);
        Asura_FileAccess::ReadData(iFileHandle, &pxSkin->NumberOfVertices, 4, false);

        if (pxSkin->NumberOfVertices) {
            Asura_FileAccess::SkipData(iFileHandle, pxSkin->NumberOfVertices * 72);
        }

        Asura_FileAccess::ReadData(iFileHandle, &pxSkin->m_fMinDistance, 4, false);

        Asura_Hierarchy_Skin *pxParentSkin = pxRootSkin;
        while (pxParentSkin->m_pxNextLowerSkin) {
            pxParentSkin = pxParentSkin->m_pxNextLowerSkin;
        }
        pxParentSkin->m_pxNextLowerSkin = pxSkin;
        pxSkin->m_pxNextHigherSkin = pxParentSkin;
    }

    Asura_ResourceAllocator::PopResource();
    return true;
}

// Reads a skin's marker points.
bool Asura_Chunk_Hierarchy_MarkerPoints::Process(int fileHandle) const
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);

    {
        const char *skinName = Asura_FileAccess::ReadString(fileHandle, 0, 0);

        Asura_Hierarchy_Skin *skin = Asura_Animation_System::s_xHandler.GetSkin(skinName);
        if (!skin) {
            Asura_ResourceAllocator::PopResource();
            return false;
        }

        if (skin->NumberOfMarkerPoints) {
            Asura_ResourceAllocator::PopResource();
            return false;
        }

        skin->NumberOfMarkerPoints = NumberOfMarkerPoints;
        AsuraNewArray(skin->MarkerPoint, skin->NumberOfMarkerPoints);

        Asura_Hierarchy_Marker_Point *marker = skin->MarkerPoint;
        for (int i = 0; i < skin->NumberOfMarkerPoints; i++, marker++) {
            Asura_FileAccess::ReadData(fileHandle, &marker->Position, 12, false);
            Asura_FileAccess::ReadData(fileHandle, &marker->Matrix, 36, false);
            Asura_FileAccess::ReadData(fileHandle, &marker->BoneIndex, 4, false);
            marker->SetName(Asura_FileAccess::ReadString(fileHandle, 0, 0));
        }
    }

    Asura_ResourceAllocator::PopResource();
    return true;
}

// Reads a skin's per-section bounding boxes.
bool Asura_Chunk_Hierarchy_SectionBBs::Process(int iFileHandle) const
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);

    {
        const char *szSkinName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);

        Asura_Hierarchy_Skin *pxSkin = Asura_Animation_System::s_xHandler.GetSkin(szSkinName);
        if (!pxSkin) {
            Asura_ResourceAllocator::PopResource();
            return false;
        }

        if (pxSkin->m_pxSectionBoundingBoxData) {
            Asura_ResourceAllocator::PopResource();
            return false;
        }

        int iBoneCount;
        Asura_FileAccess::ReadData(iFileHandle, &iBoneCount, 4, false);

        if (iBoneCount != pxSkin->NumberOfBones) {
            Asura_ResourceAllocator::PopResource();
            return false;
        }

        AsuraNewArray(pxSkin->m_pxSectionBoundingBoxData, iBoneCount);
        Asura_FileAccess::ReadData(iFileHandle, pxSkin->m_pxSectionBoundingBoxData,
                                   iBoneCount * sizeof(Asura_Hierarchy_SectionBoundingBox), false);

        pxSkin->SetupBB(true);
    }

    Asura_ResourceAllocator::PopResource();
    return true;
}

// Reads an animation's sound definitions.
bool Asura_Chunk_Hierarchy_Sounds::Process(int iFileHandle) const
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);

    {
        const char *pszName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
        int *piNumberOfSoundDefns;
        Asura_Hierarchy_Sound **ppxSoundDefns;

        if (Flags & 1) {
            Asura_Hierarchy_Anim *pxAnim = Asura_Animation_System::s_xHandler.GetAnimByHash(Asura_GetHashID(pszName));
            if (!pxAnim) {
                Asura_ResourceAllocator::PopResource();
                return false;
            }

            if (pxAnim->m_iNumberOfSoundDefns) {
                Asura_ResourceAllocator::PopResource();
                return false;
            }

            piNumberOfSoundDefns = &pxAnim->m_iNumberOfSoundDefns;
            ppxSoundDefns = &pxAnim->m_pxSoundDefns;
        } else {
            Asura_Hierarchy_Skin *pxSkin = Asura_Animation_System::s_xHandler.GetSkin(pszName);
            if (!pxSkin) {
                Asura_ResourceAllocator::PopResource();
                return false;
            }

            if (pxSkin->m_iNumberOfSoundDefns) {
                Asura_ResourceAllocator::PopResource();
                return false;
            }

            piNumberOfSoundDefns = &pxSkin->m_iNumberOfSoundDefns;
            ppxSoundDefns = &pxSkin->m_pxSoundDefns;
        }

        *piNumberOfSoundDefns = m_iNumberOfSoundDefns;
        AsuraNewArray(*ppxSoundDefns, m_iNumberOfSoundDefns);

        Asura_Hierarchy_Sound *pxSound = *ppxSoundDefns;
        for (int i = 0; i < m_iNumberOfSoundDefns; i++, pxSound++) {
            Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_iAnimSoundID, 4, false);

            if (Version < 1) {
                pxSound->m_fVolume = 1.0f;
            } else {
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_fVolume, 4, false);
            }

            if (Version < 2) {
                pxSound->m_fInnerRadius = 1.0f;
                pxSound->m_fOuterRadius = 10.0f;
            } else {
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_fInnerRadius, 4, false);
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_fOuterRadius, 4, false);
            }

            if (Version < 3) {
                pxSound->m_fPitch = 1.0f;
            } else {
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_fPitch, 4, false);
            }

            if (Version < 4) {
                pxSound->m_uSoundEvent = 0;
            } else {
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_uSoundEvent, 4, false);
            }

            const char *pszSoundName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
            pxSound->m_uSoundHash = Asura_GetHashID(pszSoundName);
        }
    }

    Asura_ResourceAllocator::PopResource();
    return true;
}

// Reads a compressed animation chunk.
bool Asura_Chunk_Hierarchy_CompressedAnim::Process(int fileHandle) const
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);

    if (Version > 5) {
        Asura_ResourceAllocator::PopResource();
        return false;
    }

    {
        Asura_Hierarchy_Anim *pxAnim;
        unsigned int uAnimNameSizeInInts;
        const char *szAnimName = Asura_FileAccess::ReadString(fileHandle, 0, &uAnimNameSizeInInts);

        if (!Asura_Animation_System::s_xHandler.NewAnimation(szAnimName, pxAnim)) {
            Asura_FileAccess::SkipData(fileHandle, Size - (uAnimNameSizeInInts * 4 + sizeof(Asura_Chunk_Hierarchy_CompressedAnim)));
            Asura_ResourceAllocator::PopResource();
            return true;
        }

        pxAnim->Name = szAnimName;
        pxAnim->m_uHashID = Asura_GetHashID(szAnimName);
        pxAnim->Duration = m_fDuration;
        pxAnim->Direction = m_fDirection;
        pxAnim->Speed = m_fSpeed;
        pxAnim->NumberOfBones = m_uNumberOfBones;
        pxAnim->m_uTotalNumberOfCompressedKeyFrames = m_uTotalNumberOfKeyFrames;
        pxAnim->m_uTotalNumberOfCompressedBoneOffsets = m_uTotalNumberOfBoneOffsets;
        pxAnim->NumberOfAnimationFlags = m_uNumberOfAnimationFlags;
        pxAnim->m_bHasMovementData = (Flags & 0x10) != 0;
        pxAnim->m_bSharedAnimDeltaPos = (Flags & 0x200) != 0;
        pxAnim->m_bSharedAnimDeltaOrient = (Flags & 0x400) != 0;

        pxAnim->BoneAnims = 0;

        if (Flags & 2) pxAnim->IsDeltaAnimation = true;

        int iBoneArraySize = pxAnim->GetBoneArraySize();

        AsuraNewArray(pxAnim->m_pxCompressedBoneData, iBoneArraySize);
        if (Flags & 0x20) {
            Asura_FileAccess::ReadData(fileHandle, pxAnim->m_pxCompressedBoneData,
                                       iBoneArraySize * sizeof(Asura_Hierarchy_Bone), false);
        } else {
            Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_TEMPORARY);
            Asura_Hierarchy_Bone_OldVersion *pxTempBuffer;
            AsuraNewArray(pxTempBuffer, iBoneArraySize);
            Asura_FileAccess::ReadData(fileHandle, pxTempBuffer, iBoneArraySize * sizeof(Asura_Hierarchy_Bone_OldVersion), false);

            for (int i = 0; i < iBoneArraySize; i++) {
                Asura_Hierarchy_Bone_OldVersion &xOld = pxTempBuffer[i];
                Asura_Hierarchy_Bone *pxBone = &pxAnim->m_pxCompressedBoneData[i];
                if (xOld.m_uNumberOfKeyFrames) {
                    pxBone->m_usNumberOfKeyFrames = xOld.m_uNumberOfKeyFrames;
                    pxBone->m_usFirstKeyFrameIndex = xOld.m_uFirstKeyFrameIndex;
                    pxBone->m_usNumberOfBoneOffsets = xOld.m_uNumberOfBoneOffsets;
                    pxBone->m_usFirstBoneOffsetIndex = xOld.m_uFirstBoneOffsetIndex;
                } else {
                    pxBone->m_usNumberOfKeyFrames = 0;
                    pxBone->m_usFirstKeyFrameIndex = 0;
                    pxBone->m_usNumberOfBoneOffsets = 0;
                    pxBone->m_usFirstBoneOffsetIndex = 0;
                }
            }

            if (pxTempBuffer) delete[] pxTempBuffer;
            Asura_ResourceAllocator::PopResource();
        }

        AsuraNewArray(pxAnim->m_pxCompressedQuatKeyFrames, m_uTotalNumberOfKeyFrames);
        Asura_FileAccess::ReadData(fileHandle, pxAnim->m_pxCompressedQuatKeyFrames,
                                   m_uTotalNumberOfKeyFrames * sizeof(Asura_Comp_Quat_Fast), false);

        if (Version < 5) {
            Asura_Quat xTempQuat;
            Asura_Comp_Quat_Fast *pxCompQuat = pxAnim->m_pxCompressedQuatKeyFrames;
            for (unsigned int i = 0; i < m_uTotalNumberOfKeyFrames; i++) {
                ((Asura_Comp_Quat *)pxCompQuat)->ToQuat(xTempQuat);
                pxCompQuat->FromQuat(xTempQuat);
                pxCompQuat++;
            }
        }

        AsuraNewArray(pxAnim->m_pxCompressedTimeKeyFrames, m_uTotalNumberOfKeyFrames);
        Asura_FileAccess::ReadData(fileHandle, pxAnim->m_pxCompressedTimeKeyFrames,
                                   m_uTotalNumberOfKeyFrames * sizeof(unsigned short), false);

        AsuraNewArray(pxAnim->m_pxCompressedBoneOffsets, m_uTotalNumberOfBoneOffsets);
        Asura_FileAccess::ReadData(fileHandle, pxAnim->m_pxCompressedBoneOffsets,
                                   m_uTotalNumberOfBoneOffsets * sizeof(Asura_Vector_3), false);

        if (Flags & 1) {
            AsuraNewArray(pxAnim->BoneLengths, pxAnim->NumberOfBones);
            Asura_FileAccess::ReadData(fileHandle, pxAnim->BoneLengths, pxAnim->NumberOfBones * sizeof(float), false);
            pxAnim->DetermineMovementScaleBone();
        }

        if (pxAnim->NumberOfAnimationFlags) {
            AsuraNewArray(pxAnim->AnimationFlags, pxAnim->NumberOfAnimationFlags);
            Asura_FileAccess::ReadData(fileHandle, pxAnim->AnimationFlags,
                                       pxAnim->NumberOfAnimationFlags * sizeof(Asura_Animation_Flag_Interval), false);
        }

        if (Version >= 1) {
            if (Flags & 8) {
                Asura_Bounding_Box xBB;
                bool bOk = Asura_FileAccess::ReadData(fileHandle, &xBB, sizeof(xBB), false);
                if (!bOk) {
                    xBB.Reset();
                }
                pxAnim->SetBB(&xBB);
            }
        }

        if (Version >= 2) {
            float fLoop = 0.0f;
            Asura_FileAccess::ReadData(fileHandle, &fLoop, 4, false);
            pxAnim->SetLoopPoint(fLoop);
        }

        if (Version >= 3) {
            Asura_FileAccess::ReadData(fileHandle, &pxAnim->m_iNumberOfAnimationSounds, 4, false);
            if (pxAnim->m_iNumberOfAnimationSounds) {
                AsuraNewArray(pxAnim->m_pxAnimationSounds, pxAnim->m_iNumberOfAnimationSounds);
                Asura_FileAccess::ReadData(fileHandle, pxAnim->m_pxAnimationSounds,
                                           pxAnim->m_iNumberOfAnimationSounds * sizeof(Asura_Animation_Sound), false);
            }
        }
    }

    Asura_ResourceAllocator::PopResource();
    return true;
}
