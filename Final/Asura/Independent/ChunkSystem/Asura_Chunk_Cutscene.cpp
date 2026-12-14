// Cutscene chunks: a cutscene with its name lists and settings, its actors (plain, hierarchy, shape, camera), their
// tracks, the hierarchy attachments and events. Each has a chunk size, save to chunk buffer, write to chunk stream
// and load from file.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Cutscene.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Cutscene.h"
#include "Asura_Cutscene_Actor.h"
#include "Asura_Cutscene_Actor_Camera.h"
#include "Asura_Cutscene_Attachment.h"
#include "Asura_Cutscene_Event.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Cutscene_Track.h"
#include "Asura_FileAccess.h"
#include "Asura_Hash.h"
#include "Asura_Mem.h"
#include "Asura_NameList.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Maths.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Texture_Management.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Cutscene *Asura_Chunk_Cutscene::CurrentCutscene;
int Asura_Chunk_Cutscene::NextActorIndex;
int Asura_Chunk_Cutscene::NextEventIndex;
Asura_Cutscene_Actor *Asura_Chunk_Actor::CurrentActor;
int Asura_Chunk_Actor::NextTrackIndex;

inline int Asura_NameList::GetChunkSize()
{
    int iSize = 2 * sizeof(int);
    for (int i = 0; i < NumEntriesAllocated; i++) {
        if (List[i].MemoryAllocatedInBytes) {
            iSize += sizeof(int);
            iSize += GetName(i).GetSizeInInts() * sizeof(int);
        }
    }
    return iSize;
}

inline void Asura_NameList::SaveToChunk(char *&pcChunkBuffer)
{
    int iLastEntry;
    for (iLastEntry = NumEntriesAllocated - 1; iLastEntry >= 0; iLastEntry--) {
        if (List[iLastEntry].MemoryAllocatedInBytes)
            break;
    }
    *reinterpret_cast<int *>(pcChunkBuffer) = NumEntries;
    pcChunkBuffer += sizeof(int);
    *reinterpret_cast<int *>(pcChunkBuffer) = iLastEntry;
    pcChunkBuffer += sizeof(int);
    for (int i = 0; i < NumEntriesAllocated; i++) {
        if (List[i].MemoryAllocatedInBytes) {
            *reinterpret_cast<int *>(pcChunkBuffer) = i;
            pcChunkBuffer += sizeof(int);
            pcChunkBuffer = reinterpret_cast<char *>(GetName(i).IntCopy(reinterpret_cast<int *>(pcChunkBuffer)));
        }
    }
}

inline void Asura_NameList::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    int iLastEntry;
    for (iLastEntry = NumEntriesAllocated - 1; iLastEntry >= 0; iLastEntry--) {
        if (List[iLastEntry].MemoryAllocatedInBytes)
            break;
    }
    xStream << NumEntries;
    xStream << iLastEntry;
    for (int i = 0; i < NumEntriesAllocated; i++) {
        if (List[i].MemoryAllocatedInBytes) {
            xStream << i;
            xStream << GetName(i);
        }
    }
}

inline void Asura_NameList::LoadFromChunk(int iFileHandle)
{
    Asura_FileAccess::ReadData(iFileHandle, &NumEntries, sizeof(int), false);
    int iLastEntry;
    Asura_FileAccess::ReadData(iFileHandle, &iLastEntry, sizeof(int), false);
    if (iLastEntry >= NumEntriesAllocated) {
        NumEntriesAllocated = iLastEntry + 1;
        delete[] List;
        List = new Asura_String[NumEntriesAllocated];
    }
    for (int i = 0; i < NumEntries; i++) {
        int iIndex;
        Asura_FileAccess::ReadData(iFileHandle, &iIndex, sizeof(int), false);
        List[iIndex] = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
    }
}

inline void Asura_NameList::TidyFilenames()
{
    for (int i = 0; i < NumEntries; i++) {
        if (List[i].MemoryAllocatedInBytes)
            List[i].TidyFilename();
    }
}

// Creates the cutscene named in the file (unless one of that name is already loaded) and loads it.
bool Asura_Chunk_Cutscene::Process(int fileHandle)
{
    const char *name = Asura_FileAccess::ReadString(fileHandle, 0, 0);
    if (Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(Asura_GetHashID(name))) {
        CurrentCutscene = 0;
        return false;
    }
    int iCutsceneType = 0;
    if (Version > 4)
        Asura_FileAccess::ReadData(fileHandle, &iCutsceneType, sizeof(int), false);
    int iUnused = 0;
    if (Version > 5)
        Asura_FileAccess::ReadData(fileHandle, &iUnused, sizeof(int), false);
    Asura_String xName(name);
    Asura_Cutscene *cutscene = Asura_Cutscene::AllocateCutscene(iCutsceneType, xName);
    if (cutscene) {
        Asura_Cutscene_System::s_xHandler.AddCutscene(cutscene);
        cutscene->LoadFromChunk(this, fileHandle);
        CurrentCutscene = cutscene;
        NextActorIndex = 0;
        NextEventIndex = 0;
    } else {
        CurrentCutscene = 0;
        return false;
    }
    return true;
}

void Asura_Cutscene::LoadFromChunk(Asura_Chunk_Cutscene *chunk, int fileHandle)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);
    CutsceneDirectory = Asura_FileAccess::ReadString(fileHandle, 0, 0);
    SoundTrackName = Asura_FileAccess::ReadString(fileHandle, 0, 0);
    UseSoundTrack = !SoundTrackName.IsNull();
    Asura_FileAccess::ReadData(fileHandle, &CutsceneEndTime, sizeof(float), false);
    SkinNames.LoadFromChunk(fileHandle);
    SkinFileNames.LoadFromChunk(fileHandle);
    SkinFileNames.TidyFilenames();
    AnimationNames.LoadFromChunk(fileHandle);
    AnimationFileNames.LoadFromChunk(fileHandle);
    AnimationFileNames.TidyFilenames();
    Asura_FileAccess::ReadData(fileHandle, &m_iCutsceneFlags, sizeof(int), false);
    int iEndCutsceneMessageBlock;
    Asura_FileAccess::ReadData(fileHandle, &iEndCutsceneMessageBlock, sizeof(int), false);
    m_usEndCutsceneMessageBlock = iEndCutsceneMessageBlock;
    if (chunk->Version >= 10 && chunk->Version <= 15)
        Asura_FileAccess::SkipData(fileHandle, sizeof(int));
    int iNumberOfSkipped;
    Asura_FileAccess::ReadData(fileHandle, &iNumberOfSkipped, sizeof(int), false);
    if (iNumberOfSkipped)
        Asura_FileAccess::SkipData(fileHandle, iNumberOfSkipped * sizeof(int));
    Asura_FileAccess::ReadData(fileHandle, &m_fSoundTrackVolume, sizeof(float), false);
    if (chunk->Version > 14)
        Asura_FileAccess::ReadData(fileHandle, &m_fCutsceneStartTime, sizeof(float), false);
    NumberOfActors = chunk->NumberOfActors;
    if (NumberOfActors) {
        if (!NumberOfActors)
            Actors = 0;
        else
            Actors = new Asura_Cutscene_Actor *[NumberOfActors];
        for (int i = 0; i < NumberOfActors; i++)
            Actors[i] = 0;
    }
    NumberOfEvents = chunk->NumberOfEvents;
    if (NumberOfEvents) {
        if (!NumberOfEvents)
            Events = 0;
        else
            Events = new Asura_Cutscene_Event *[NumberOfEvents];
        for (int i = 0; i < NumberOfEvents; i++)
            Events[i] = 0;
    }
    Position = chunk->Position;
    Asura_ResourceAllocator::PopResource();
}

int Asura_Cutscene::GetChunkSize()
{
    if (!UseSoundTrack || !SoundTrackName.MemoryAllocatedInBytes)
        SoundTrackName = "";
    int chunkSize = CutsceneName.GetSizeInInts() * sizeof(int) + 11 * sizeof(int);
    chunkSize += CutsceneDirectory.GetSizeInInts() * sizeof(int);
    chunkSize += SoundTrackName.GetSizeInInts() * sizeof(int);
    chunkSize += sizeof(int);
    chunkSize += SkinNames.GetChunkSize();
    chunkSize += SkinFileNames.GetChunkSize();
    chunkSize += AnimationNames.GetChunkSize();
    chunkSize += AnimationFileNames.GetChunkSize();
    chunkSize += 5 * sizeof(int);
    return chunkSize;
}

void Asura_Cutscene::SaveToChunk(char *&chunkBuffer)
{
    chunkBuffer = reinterpret_cast<char *>(CutsceneName.IntCopy(reinterpret_cast<int *>(chunkBuffer)));
    *reinterpret_cast<int *>(chunkBuffer) = GetCutsceneType();
    chunkBuffer += sizeof(int);
    *reinterpret_cast<int *>(chunkBuffer) = PlaysOnServer;
    chunkBuffer += sizeof(int);
    chunkBuffer = reinterpret_cast<char *>(CutsceneDirectory.IntCopy(reinterpret_cast<int *>(chunkBuffer)));
    chunkBuffer = reinterpret_cast<char *>(SoundTrackName.IntCopy(reinterpret_cast<int *>(chunkBuffer)));
    *reinterpret_cast<float *>(chunkBuffer) = CutsceneEndTime;
    chunkBuffer += sizeof(float);
    SkinNames.SaveToChunk(chunkBuffer);
    SkinFileNames.SaveToChunk(chunkBuffer);
    AnimationNames.SaveToChunk(chunkBuffer);
    AnimationFileNames.SaveToChunk(chunkBuffer);
    *reinterpret_cast<int *>(chunkBuffer) = m_iCutsceneFlags;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<int *>(chunkBuffer) = m_usEndCutsceneMessageBlock;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<int *>(chunkBuffer) = 0;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<float *>(chunkBuffer) = m_fSoundTrackVolume;
    chunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(chunkBuffer) = m_fCutsceneStartTime;
    chunkBuffer += sizeof(float);
}

void Asura_Cutscene::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    int iType = GetCutsceneType();
    int iPlaysOnServer = PlaysOnServer;
    unsigned int uEndCutsceneMessageBlock = m_usEndCutsceneMessageBlock;
    xStream << CutsceneName;
    xStream << iType;
    xStream << iPlaysOnServer;
    xStream << CutsceneDirectory;
    xStream << SoundTrackName;
    xStream << CutsceneEndTime;
    SkinNames.WriteToChunkStream(xStream);
    SkinFileNames.WriteToChunkStream(xStream);
    AnimationNames.WriteToChunkStream(xStream);
    AnimationFileNames.WriteToChunkStream(xStream);
    xStream << m_iCutsceneFlags;
    xStream << uEndCutsceneMessageBlock;
    xStream << 0;
    xStream << m_fSoundTrackVolume;
    xStream << m_fCutsceneStartTime;
}

// Creates and loads the current cutscene's next actor, giving it room for its tracks.
bool Asura_Chunk_Actor::Process(int fileHandle)
{
    if (!Asura_Chunk_Cutscene::CurrentCutscene)
        return false;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);
    Asura_Cutscene_Actor **ppxActors = Asura_Chunk_Cutscene::CurrentCutscene->Actors;
    int iActor = Asura_Chunk_Cutscene::NextActorIndex++;
    ppxActors[iActor] = Asura_Cutscene_Actor::AllocateActor(Type, Asura_Chunk_Cutscene::CurrentCutscene->PlaysOnServer,
                                                            Asura_Chunk_Cutscene::CurrentCutscene);
    ppxActors[iActor]->LoadFromChunk(this, fileHandle);
    ppxActors[iActor]->NumberOfTracks = NumberOfTracks;
    if (NumberOfTracks) {
        Asura_Cutscene_Track **&ppxTracks = ppxActors[iActor]->Tracks;
        if (!NumberOfTracks)
            ppxTracks = 0;
        else
            ppxTracks = new Asura_Cutscene_Track *[NumberOfTracks];
        for (int i = 0; i < NumberOfTracks; i++)
            ppxActors[iActor]->Tracks[i] = 0;
    }
    CurrentActor = ppxActors[iActor];
    NextTrackIndex = 0;
    Asura_ResourceAllocator::PopResource();
    return true;
}

int Asura_Cutscene_Actor::GetChunkSize()
{
    return ActorName.GetSizeInInts() * sizeof(int) + 3 * sizeof(int);
}

void Asura_Cutscene_Actor::SaveToChunk(char *&chunkBuffer)
{
    chunkBuffer = reinterpret_cast<char *>(ActorName.IntCopy(reinterpret_cast<int *>(chunkBuffer)));
    *reinterpret_cast<unsigned int *>(chunkBuffer) = m_uGuid;
    chunkBuffer += sizeof(unsigned int);
    *reinterpret_cast<unsigned int *>(chunkBuffer) = m_uGuidToReplace;
    chunkBuffer += sizeof(unsigned int);
    *reinterpret_cast<unsigned int *>(chunkBuffer) = m_uActorFlags;
    chunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Actor::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << ActorName;
    xStream << m_uGuid;
    xStream << m_uGuidToReplace;
    xStream << m_uActorFlags;
}

void Asura_Cutscene_Actor::LoadFromChunk(Asura_Chunk_Actor *chunk, int fileHandle)
{
    ActorName = Asura_FileAccess::ReadString(fileHandle, 0, 0);
    if (chunk->Version >= 5)
        Asura_FileAccess::ReadData(fileHandle, &m_uGuid, sizeof(unsigned int), false);
    if (chunk->Version >= 14)
        Asura_FileAccess::ReadData(fileHandle, &m_uGuidToReplace, sizeof(unsigned int), false);
    if (chunk->Version >= 12)
        Asura_FileAccess::ReadData(fileHandle, &m_uActorFlags, sizeof(unsigned int), false);
}

int Asura_Cutscene_Actor_Hierarchy::GetChunkSize()
{
    return Asura_Cutscene_Actor::GetChunkSize() + 7 * sizeof(int);
}

void Asura_Cutscene_Actor_Hierarchy::SaveToChunk(char *&chunkBuffer)
{
    Asura_Cutscene_Actor::SaveToChunk(chunkBuffer);
    unsigned int uHierarchyFlagsToSave = m_uHierarchyFlags;
    *reinterpret_cast<int *>(chunkBuffer) = SkinID;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<int *>(chunkBuffer) = AnimID;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<int *>(chunkBuffer) = m_iAnimationFlags;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<float *>(chunkBuffer) = m_fAnimationDelay;
    chunkBuffer += sizeof(float);
    *reinterpret_cast<int *>(chunkBuffer) = m_iNumberOfAttachments;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<unsigned int *>(chunkBuffer) = uHierarchyFlagsToSave;
    chunkBuffer += sizeof(unsigned int);
    *reinterpret_cast<unsigned int *>(chunkBuffer) = m_uTextureHash;
    chunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Actor_Hierarchy::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Actor::WriteToChunkStream(xStream);
    unsigned int uHierarchyFlagsToSave = m_uHierarchyFlags;
    xStream << SkinID;
    xStream << AnimID;
    xStream << m_iAnimationFlags;
    xStream << m_fAnimationDelay;
    xStream << m_iNumberOfAttachments;
    xStream << uHierarchyFlagsToSave;
    xStream << m_uTextureHash;
}

void Asura_Cutscene_Actor_Hierarchy::LoadFromChunk(Asura_Chunk_Actor *chunk, int fileHandle)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);
    Asura_Cutscene_Actor::LoadFromChunk(chunk, fileHandle);
    Asura_FileAccess::ReadData(fileHandle, &SkinID, sizeof(int), false);
    Asura_FileAccess::ReadData(fileHandle, &AnimID, sizeof(int), false);
    Asura_FileAccess::ReadData(fileHandle, &m_iAnimationFlags, sizeof(int), false);
    Asura_FileAccess::ReadData(fileHandle, &m_fAnimationDelay, sizeof(float), false);
    Asura_FileAccess::ReadData(fileHandle, &m_iNumberOfAttachments, sizeof(int), false);
    if (m_iNumberOfAttachments) {
        if (!m_iNumberOfAttachments)
            m_ppxAttachments = 0;
        else
            m_ppxAttachments = new Asura_Cutscene_Attachment *[m_iNumberOfAttachments];
        for (int i = 0; i < m_iNumberOfAttachments; i++)
            m_ppxAttachments[i] = 0;
    }
    Asura_FileAccess::ReadData(fileHandle, &m_uHierarchyFlags, sizeof(unsigned int), false);
    if (chunk->Version >= 11)
        Asura_FileAccess::ReadData(fileHandle, &m_uTextureHash, sizeof(unsigned int), false);
    Asura_ResourceAllocator::PopResource();
}

int Asura_Cutscene_Actor_Shape::GetChunkSize()
{
    return Asura_Cutscene_Actor::GetChunkSize() + 2 * sizeof(int);
}

void Asura_Cutscene_Actor_Shape::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Actor::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uShapeHash;
    pcChunkBuffer += sizeof(unsigned int);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uShapeFlags;
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Actor_Shape::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Actor::WriteToChunkStream(xStream);
    xStream << m_uShapeHash;
    xStream << m_uShapeFlags;
}

void Asura_Cutscene_Actor_Shape::LoadFromChunk(Asura_Chunk_Actor *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Actor::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_uShapeHash, sizeof(unsigned int), false);
    if (pxChunk->Version >= 10)
        Asura_FileAccess::ReadData(iFileHandle, &m_uShapeFlags, sizeof(unsigned int), false);
}

int Asura_Cutscene_Actor_Camera::GetChunkSize()
{
    int iChunkSize = Asura_Cutscene_Actor::GetChunkSize();
    iChunkSize += m_xTargetName.GetSizeInInts() * sizeof(int);
    return iChunkSize + 8 * sizeof(int);
}

void Asura_Cutscene_Actor_Camera::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Actor::SaveToChunk(pcChunkBuffer);
    pcChunkBuffer = reinterpret_cast<char *>(m_xTargetName.IntCopy(reinterpret_cast<int *>(pcChunkBuffer)));
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fInitialFOV;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<int *>(pcChunkBuffer) = m_bHandheldCamera;
    pcChunkBuffer += sizeof(int);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fHandheldFrequency;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fHandheldPitch;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fHandheldRoll;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fHandheldYaw;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fHandheldSpeedScale;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fHandheldMinScale;
    pcChunkBuffer += sizeof(float);
}

void Asura_Cutscene_Actor_Camera::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Actor::WriteToChunkStream(xStream);
    xStream << m_xTargetName;
    xStream << m_fInitialFOV;
    xStream << (unsigned int)m_bHandheldCamera;
    xStream << m_fHandheldFrequency;
    xStream << m_fHandheldPitch;
    xStream << m_fHandheldRoll;
    xStream << m_fHandheldYaw;
    xStream << m_fHandheldSpeedScale;
    xStream << m_fHandheldMinScale;
}

// Older files name no target. The camera then looks at the first camera target among the other actors, or at the
// actor named "Camera Target".
void Asura_Cutscene_Actor_Camera::LoadFromChunk(Asura_Chunk_Actor *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Actor::LoadFromChunk(pxChunk, iFileHandle);
    if (pxChunk->Version >= 12) {
        m_xTargetName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
    } else {
        int i;
        int iNumberOfActors = Cutscene->NumberOfActors;
        for (i = 0; i < iNumberOfActors; i++) {
            Asura_Cutscene_Actor *pxNextActor = Cutscene->Actors[i];
            if (pxNextActor && pxNextActor != this && pxNextActor->Type == ACAT_CameraTarget) {
                m_xTargetName = pxNextActor->ActorName;
                break;
            }
        }
        if (i == iNumberOfActors)
            m_xTargetName = "Camera Target";
    }
    if (pxChunk->Version >= 13)
        Asura_FileAccess::ReadData(iFileHandle, &m_fInitialFOV, sizeof(float), false);
    if (pxChunk->Version >= 15) {
        int iHandheld;
        Asura_FileAccess::ReadData(iFileHandle, &iHandheld, sizeof(int), false);
        m_bHandheldCamera = iHandheld != 0;
        Asura_FileAccess::ReadData(iFileHandle, &m_fHandheldFrequency, sizeof(float), false);
        Asura_FileAccess::ReadData(iFileHandle, &m_fHandheldPitch, sizeof(float), false);
        Asura_FileAccess::ReadData(iFileHandle, &m_fHandheldRoll, sizeof(float), false);
        Asura_FileAccess::ReadData(iFileHandle, &m_fHandheldYaw, sizeof(float), false);
        Asura_FileAccess::ReadData(iFileHandle, &m_fHandheldSpeedScale, sizeof(float), false);
        Asura_FileAccess::ReadData(iFileHandle, &m_fHandheldMinScale, sizeof(float), false);
    }
}

void Asura_Cutscene_Track::LoadFromChunkBuffer(int iFileHandle, int iNumberOfPoints, int iVersion, int iChunkFlags)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);
    if (iVersion >= 7) {
        Asura_FileAccess::ReadData(iFileHandle, &iVersion, sizeof(int), false);
        Asura_FileAccess::ReadData(iFileHandle, &iNumberOfPoints, sizeof(int), false);
    }
    TrackName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_TEMPORARY);
    Asura_Vector_3 *points = !iNumberOfPoints ? 0 : new Asura_Vector_3[iNumberOfPoints];
    Asura_FileAccess::ReadData(iFileHandle, points, iNumberOfPoints * sizeof(Asura_Vector_3), false);
    SetPoints(iNumberOfPoints, points);
    if (points)
        delete[] points;
    Asura_ResourceAllocator::PopResource();
    Asura_FileAccess::ReadData(iFileHandle, PointArrivalTimes, iNumberOfPoints * sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, PointFlags, iNumberOfPoints * sizeof(int), false);
    if (iVersion >= 7) {
        int iNumberOfPointDurations = 0;
        Asura_FileAccess::ReadData(iFileHandle, &iNumberOfPointDurations, sizeof(int), false);
        if (iNumberOfPointDurations > 0) {
            if (!iNumberOfPointDurations)
                PointDurations = 0;
            else
                PointDurations = new float[iNumberOfPointDurations];
            Asura_FileAccess::ReadData(iFileHandle, PointDurations, iNumberOfPointDurations * sizeof(float), false);
        }
    } else {
        if (iChunkFlags & 1) {
            if (!iNumberOfPoints)
                PointDurations = 0;
            else
                PointDurations = new float[iNumberOfPoints];
            Asura_FileAccess::ReadData(iFileHandle, PointDurations, iNumberOfPoints * sizeof(float), false);
        }
    }
    Asura_FileAccess::ReadData(iFileHandle, &m_uTrackFlags, sizeof(unsigned int), false);
    Asura_FileAccess::ReadData(iFileHandle, m_pxPointOrientations, iNumberOfPoints * sizeof(Asura_Quat), false);
    CalculateLengths();
    Asura_ResourceAllocator::PopResource();
}

// Creates the current actor's next track; tracks from old files take the actor's default track flags.
bool Asura_Chunk_CutsceneTrack::Process(int iFileHandle)
{
    if (!Asura_Chunk_Cutscene::CurrentCutscene)
        return false;
    Asura_Cutscene_Track *&pxTrack = Asura_Chunk_Actor::CurrentActor->Tracks[Asura_Chunk_Actor::NextTrackIndex++];
    pxTrack = new Asura_Cutscene_Track;
    pxTrack->LoadFromChunkBuffer(iFileHandle, NumberOfPoints, Version, Flags);
    if (Version < 6 && Asura_Chunk_Actor::CurrentActor)
        pxTrack->m_uTrackFlags |= Asura_Chunk_Actor::CurrentActor->GetDefaultTrackFlags();
    return true;
}

inline int Asura_NameList::AddName(const Asura_String &xName)
{
    if (!xName.MemoryAllocatedInBytes)
        return -1;
    if (NumEntries < NumEntriesAllocated) {
        for (int i = 0; i < NumEntriesAllocated; i++) {
            if (!List[i].MemoryAllocatedInBytes) {
                NumEntries++;
                List[i] = xName;
                return i;
            }
        }
        return -1;
    }
    NumEntriesAllocated *= 2;
    Asura_String *pxNewList = new Asura_String[NumEntriesAllocated];
    for (int i = 0; i < NumEntries; i++)
        pxNewList[i] = List[i];
    pxNewList[NumEntries++] = xName;
    delete[] List;
    List = pxNewList;
    return NumEntries - 1;
}

// Actor's first free attachment slot, or its first slot if none is free.
static inline Asura_Cutscene_Attachment **FirstFreeAttachmentSlot(Asura_Cutscene_Actor_Hierarchy *pxActor)
{
    for (int i = 0; i < pxActor->m_iNumberOfAttachments; i++) {
        if (!pxActor->m_ppxAttachments[i])
            return &pxActor->m_ppxAttachments[i];
    }
    return &pxActor->m_ppxAttachments[0];
}

// Creates and loads the current hierarchy actor's next attachment in its first free slot.
bool Asura_Chunk_CutsceneAttachment::Process(int iFileHandle)
{
    if (!Asura_Chunk_Cutscene::CurrentCutscene)
        return false;
    Asura_Cutscene_Actor_Hierarchy *pxActor =
        static_cast<Asura_Cutscene_Actor_Hierarchy *>(Asura_Chunk_Actor::CurrentActor);
    Asura_Cutscene_Attachment **ppxSlot = FirstFreeAttachmentSlot(pxActor);
    Asura_Cutscene_Attachment *pxAttachment = Asura_Cutscene_Attachment::AllocateAttachment(pxActor, m_iType);
    *ppxSlot = pxAttachment;
    pxAttachment->LoadFromChunk(this, iFileHandle);
    return true;
}

int Asura_Cutscene_Attachment::GetChunkSize()
{
    if (!m_xMarkerName.MemoryAllocatedInBytes)
        m_xMarkerName = "";
    if (!m_xName.MemoryAllocatedInBytes)
        m_xName = "";
    int iSize = m_xMarkerName.GetSizeInInts() * sizeof(int);
    iSize += m_xName.GetSizeInInts() * sizeof(int);
    return iSize + 2 * sizeof(int);
}

void Asura_Cutscene_Attachment::SaveToChunk(char *&pcChunkBuffer)
{
    pcChunkBuffer = reinterpret_cast<char *>(m_xMarkerName.IntCopy(reinterpret_cast<int *>(pcChunkBuffer)));
    pcChunkBuffer = reinterpret_cast<char *>(m_xName.IntCopy(reinterpret_cast<int *>(pcChunkBuffer)));
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uID;
    pcChunkBuffer += sizeof(unsigned int);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uFlags;
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Attachment::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << m_xMarkerName;
    xStream << m_xName;
    xStream << m_uID;
    xStream << m_uFlags;
}

void Asura_Cutscene_Attachment::LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle)
{
    m_xMarkerName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
    if (pxChunk->Version >= 1) {
        m_xName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
        Asura_FileAccess::ReadData(iFileHandle, &m_uID, sizeof(unsigned int), false);
        Asura_FileAccess::ReadData(iFileHandle, &m_uFlags, sizeof(unsigned int), false);
    }
}

int Asura_Cutscene_Attachment_Hierarchy::GetChunkSize()
{
    return Asura_Cutscene_Attachment::GetChunkSize() + 2 * sizeof(int);
}

void Asura_Cutscene_Attachment_Hierarchy::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Attachment::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<int *>(pcChunkBuffer) = m_iSkinID;
    pcChunkBuffer += sizeof(int);
    *reinterpret_cast<int *>(pcChunkBuffer) = m_iAnimID;
    pcChunkBuffer += sizeof(int);
}

void Asura_Cutscene_Attachment_Hierarchy::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Attachment::WriteToChunkStream(xStream);
    xStream << m_iSkinID;
    xStream << m_iAnimID;
}

void Asura_Cutscene_Attachment_Hierarchy::LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Attachment::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_iSkinID, sizeof(int), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_iAnimID, sizeof(int), false);
}

int Asura_Cutscene_Attachment_Shape::GetChunkSize()
{
    return Asura_Cutscene_Attachment::GetChunkSize() + sizeof(unsigned int);
}

void Asura_Cutscene_Attachment_Shape::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Attachment::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_xShapeInstance.m_uShapeHashID;
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Attachment_Shape::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    unsigned int uShapeHash = m_xShapeInstance.m_uShapeHashID;
    Asura_Cutscene_Attachment::WriteToChunkStream(xStream);
    xStream << uShapeHash;
}

void Asura_Cutscene_Attachment_Shape::LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Attachment::LoadFromChunk(pxChunk, iFileHandle);
    unsigned int uID;
    Asura_FileAccess::ReadData(iFileHandle, &uID, sizeof(unsigned int), false);
    m_xShapeInstance.SetShape(uID);
}

int Asura_Cutscene_Attachment_Actor::GetChunkSize()
{
    if (!m_xAttachedActorName.MemoryAllocatedInBytes)
        m_xAttachedActorName = "";
    int iChunkSize = Asura_Cutscene_Attachment::GetChunkSize();
    iChunkSize += m_xAttachedActorName.GetSizeInInts() * sizeof(int);
    return iChunkSize;
}

void Asura_Cutscene_Attachment_Actor::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Attachment::SaveToChunk(pcChunkBuffer);
    pcChunkBuffer = reinterpret_cast<char *>(m_xAttachedActorName.IntCopy(reinterpret_cast<int *>(pcChunkBuffer)));
}

void Asura_Cutscene_Attachment_Actor::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Attachment::WriteToChunkStream(xStream);
    xStream << m_xAttachedActorName;
}

void Asura_Cutscene_Attachment_Actor::LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Attachment::LoadFromChunk(pxChunk, iFileHandle);
    m_xAttachedActorName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
}

int Asura_Cutscene_Attachment_Entity::GetChunkSize()
{
    return Asura_Cutscene_Attachment::GetChunkSize() + sizeof(unsigned int);
}

void Asura_Cutscene_Attachment_Entity::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Attachment::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uEntityGUID;
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Attachment_Entity::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Attachment::WriteToChunkStream(xStream);
    xStream << m_uEntityGUID;
}

void Asura_Cutscene_Attachment_Entity::LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Attachment::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_uEntityGUID, sizeof(unsigned int), false);
}

int Asura_Cutscene_Attachment_Corona::GetChunkSize()
{
    return Asura_Cutscene_Attachment::GetChunkSize() + 6 * sizeof(int);
}

void Asura_Cutscene_Attachment_Corona::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Attachment::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fRed;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fGreen;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fBlue;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fSize;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uCoronaFlags;
    pcChunkBuffer += sizeof(unsigned int);
    *reinterpret_cast<int *>(pcChunkBuffer) = m_iTextureIDForSave;
    pcChunkBuffer += sizeof(int);
}

void Asura_Cutscene_Attachment_Corona::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Attachment::WriteToChunkStream(xStream);
    xStream << m_fRed;
    xStream << m_fGreen;
    xStream << m_fBlue;
    xStream << m_fSize;
    xStream << m_uCoronaFlags;
    xStream << m_iTextureIDForSave;
}

void Asura_Cutscene_Attachment_Corona::LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Attachment::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_fRed, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fGreen, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fBlue, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fSize, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_uCoronaFlags, sizeof(unsigned int), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_iTextureID, sizeof(int), false);
    if (m_iTextureID != -1)
        m_iTextureID = Asura_Texture_Management::ConvertIndex(m_iTextureID);
}

int Asura_Cutscene_Attachment_PFX::GetChunkSize()
{
    return Asura_Cutscene_Attachment::GetChunkSize() + sizeof(unsigned int);
}

void Asura_Cutscene_Attachment_PFX::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Attachment::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uEffectTemplateHash;
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Attachment_PFX::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Attachment::WriteToChunkStream(xStream);
    xStream << m_uEffectTemplateHash;
}

void Asura_Cutscene_Attachment_PFX::LoadFromChunk(const Asura_Chunk_CutsceneAttachment *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Attachment::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_uEffectTemplateHash, sizeof(unsigned int), false);
}

// Creates the next event of the current cutscene and loads it.
bool Asura_Chunk_CutsceneEvent::Process(int fileHandle)
{
    if (!Asura_Chunk_Cutscene::CurrentCutscene)
        return false;
    Asura_Cutscene_Event **ppxEvents = Asura_Chunk_Cutscene::CurrentCutscene->Events;
    int iEvent = Asura_Chunk_Cutscene::NextEventIndex++;
    ppxEvents[iEvent] = Asura_Cutscene_Event::AllocateEvent(Type, Asura_Chunk_Cutscene::CurrentCutscene);
    ppxEvents[iEvent]->m_fTriggerTime = TriggerTime;
    ppxEvents[iEvent]->LoadFromChunk(this, fileHandle);
    return true;
}

// Actor of the loading cutscene with this name (case-insensitive compare), or none.
static inline Asura_Cutscene_Actor *FindLoadingActor(const Asura_String &xName)
{
    for (int i = 0; i < Asura_Chunk_Cutscene::CurrentCutscene->NumberOfActors; i++) {
        if (xName.Compare(Asura_Chunk_Cutscene::CurrentCutscene->Actors[i]->ActorName, true) == 0)
            return Asura_Chunk_Cutscene::CurrentCutscene->Actors[i];
    }
    return 0;
}

int Asura_Cutscene_Event::GetChunkSize()
{
    int chunkSize = m_xTargetActorName.GetSizeInInts() * sizeof(int) + 7 * sizeof(int);
    chunkSize += m_xAnimationFlagActorName.GetSizeInInts() * sizeof(int);
    return chunkSize + 4 * sizeof(int);
}

void Asura_Cutscene_Event::SaveToChunk(char *&chunkBuffer)
{
    chunkBuffer = reinterpret_cast<char *>(m_xTargetActorName.IntCopy(reinterpret_cast<int *>(chunkBuffer)));
    *reinterpret_cast<int *>(chunkBuffer) = m_iParentEventIndex;
    chunkBuffer += sizeof(int);
    chunkBuffer = reinterpret_cast<char *>(m_xAnimationFlagActorName.IntCopy(reinterpret_cast<int *>(chunkBuffer)));
    *reinterpret_cast<int *>(chunkBuffer) = m_iAnimationFlag;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<unsigned int *>(chunkBuffer) = m_uEventFlags;
    chunkBuffer += sizeof(unsigned int);
    *reinterpret_cast<int *>(chunkBuffer) = m_iEnableID;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<int *>(chunkBuffer) = 0;
    chunkBuffer += sizeof(int);
}

void Asura_Cutscene_Event::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << m_xTargetActorName;
    xStream << m_iParentEventIndex;
    xStream << m_xAnimationFlagActorName;
    xStream << m_iAnimationFlag;
    xStream << m_uEventFlags;
    xStream << m_iEnableID;
    xStream << 0;
}

void Asura_Cutscene_Event::LoadFromChunk(Asura_Chunk_CutsceneEvent *chunk, int fileHandle)
{
    m_xTargetActorName = Asura_FileAccess::ReadString(fileHandle, 0, 0);
    if (chunk->Version >= 4)
        Asura_FileAccess::ReadData(fileHandle, &m_iParentEventIndex, sizeof(int), false);
    if (chunk->Version >= 8) {
        m_xAnimationFlagActorName = Asura_FileAccess::ReadString(fileHandle, 0, 0);
        Asura_FileAccess::ReadData(fileHandle, &m_iAnimationFlag, sizeof(int), false);
    }
    if (chunk->Version >= 10)
        Asura_FileAccess::ReadData(fileHandle, &m_uEventFlags, sizeof(unsigned int), false);
    if (chunk->Version >= 11)
        Asura_FileAccess::ReadData(fileHandle, &m_iEnableID, sizeof(int), false);
    if (m_xTargetActorName.LengthInCharacters)
        m_pxTargetActor = FindLoadingActor(m_xTargetActorName);
    if (m_xAnimationFlagActorName.LengthInCharacters)
        m_pxAnimationFlagActor = FindLoadingActor(m_xAnimationFlagActorName);
    if (chunk->Version >= 9) {
        int iToolsDataSize;
        Asura_FileAccess::ReadData(fileHandle, &iToolsDataSize, sizeof(int), false);
        if (iToolsDataSize)
            Asura_FileAccess::SkipData(fileHandle, iToolsDataSize);
    }
}

int Asura_Cutscene_Event_AnimationChange::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + 5 * sizeof(int);
}

void Asura_Cutscene_Event_AnimationChange::SaveToChunk(char *&chunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(chunkBuffer);
    *reinterpret_cast<int *>(chunkBuffer) = m_iAnimationFlags;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<float *>(chunkBuffer) = m_fTweenDuration;
    chunkBuffer += sizeof(float);
    *reinterpret_cast<int *>(chunkBuffer) = m_iAnimationIndex;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<float *>(chunkBuffer) = m_fStartTimer;
    chunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(chunkBuffer) = m_fEndTimer;
    chunkBuffer += sizeof(float);
}

void Asura_Cutscene_Event_AnimationChange::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_iAnimationFlags;
    xStream << m_fTweenDuration;
    xStream << m_iAnimationIndex;
    xStream << m_fStartTimer;
    xStream << m_fEndTimer;
}

// Pre-version-5 files name the animation and its file; both go on the cutscene's lists.
void Asura_Cutscene_Event_AnimationChange::LoadFromChunk(Asura_Chunk_CutsceneEvent *chunk, int fileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(chunk, fileHandle);
    if (chunk->Version < 5) {
        Asura_String xAnimationName;
        Asura_String xAnimationFileName("");
        Asura_FileAccess::ReadData(fileHandle, &m_iAnimationFlags, sizeof(int), false);
        xAnimationName = Asura_FileAccess::ReadString(fileHandle, 0, 0);
        if (chunk->Version >= 2)
            Asura_FileAccess::ReadData(fileHandle, &m_fTweenDuration, sizeof(float), false);
        if (chunk->Version >= 3)
            xAnimationFileName = Asura_FileAccess::ReadString(fileHandle, 0, 0);
        if (!xAnimationName.IsNull()) {
            m_iAnimationIndex = Asura_Chunk_Cutscene::CurrentCutscene->AnimationNames.AddName(xAnimationName);
            Asura_Chunk_Cutscene::CurrentCutscene->AnimationFileNames.AddName(xAnimationFileName);
        }
    } else {
        Asura_FileAccess::ReadData(fileHandle, &m_iAnimationFlags, sizeof(int), false);
        Asura_FileAccess::ReadData(fileHandle, &m_fTweenDuration, sizeof(float), false);
        Asura_FileAccess::ReadData(fileHandle, &m_iAnimationIndex, sizeof(int), false);
    }
    if (chunk->Version >= 7) {
        Asura_FileAccess::ReadData(fileHandle, &m_fStartTimer, sizeof(float), false);
        Asura_FileAccess::ReadData(fileHandle, &m_fEndTimer, sizeof(float), false);
    }
}

int Asura_Cutscene_Event_SecondaryAnimation::GetChunkSize()
{
    return Asura_Cutscene_Event_AnimationChange::GetChunkSize() + 2 * sizeof(int);
}

void Asura_Cutscene_Event_SecondaryAnimation::SaveToChunk(char *&chunkBuffer)
{
    Asura_Cutscene_Event_AnimationChange::SaveToChunk(chunkBuffer);
    *reinterpret_cast<float *>(chunkBuffer) = m_fWeight;
    chunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(chunkBuffer) = m_fDuration;
    chunkBuffer += sizeof(float);
}

void Asura_Cutscene_Event_SecondaryAnimation::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event_AnimationChange::WriteToChunkStream(xStream);
    xStream << m_fWeight;
    xStream << m_fDuration;
}

void Asura_Cutscene_Event_SecondaryAnimation::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event_AnimationChange::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_fWeight, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fDuration, sizeof(float), false);
}

int Asura_Cutscene_Event_TextureAnimation::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + 3 * sizeof(int);
}

void Asura_Cutscene_Event_TextureAnimation::SaveToChunk(char *&chunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(chunkBuffer);
    *reinterpret_cast<int *>(chunkBuffer) = m_iSequence;
    chunkBuffer += sizeof(int);
    *reinterpret_cast<float *>(chunkBuffer) = m_fSpeed;
    chunkBuffer += sizeof(float);
    *reinterpret_cast<unsigned int *>(chunkBuffer) = m_uTextureAnimFlags;
    chunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Event_TextureAnimation::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_iSequence;
    xStream << m_fSpeed;
    xStream << m_uTextureAnimFlags;
}

void Asura_Cutscene_Event_TextureAnimation::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_iSequence, sizeof(int), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fSpeed, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_uTextureAnimFlags, sizeof(unsigned int), false);
}

int Asura_Cutscene_Event_TimeScale::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + sizeof(float);
}

void Asura_Cutscene_Event_TimeScale::SaveToChunk(char *&chunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(chunkBuffer);
    *reinterpret_cast<float *>(chunkBuffer) = m_fTimeScale;
    chunkBuffer += sizeof(float);
}

void Asura_Cutscene_Event_TimeScale::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_fTimeScale;
}

void Asura_Cutscene_Event_TimeScale::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_fTimeScale, sizeof(float), false);
}

int Asura_Cutscene_Event_FieldOfView::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + 2 * sizeof(float);
}

void Asura_Cutscene_Event_FieldOfView::SaveToChunk(char *&chunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(chunkBuffer);
    *reinterpret_cast<float *>(chunkBuffer) = m_fDuration;
    chunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(chunkBuffer) = m_fFinalFOV;
    chunkBuffer += sizeof(float);
}

void Asura_Cutscene_Event_FieldOfView::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_fDuration;
    xStream << m_fFinalFOV;
}

void Asura_Cutscene_Event_FieldOfView::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_fDuration, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fFinalFOV, sizeof(float), false);
}

int Asura_Cutscene_Event_Trigger::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + sizeof(int);
}

// Message block stored as two halves of a word; the second is always zero.
void Asura_Cutscene_Event_Trigger::SaveToChunk(char *&chunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(chunkBuffer);
    unsigned short ausMessageBlock[2];
    memset(ausMessageBlock, 0, sizeof(ausMessageBlock));
    ausMessageBlock[0] = m_sMessageBlock;
    *reinterpret_cast<unsigned short *>(chunkBuffer) = ausMessageBlock[0];
    chunkBuffer += sizeof(unsigned short);
    *reinterpret_cast<unsigned short *>(chunkBuffer) = ausMessageBlock[1];
    chunkBuffer += sizeof(unsigned short);
}

void Asura_Cutscene_Event_Trigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    unsigned short ausMessageBlock[2];
    memset(ausMessageBlock, 0, sizeof(ausMessageBlock));
    ausMessageBlock[0] = m_sMessageBlock;
    xStream << ausMessageBlock[0];
    xStream << ausMessageBlock[1];
}

void Asura_Cutscene_Event_Trigger::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    unsigned short ausMessageBlock[2];
    Asura_FileAccess::ReadData(iFileHandle, ausMessageBlock, sizeof(ausMessageBlock), false);
    m_sMessageBlock = ausMessageBlock[0];
}

int Asura_Cutscene_Event_LoopBack::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + 2 * sizeof(int);
}

void Asura_Cutscene_Event_LoopBack::SaveToChunk(char *&chunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(chunkBuffer);
    *reinterpret_cast<float *>(chunkBuffer) = m_fNumSecondsToLoopBack;
    chunkBuffer += sizeof(float);
    *reinterpret_cast<int *>(chunkBuffer) = m_iEventToLoopBackTo;
    chunkBuffer += sizeof(int);
}

void Asura_Cutscene_Event_LoopBack::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_fNumSecondsToLoopBack;
    xStream << m_iEventToLoopBackTo;
}

void Asura_Cutscene_Event_LoopBack::LoadFromChunk(Asura_Chunk_CutsceneEvent *chunk, int fileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(chunk, fileHandle);
    Asura_FileAccess::ReadData(fileHandle, &m_fNumSecondsToLoopBack, sizeof(float), false);
    if (chunk->Version >= 6)
        Asura_FileAccess::ReadData(fileHandle, &m_iEventToLoopBackTo, sizeof(int), false);
}

int Asura_Cutscene_Event_Attachment::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + sizeof(unsigned int);
}

void Asura_Cutscene_Event_Attachment::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uAttachmentID;
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Event_Attachment::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_uAttachmentID;
}

void Asura_Cutscene_Event_Attachment::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_uAttachmentID, sizeof(unsigned int), false);
}

// Only the attachments with a control type are stored.
int Asura_Cutscene_Event_AttachmentControl::GetChunkSize()
{
    int iChunkSize = Asura_Cutscene_Event::GetChunkSize() + sizeof(unsigned int);
    unsigned int uNumToSave = 0;
    for (unsigned int i = 0; i < m_uNumAttachments; i++) {
        if (m_pxAttachments[i].m_uType)
            uNumToSave++;
    }
    return iChunkSize + uNumToSave * 2 * sizeof(unsigned int);
}

void Asura_Cutscene_Event_AttachmentControl::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(pcChunkBuffer);
    unsigned int uNumToSave = 0;
    for (unsigned int i = 0; i < m_uNumAttachments; i++) {
        if (m_pxAttachments[i].m_uType)
            uNumToSave++;
    }
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = uNumToSave;
    pcChunkBuffer += sizeof(unsigned int);
    for (unsigned int i = 0; i < m_uNumAttachments; i++) {
        if (m_pxAttachments[i].m_uType) {
            *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_pxAttachments[i].m_uID;
            pcChunkBuffer += sizeof(unsigned int);
            *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_pxAttachments[i].m_uType;
            pcChunkBuffer += sizeof(unsigned int);
        }
    }
}

void Asura_Cutscene_Event_AttachmentControl::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    unsigned int uNumToSave = 0;
    for (unsigned int i = 0; i < m_uNumAttachments; i++) {
        if (m_pxAttachments[i].m_uType)
            uNumToSave++;
    }
    xStream << uNumToSave;
    for (unsigned int i = 0; i < m_uNumAttachments; i++) {
        if (m_pxAttachments[i].m_uType) {
            xStream << m_pxAttachments[i].m_uID;
            xStream << m_pxAttachments[i].m_uType;
        }
    }
}

void Asura_Cutscene_Event_AttachmentControl::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_uNumAttachments, sizeof(unsigned int), false);
    m_pxAttachments = m_uNumAttachments ? new Asura_Cutscene_Event_AttachmentControl_Attachment[m_uNumAttachments] : 0;
    for (unsigned int i = 0; i < m_uNumAttachments; i++) {
        Asura_FileAccess::ReadData(iFileHandle, &m_pxAttachments[i].m_uID, sizeof(unsigned int), false);
        Asura_FileAccess::ReadData(iFileHandle, &m_pxAttachments[i].m_uType, sizeof(unsigned int), false);
    }
}

int Asura_Cutscene_Event_Beam::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + 28 * sizeof(int);
}

void Asura_Cutscene_Event_Beam::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<Asura_Vector_3 *>(pcChunkBuffer) = m_xParam.m_xInitialPosition - Asura_Maths::ZeroVector3;
    pcChunkBuffer += sizeof(Asura_Vector_3);
    *reinterpret_cast<Asura_Vector_3 *>(pcChunkBuffer) = m_xParam.m_xEndPosition - Asura_Maths::ZeroVector3;
    pcChunkBuffer += sizeof(Asura_Vector_3);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_xParam.m_xTemplate.uTileHashID;
    pcChunkBuffer += sizeof(unsigned int);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.fInitialRadius;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.fEndRadius;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.fNearSpeed;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.fFarSpeed;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_fDuration;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[0];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[1];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[2];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[3];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[0];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[1];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[2];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[3];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xEndNearColour.m_afChannels[0];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xEndNearColour.m_afChannels[1];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xEndNearColour.m_afChannels[2];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xEndNearColour.m_afChannels[3];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xEndFarColour.m_afChannels[0];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xEndFarColour.m_afChannels[1];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xEndFarColour.m_afChannels[2];
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_xParam.m_xTemplate.xEndFarColour.m_afChannels[3];
    pcChunkBuffer += sizeof(float);
}

void Asura_Cutscene_Event_Beam::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_xParam.m_xInitialPosition;
    xStream << m_xParam.m_xEndPosition;
    xStream << m_xParam.m_xTemplate.uTileHashID;
    xStream << m_xParam.m_xTemplate.fInitialRadius;
    xStream << m_xParam.m_xTemplate.fEndRadius;
    xStream << m_xParam.m_xTemplate.fNearSpeed;
    xStream << m_xParam.m_xTemplate.fFarSpeed;
    xStream << m_xParam.m_fDuration;
    xStream << m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[0];
    xStream << m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[1];
    xStream << m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[2];
    xStream << m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[3];
    xStream << m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[0];
    xStream << m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[1];
    xStream << m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[2];
    xStream << m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[3];
    xStream << m_xParam.m_xTemplate.xEndNearColour.m_afChannels[0];
    xStream << m_xParam.m_xTemplate.xEndNearColour.m_afChannels[1];
    xStream << m_xParam.m_xTemplate.xEndNearColour.m_afChannels[2];
    xStream << m_xParam.m_xTemplate.xEndNearColour.m_afChannels[3];
    xStream << m_xParam.m_xTemplate.xEndFarColour.m_afChannels[0];
    xStream << m_xParam.m_xTemplate.xEndFarColour.m_afChannels[1];
    xStream << m_xParam.m_xTemplate.xEndFarColour.m_afChannels[2];
    xStream << m_xParam.m_xTemplate.xEndFarColour.m_afChannels[3];
}

void Asura_Cutscene_Event_Beam::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xInitialPosition, sizeof(Asura_Vector_3), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xEndPosition, sizeof(Asura_Vector_3), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.uTileHashID, sizeof(unsigned int), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.fInitialRadius, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.fEndRadius, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.fNearSpeed, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.fFarSpeed, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_fDuration, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[0], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[1], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[2], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[3], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[0], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[1], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[2], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[3], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xEndNearColour.m_afChannels[0], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xEndNearColour.m_afChannels[1], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xEndNearColour.m_afChannels[2], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xEndNearColour.m_afChannels[3], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xEndFarColour.m_afChannels[0], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xEndFarColour.m_afChannels[1], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xEndFarColour.m_afChannels[2], sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_xParam.m_xTemplate.xEndFarColour.m_afChannels[3], sizeof(float), false);
}

int Asura_Cutscene_Event_Fade::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + 5 * sizeof(int);
}

void Asura_Cutscene_Event_Fade::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fRed;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fGreen;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fBlue;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fDuration;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uFlags;
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_Cutscene_Event_Fade::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_fRed;
    xStream << m_fGreen;
    xStream << m_fBlue;
    xStream << m_fDuration;
    xStream << m_uFlags;
}

void Asura_Cutscene_Event_Fade::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_fRed, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fGreen, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fBlue, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fDuration, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_uFlags, sizeof(unsigned int), false);
}

int Asura_Cutscene_Event_DepthOfField::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + 2 * sizeof(float);
}

void Asura_Cutscene_Event_DepthOfField::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fDistInFront;
    pcChunkBuffer += sizeof(float);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fDistBehind;
    pcChunkBuffer += sizeof(float);
}

void Asura_Cutscene_Event_DepthOfField::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_fDistInFront;
    xStream << m_fDistBehind;
}

void Asura_Cutscene_Event_DepthOfField::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_fDistInFront, sizeof(float), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fDistBehind, sizeof(float), false);
}

int Asura_Cutscene_Event_Subtitle::GetChunkSize()
{
    return Asura_Cutscene_Event::GetChunkSize() + 2 * sizeof(int);
}

void Asura_Cutscene_Event_Subtitle::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(pcChunkBuffer);
    *reinterpret_cast<unsigned int *>(pcChunkBuffer) = m_uTextHash;
    pcChunkBuffer += sizeof(unsigned int);
    *reinterpret_cast<float *>(pcChunkBuffer) = m_fDuration;
    pcChunkBuffer += sizeof(float);
}

void Asura_Cutscene_Event_Subtitle::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_uTextHash;
    xStream << m_fDuration;
}

void Asura_Cutscene_Event_Subtitle::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    Asura_FileAccess::ReadData(iFileHandle, &m_uTextHash, sizeof(unsigned int), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fDuration, sizeof(float), false);
}

int Asura_Cutscene_Event_Sound::GetChunkSize()
{
    int iSize = m_xTargetActorName.GetSizeInInts() * sizeof(int) + 7 * sizeof(int);
    iSize += m_xAnimationFlagActorName.GetSizeInInts() * sizeof(int);
    return iSize + m_xSoundName.GetSizeInInts() * sizeof(int) + 4 * sizeof(int);
}

void Asura_Cutscene_Event_Sound::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(pcChunkBuffer);
    pcChunkBuffer = reinterpret_cast<char *>(m_xSoundName.IntCopy(reinterpret_cast<int *>(pcChunkBuffer)));
}

void Asura_Cutscene_Event_Sound::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_xSoundName;
}

void Asura_Cutscene_Event_Sound::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    m_xSoundName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
}

int Asura_Cutscene_Event_ChangeCameraTarget::GetChunkSize()
{
    int iChunkSize = Asura_Cutscene_Event::GetChunkSize();
    iChunkSize += m_xCameraTargetName.GetSizeInInts() * sizeof(int);
    return iChunkSize;
}

void Asura_Cutscene_Event_ChangeCameraTarget::SaveToChunk(char *&pcChunkBuffer)
{
    Asura_Cutscene_Event::SaveToChunk(pcChunkBuffer);
    pcChunkBuffer = reinterpret_cast<char *>(m_xCameraTargetName.IntCopy(reinterpret_cast<int *>(pcChunkBuffer)));
}

void Asura_Cutscene_Event_ChangeCameraTarget::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Cutscene_Event::WriteToChunkStream(xStream);
    xStream << m_xCameraTargetName;
}

void Asura_Cutscene_Event_ChangeCameraTarget::LoadFromChunk(Asura_Chunk_CutsceneEvent *pxChunk, int iFileHandle)
{
    Asura_Cutscene_Event::LoadFromChunk(pxChunk, iFileHandle);
    m_xCameraTargetName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
}
