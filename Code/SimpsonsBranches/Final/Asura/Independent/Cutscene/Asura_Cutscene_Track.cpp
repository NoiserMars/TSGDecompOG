// Cutscene tracks: Catmull-Rom splines through a set of points, each with an arrival time and optional pause; sections
// can be flagged straight. Time -> section and lerp (optionally eased by the point speeds and re-parameterised by
// sub-section lengths). Positions smoothed through four pivots; orientations from the per-point quaternions, the track
// direction or both. At its end a track can blend into the next one.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Cutscene_Track.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Maths.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Euler_3_FromMatrix.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

enum {
    TRACK_FLAG_BLEND_INTO_NEXT = 0x01,
    TRACK_FLAG_ORIENT_FROM_POINTS = 0x02,
    TRACK_FLAG_ORIENT_POINTS_AND_TRACK = 0x04,
    TRACK_FLAG_KEEP_PITCH = 0x08,
    TRACK_FLAG_LOOP = 0x10,
    TRACK_FLAG_CLOSED = 0x20,
    TRACK_FLAG_SUB_LENGTHS = 0x40,
    TRACK_FLAG_SPEEDS = 0x80
};

enum {
    POINT_FLAG_STRAIGHT = 0x01,
    POINT_FLAG_STOP = 0x02
};

static const int TRACK_SUB_SECTIONS = 20;

Asura_Cutscene_Track::Asura_Cutscene_Track()
{
    NumberOfPivots = 0;
    Pivots = 0;
    NumberOfSections = 0;
    TotalLengths = 0;
    TrackLength = 0.0f;
    PointArrivalTimes = 0;
    PointDurations = 0;
    PointFlags = 0;
    m_uTrackFlags = 0;
    m_pxPointOrientations = 0;
    m_pfSubTotalLengths = 0;
    m_pfPointSpeeds = 0;
}

Asura_Cutscene_Track::~Asura_Cutscene_Track()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);
    if (Pivots) { delete[] Pivots; Pivots = 0; }
    if (TotalLengths) { delete[] TotalLengths; TotalLengths = 0; }
    if (m_pfSubTotalLengths) { delete[] m_pfSubTotalLengths; m_pfSubTotalLengths = 0; }
    if (PointArrivalTimes) { delete[] PointArrivalTimes; PointArrivalTimes = 0; }
    if (PointFlags) { delete[] PointFlags; PointFlags = 0; }
    if (PointDurations) { delete[] PointDurations; PointDurations = 0; }
    if (m_pxPointOrientations) { delete[] m_pxPointOrientations; m_pxPointOrientations = 0; }
    if (m_pfPointSpeeds) { delete[] m_pfPointSpeeds; m_pfPointSpeeds = 0; }
    Asura_ResourceAllocator::PopResource();
}

// First and last pivots: the wrap-round ones on a closed track, else each end point mirrored through its neighbour.
inline void Asura_Cutscene_Track::CalculateEndControlPoints()
{
    if (NumberOfPivots < 4)
        return;
    if ((m_uTrackFlags & TRACK_FLAG_CLOSED) && GetNumberOfPoints() >= 3) {
        Pivots[0] = Pivots[NumberOfPivots - 3];
        Pivots[NumberOfPivots - 1] = Pivots[2];
    } else {
        Pivots[0] = Pivots[1] * 2.0f - Pivots[2];
        Pivots[NumberOfPivots - 1] = Pivots[NumberOfPivots - 2] * 2.0f - Pivots[NumberOfPivots - 3];
    }
}

void Asura_Cutscene_Track::SetPoints(int numberOfPoints, const Asura_Vector_3 *points)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);
    if (Pivots) { delete[] Pivots; Pivots = 0; }
    Pivots = 0;
    if (TotalLengths) { delete[] TotalLengths; TotalLengths = 0; }
    TotalLengths = 0;
    if (m_pfSubTotalLengths) { delete[] m_pfSubTotalLengths; m_pfSubTotalLengths = 0; }
    m_pfSubTotalLengths = 0;
    if (PointArrivalTimes) { delete[] PointArrivalTimes; PointArrivalTimes = 0; }
    PointArrivalTimes = 0;
    if (PointDurations) { delete[] PointDurations; PointDurations = 0; }
    PointDurations = 0;
    if (PointFlags) { delete[] PointFlags; PointFlags = 0; }
    PointFlags = 0;
    if (m_pxPointOrientations) { delete[] m_pxPointOrientations; m_pxPointOrientations = 0; }
    m_pxPointOrientations = 0;
    if (m_pfPointSpeeds) { delete[] m_pfPointSpeeds; m_pfPointSpeeds = 0; }
    m_pfPointSpeeds = 0;
    NumberOfSections = 0;
    TotalLengths = 0;
    TrackLength = 0.0f;

    if (numberOfPoints == 1) {
        NumberOfPivots = 1;
        if (NumberOfPivots == 0)
            Pivots = 0;
        else
            Pivots = new Asura_Vector_3[NumberOfPivots];
        Pivots[0] = points[0];
    } else {
        NumberOfPivots = numberOfPoints + 2;
        if (NumberOfPivots == 0)
            Pivots = 0;
        else
            Pivots = new Asura_Vector_3[NumberOfPivots];
        for (int i = 0; i < numberOfPoints; i++)
            Pivots[i + 1] = points[i];
        CalculateEndControlPoints();
        NumberOfSections = numberOfPoints - 1;
    }

    if (numberOfPoints == 0)
        PointArrivalTimes = 0;
    else
        PointArrivalTimes = new float[numberOfPoints];
    for (int i = 0; i < numberOfPoints; i++)
        PointArrivalTimes[i] = (float)i;

    if (numberOfPoints == 0)
        PointFlags = 0;
    else
        PointFlags = new int[numberOfPoints];
    for (int i = 0; i < numberOfPoints; i++)
        PointFlags[i] = 0;

    if (numberOfPoints == 0)
        m_pxPointOrientations = 0;
    else
        m_pxPointOrientations = new Asura_Quat[numberOfPoints];
    for (int i = 0; i < numberOfPoints; i++) {
        m_pxPointOrientations[i].x = 0.0f;
        m_pxPointOrientations[i].y = 0.0f;
        m_pxPointOrientations[i].z = 0.0f;
        m_pxPointOrientations[i].w = 1.0f;
    }

    Asura_ResourceAllocator::PopResource();
}

void Asura_Cutscene_Track::CalculateLengths()
{
    if (NumberOfPivots == 1)
        return;

    CalculateEndControlPoints();
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);

    if (!TotalLengths) {
        if (NumberOfSections + 1 == 0)
            TotalLengths = 0;
        else
            TotalLengths = new float[NumberOfSections + 1];
    }
    if (!m_pfSubTotalLengths && (m_uTrackFlags & TRACK_FLAG_SUB_LENGTHS)) {
        if (NumberOfSections * TRACK_SUB_SECTIONS + 1 == 0)
            m_pfSubTotalLengths = 0;
        else
            m_pfSubTotalLengths = new float[NumberOfSections * TRACK_SUB_SECTIONS + 1];
    }

    TotalLengths[0] = 0.0f;
    TrackLength = 0.0f;
    float *pfSubTotal = m_pfSubTotalLengths;
    for (int i = 0; i < NumberOfSections; i++) {
        float fLength = 0.0f;
        if (PointFlags[i] & POINT_FLAG_STRAIGHT) {
            fLength = (Pivots[i + 2] - Pivots[i + 1]).Magnitude();
            if (m_uTrackFlags & TRACK_FLAG_SUB_LENGTHS) {
                for (int j = 0; j < TRACK_SUB_SECTIONS; j++)
                    *pfSubTotal++ = TrackLength + fLength * (float)j / 20.0f;
            }
        } else {
            Asura_Vector_3 axPoints[TRACK_SUB_SECTIONS + 1];
            for (int j = 0; j <= TRACK_SUB_SECTIONS; j++)
                GetPosition(i, (float)j / 20.0f, &axPoints[j]);
            for (int j = 0; j < TRACK_SUB_SECTIONS; j++) {
                if (m_uTrackFlags & TRACK_FLAG_SUB_LENGTHS)
                    *pfSubTotal++ = TrackLength + fLength;
                fLength += (axPoints[j] - axPoints[j + 1]).Magnitude();
            }
        }
        TrackLength += fLength;
        TotalLengths[i + 1] = TrackLength;
    }
    if (pfSubTotal)
        *pfSubTotal = TrackLength;

    if (m_uTrackFlags & TRACK_FLAG_SPEEDS) {
        if (!m_pfPointSpeeds) {
            if (NumberOfSections + 1 == 0)
                m_pfPointSpeeds = 0;
            else
                m_pfPointSpeeds = new float[NumberOfSections + 1];
        }
        for (int i = 0; i <= NumberOfSections; i++) {
            if (PointFlags[i] & POINT_FLAG_STOP) {
                m_pfPointSpeeds[i] = 0.0f;
            } else {
                int iPrev = i != 0 ? i - 1 : 0;
                int iNext = i < NumberOfSections ? i + 1 : NumberOfSections;
                float fTime = PointArrivalTimes[iNext] - PointArrivalTimes[iPrev];
                if (PointDurations)
                    fTime -= PointDurations[iPrev];
                if (fTime)
                    m_pfPointSpeeds[i] = (TotalLengths[iNext] - TotalLengths[iPrev]) / fTime;
                else
                    m_pfPointSpeeds[i] = 0.0f;
            }
        }
        for (int i = 0; i <= NumberOfSections; i++) {
            if (!(PointFlags[i] & POINT_FLAG_STOP)) {
                float fSpeedIn = m_pfPointSpeeds[i];
                if (i != 0) {
                    float fTime = PointArrivalTimes[i] - PointArrivalTimes[i - 1];
                    if (PointDurations)
                        fTime -= PointDurations[i - 1];
                    if (fTime) {
                        fSpeedIn = 2.0f * (TotalLengths[i] - TotalLengths[i - 1]) / fTime - m_pfPointSpeeds[i - 1];
                        if (fSpeedIn < 0.0f)
                            fSpeedIn = 0.0f;
                    }
                }
                float fSpeedOut = m_pfPointSpeeds[i];
                if (i < NumberOfSections) {
                    float fTime = PointArrivalTimes[i + 1] - PointArrivalTimes[i];
                    if (PointDurations)
                        fTime -= PointDurations[i];
                    if (fTime) {
                        fSpeedOut = 2.0f * (TotalLengths[i + 1] - TotalLengths[i]) / fTime - m_pfPointSpeeds[i + 1];
                        if (fSpeedOut < 0.0f)
                            fSpeedOut = 0.0f;
                    }
                }
                m_pfPointSpeeds[i] = (fSpeedIn + fSpeedOut) / 2.0f;
            }
        }
        if ((m_uTrackFlags & TRACK_FLAG_LOOP) && (m_uTrackFlags & TRACK_FLAG_CLOSED)) {
            if (0.0f == m_pfPointSpeeds[0] || 0.0f == m_pfPointSpeeds[NumberOfSections]) {
                m_pfPointSpeeds[0] = 0.0f;
                m_pfPointSpeeds[NumberOfSections] = 0.0f;
            } else {
                m_pfPointSpeeds[0] += m_pfPointSpeeds[NumberOfSections];
                m_pfPointSpeeds[0] *= 0.5f;
                m_pfPointSpeeds[NumberOfSections] = m_pfPointSpeeds[0];
            }
        }
    }
    Asura_ResourceAllocator::PopResource();
}

// Position at a distance along the track.
inline void Asura_Cutscene_Track::GetPositionFromDistance(float distanceAlongTrack, Asura_Vector_3 *output) const
{
    if (NumberOfPivots == 1) {
        *output = Pivots[0];
    } else {
        int iSection;
        float fLerp;
        GetLerpAndSectionFromDistance(distanceAlongTrack, fLerp, iSection);
        GetPosition(iSection, fLerp, output);
    }
}

// Distance along the track at a time.
inline float Asura_Cutscene_Track::GetDistanceFromTime(float fTime) const
{
    if (NumberOfPivots <= 1)
        return 0.0f;
    int iSection;
    float fLerp;
    GetLerpAndSectionFromTime(fTime, fLerp, iSection, TRACK_FLAG_SUB_LENGTHS);
    float fDistance = TotalLengths[iSection];
    fDistance += fLerp * (TotalLengths[iSection + 1] - TotalLengths[iSection]);
    return fDistance;
}

// Position at a time. Past the end, a track blending into the next moves towards the next one's start.
void Asura_Cutscene_Track::GetPositionFromTime(float fTime, Asura_Vector_3 *pxOutput,
                                               const Asura_Cutscene_Track *pxNextTrack) const
{
    if (NumberOfPivots == 1) {
        *pxOutput = Pivots[0];
    } else {
        float fCappedTime = ConvertTimeToBeInRange(fTime);
        int iSection;
        float fLerp;
        GetLerpAndSectionFromTime(fCappedTime, fLerp, iSection, 0);
        GetPosition(iSection, fLerp, pxOutput);
    }
    if (m_uTrackFlags & TRACK_FLAG_BLEND_INTO_NEXT) {
        float fEndTime = GetEndTime();
        if (fTime > fEndTime && pxNextTrack) {
            float fNextStart = pxNextTrack->GetStartTime();
            if (fNextStart > fEndTime) {
                float fLerp = (fTime - fEndTime) / (pxNextTrack->GetStartTime() - fEndTime);
                if (fLerp > 1.0f)
                    fLerp = 1.0f;
                Asura_Vector_3 xDestination;
                pxNextTrack->GetPositionFromTime(fNextStart, &xDestination, 0);
                *pxOutput += (xDestination - *pxOutput) * fLerp;
            }
        }
    }
}

// Unit direction at a distance, from the positions a little behind and ahead.
void Asura_Cutscene_Track::GetDirectionFromDistance(float distanceAlongTrack, Asura_Vector_3 *output) const
{
    if (NumberOfPivots == 1) {
        Asura_Matrix_3x3 xMat;
        m_pxPointOrientations[0].ToMatrix(xMat);
        output->x = xMat.e13;
        output->y = xMat.e23;
        output->z = xMat.e33;
    } else {
        Asura_Vector_3 xBehind;
        Asura_Vector_3 xAhead;
        GetPositionFromDistance(distanceAlongTrack - 0.1f, &xBehind);
        GetPositionFromDistance(distanceAlongTrack + 0.1f, &xAhead);
        *output = xAhead - xBehind;
        if (output->x || output->y || output->z)
            output->Normalise();
    }
}

// Direction at a time. Past the end, a track blending into the next turns towards the next one's start.
void Asura_Cutscene_Track::GetDirectionFromTime(float fTime, Asura_Vector_3 *pxOutput,
                                                const Asura_Cutscene_Track *pxNextTrack) const
{
    if (NumberOfPivots == 1) {
        Asura_Matrix_3x3 xMat;
        m_pxPointOrientations[0].ToMatrix(xMat);
        pxOutput->x = xMat.e13;
        pxOutput->y = xMat.e23;
        pxOutput->z = xMat.e33;
    } else {
        GetDirectionFromDistance(GetDistanceFromTime(fTime), pxOutput);
    }
    if (m_uTrackFlags & TRACK_FLAG_BLEND_INTO_NEXT) {
        float fEndTime = GetEndTime();
        if (fTime > fEndTime && pxNextTrack) {
            float fNextStart = pxNextTrack->GetStartTime();
            if (fNextStart > fEndTime) {
                float fLerp = (fTime - fEndTime) / (pxNextTrack->GetStartTime() - fEndTime);
                if (fLerp > 1.0f)
                    fLerp = 1.0f;
                Asura_Vector_3 xEndDirection;
                pxNextTrack->GetDirectionFromTime(fNextStart, &xEndDirection, 0);
                if (*pxOutput != xEndDirection) {
                    Asura_Matrix_3x3 xMat1;
                    Asura_Matrix_3x3 xMat2;
                    Asura_Maths::OrientationFromDirection(xMat1, *pxOutput);
                    Asura_Maths::OrientationFromDirection(xMat2, xEndDirection);
                    Asura_Quat xQuat1;
                    xQuat1.FromMatrix(xMat1);
                    Asura_Quat xQuat2;
                    xQuat2.FromMatrix(xMat2);
                    Asura_Quat xQuat;
                    xQuat.Slerp(xQuat1, xQuat2, fLerp);
                    Asura_Matrix_3x3 xMat;
                    xQuat.ToMatrix(xMat);
                    pxOutput->x = xMat.e13;
                    pxOutput->y = xMat.e23;
                    pxOutput->z = xMat.e33;
                }
            }
        }
    }
}

// Orientation at a time from the point orientations alone.
inline void Asura_Cutscene_Track::GetPointOrientationFromTime(float fTime, Asura_Matrix_3x3 *pxOutput) const
{
    if (NumberOfPivots == 1) {
        m_pxPointOrientations[0].ToMatrix(*pxOutput);
    } else {
        int iSection;
        float fLerp;
        GetLerpAndSectionFromTime(fTime, fLerp, iSection, 0);
        Asura_Quat xQuat;
        xQuat.Slerp(m_pxPointOrientations[iSection], m_pxPointOrientations[iSection + 1], fLerp);
        xQuat.ToMatrix(*pxOutput);
    }
}

// Orientation at a time: from the point orientations, from the track direction, or track heading plus the points'
// roll.
void Asura_Cutscene_Track::GetOrientationFromTimeMain(float fTime, Asura_Matrix_3x3 *pxOutput) const
{
    Asura_Euler_3 xEulerFromPoints;
    if (m_uTrackFlags & (TRACK_FLAG_ORIENT_FROM_POINTS | TRACK_FLAG_ORIENT_POINTS_AND_TRACK)) {
        Asura_Matrix_3x3 xMat;
        GetPointOrientationFromTime(fTime, &xMat);
        if (m_uTrackFlags & TRACK_FLAG_ORIENT_FROM_POINTS) {
            *pxOutput = xMat;
            return;
        }
        xEulerFromPoints.FromMatrix(xMat);
    }

    Asura_Euler_3 xEulerFromTrack;
    Asura_Vector_3 xDirection;
    GetDirectionFromDistance(GetDistanceFromTime(fTime), &xDirection);
    if (!(m_uTrackFlags & TRACK_FLAG_KEEP_PITCH)) {
        xDirection.y = 0.0f;
        if (0.0f == xDirection.x && 0.0f == xDirection.z)
            xDirection.x = 1.0f;
        xDirection.Normalise();
    }
    Asura_Matrix_3x3 xTrackMat;
    Asura_Maths::OrientationFromDirection(xTrackMat, xDirection);
    if (!(m_uTrackFlags & TRACK_FLAG_ORIENT_POINTS_AND_TRACK)) {
        *pxOutput = xTrackMat;
    } else {
        xEulerFromTrack.FromMatrix(xTrackMat);
        xEulerFromTrack.z = xEulerFromPoints.z;
        xEulerFromTrack.ToMatrix(*pxOutput);
    }
}

// Orientation at a time. Past the end, a track blending into the next turns towards the next one's start.
void Asura_Cutscene_Track::GetOrientationFromTime(float fTime, Asura_Matrix_3x3 *pxOutput,
                                                  const Asura_Cutscene_Track *pxNextTrack) const
{
    GetOrientationFromTimeMain(fTime, pxOutput);
    if (m_uTrackFlags & TRACK_FLAG_BLEND_INTO_NEXT) {
        float fEndTime = GetEndTime();
        if (fTime > fEndTime && pxNextTrack) {
            float fNextStart = pxNextTrack->GetStartTime();
            if (fNextStart > fEndTime) {
                float fLerp = (fTime - fEndTime) / (pxNextTrack->GetStartTime() - fEndTime);
                if (fLerp > 1.0f)
                    fLerp = 1.0f;
                Asura_Matrix_3x3 xEndOrient;
                pxNextTrack->GetOrientationFromTimeMain(fNextStart, &xEndOrient);
                Asura_Quat xQuat1;
                xQuat1.FromMatrix(*pxOutput);
                Asura_Quat xQuat2;
                xQuat2.FromMatrix(xEndOrient);
                Asura_Quat xQuat;
                xQuat.Slerp(xQuat1, xQuat2, fLerp);
                xQuat.ToMatrix(*pxOutput);
            }
        }
    }
}

float Asura_Cutscene_Track::GetEndTime() const
{
    float fTime = PointArrivalTimes[GetNumberOfPoints() - 1];
    if (PointDurations)
        fTime += PointDurations[GetNumberOfPoints() - 1];
    return fTime;
}

// Speed at a time: zero while paused at a point, else the eased speed (or the section's average speed).
float Asura_Cutscene_Track::GetSpeedFromTime(float fTime) const
{
    if (NumberOfPivots == 1)
        return 0.0f;
    float fCappedTime = ConvertTimeToBeInRange(fTime);
    int iSection;
    float fLerp;
    GetLerpAndSectionFromTime(fCappedTime, fLerp, iSection, TRACK_FLAG_SUB_LENGTHS | TRACK_FLAG_SPEEDS);
    if (iSection == NumberOfSections)
        return 0.0f;
    if (PointDurations && PointArrivalTimes[iSection] + PointDurations[iSection] > fCappedTime)
        return 0.0f;
    if (m_uTrackFlags & TRACK_FLAG_SPEEDS) {
        float v0 = m_pfPointSpeeds[iSection], v1 = m_pfPointSpeeds[iSection + 1];
        float fDist = TotalLengths[iSection + 1] - TotalLengths[iSection];
        if (fDist <= 0.0f)
            return 0.0f;
        float fDuration = PointArrivalTimes[iSection + 1] - PointArrivalTimes[iSection];
        if (PointDurations)
            fDuration -= PointDurations[iSection];
        if (fDuration <= 0.0f)
            return 0.0f;
        float fScaledV0 = v0 * fDuration;
        float fScaledV1 = v1 * fDuration;
        float a = -4.0f * fDist + 2.0f * (fScaledV0 + fScaledV1);
        float b = 6.0f * fDist - 4.0f * fScaledV0 - 2.0f * fScaledV1;
        float c = 2.0f * fScaledV0;
        return (3.0f * a * fLerp * fLerp + 2.0f * b * fLerp + c) / (2.0f * fDuration);
    }
    float fDist = TotalLengths[iSection + 1] - TotalLengths[iSection];
    float fDuration = PointArrivalTimes[iSection + 1] - PointArrivalTimes[iSection];
    if (PointDurations)
        fDuration -= PointDurations[iSection];
    if (!fDuration)
        return 0.0f;
    return fDist / fDuration;
}

// Clamps a time to the track; looping tracks wrap it round instead.
float Asura_Cutscene_Track::ConvertTimeToBeInRange(float fTime) const
{
    float fStartTime = GetStartTime();
    float fEndTime = GetEndTime();
    if (fTime < fStartTime)
        fTime = fStartTime;
    if (fTime > fEndTime) {
        float fDuration = fEndTime - fStartTime;
        if ((m_uTrackFlags & TRACK_FLAG_LOOP) && fDuration > 0.0f) {
            float fLoops = (fTime - fStartTime) / fDuration;
            fLoops -= (float)(int)fLoops;
            fTime = fStartTime + fDuration * fLoops;
            if (fTime < fStartTime)
                fTime = fStartTime;
            if (fTime > fEndTime)
                fTime = fEndTime;
        } else {
            fTime = fEndTime;
        }
    }
    return fTime;
}

// Section and lerp at a distance along the track. With sub-section lengths the lerp is corrected so equal distances
// give equal steps.
void Asura_Cutscene_Track::GetLerpAndSectionFromDistance(float fDistance, float &fLerp, int &iSection) const
{
    if (fDistance < TotalLengths[0])
        fDistance = TotalLengths[0];
    else if (fDistance > TotalLengths[NumberOfSections])
        fDistance = TotalLengths[NumberOfSections];
    for (iSection = 0; iSection < NumberOfSections; iSection++) {
        if (TotalLengths[iSection + 1] >= fDistance)
            break;
    }
    float fSectionStart = TotalLengths[iSection];
    float fSectionLength = TotalLengths[iSection + 1] - fSectionStart;
    float u;
    if (fSectionLength > 0.0f && fDistance > fSectionStart)
        u = (fDistance - fSectionStart) / fSectionLength;
    else
        u = 0.0f;
    if (m_uTrackFlags & TRACK_FLAG_SUB_LENGTHS) {
        if (m_pfSubTotalLengths && !(PointFlags[iSection] & POINT_FLAG_STRAIGHT)) {
            float fDistance = TotalLengths[iSection] + u * (TotalLengths[iSection + 1] - TotalLengths[iSection]);
            int iIndex;
            int iSubSection = iSection * TRACK_SUB_SECTIONS;
            for (iIndex = 0; iIndex < TRACK_SUB_SECTIONS; iIndex++, iSubSection++) {
                if (m_pfSubTotalLengths[iSubSection + 1] >= fDistance)
                    break;
            }
            u = (float)iIndex / 20.0f;
            float fSubSectionLength = m_pfSubTotalLengths[iSubSection + 1] - m_pfSubTotalLengths[iSubSection];
            float fDistanceInSubSection = fDistance - m_pfSubTotalLengths[iSubSection];
            if (fSubSectionLength > 0.0f && fDistanceInSubSection > 0.0f) {
                u += fDistanceInSubSection / fSubSectionLength / 20.0f;
                if (u > 1.0f)
                    u = 1.0f;
            }
        }
    }
    fLerp = u;
}

// Section and lerp at a time. Lerp is eased by the point speeds and corrected by the sub-section lengths unless the
// ignore flags say otherwise.
void Asura_Cutscene_Track::GetLerpAndSectionFromTime(float fTime, float &fLerp, int &iSection,
                                                     unsigned int uTrackFlagsToIgnore) const
{
    fTime = ConvertTimeToBeInRange(fTime);
    if (fTime < PointArrivalTimes[0])
        fTime = PointArrivalTimes[0];
    else if (fTime > PointArrivalTimes[NumberOfSections])
        fTime = PointArrivalTimes[NumberOfSections];
    for (iSection = 0; iSection < NumberOfSections; iSection++) {
        if (PointArrivalTimes[iSection + 1] >= fTime)
            break;
    }
    float fSectionStart = PointArrivalTimes[iSection] + (PointDurations ? PointDurations[iSection] : 0.0f);
    float fSectionLength = PointArrivalTimes[iSection + 1] - fSectionStart;
    float u;
    if (fSectionLength > 0.0f && fTime > fSectionStart)
        u = (fTime - fSectionStart) / fSectionLength;
    else
        u = 0.0f;
    unsigned int uTrackFlags = m_uTrackFlags & ~uTrackFlagsToIgnore;
    if (fSectionLength > 0.0f && (uTrackFlags & TRACK_FLAG_SPEEDS)) {
        float v0 = m_pfPointSpeeds[iSection], v1 = m_pfPointSpeeds[iSection + 1];
        float fDist = TotalLengths[iSection + 1] - TotalLengths[iSection];
        if (fDist > 0.0f) {
            float fScaledV0 = v0 * fSectionLength;
            float fScaledV1 = v1 * fSectionLength;
            float a = -4.0f * fDist + 2.0f * (fScaledV0 + fScaledV1);
            float b = 6.0f * fDist - 4.0f * fScaledV0 - 2.0f * fScaledV1;
            float c = 2.0f * fScaledV0;
            float u2 = u * u;
            float u3 = u2 * u;
            u = (a * u3 + b * u2 + c * u) / 2.0f;
            u /= TotalLengths[iSection + 1] - TotalLengths[iSection];
            if (u > 1.0f)
                u = 1.0f;
            if (u < 0.0f)
                u = 0.0f;
        }
    }
    if (uTrackFlags & TRACK_FLAG_SUB_LENGTHS) {
        if (m_pfSubTotalLengths && !(PointFlags[iSection] & POINT_FLAG_STRAIGHT)) {
            float fDistance = TotalLengths[iSection] + u * (TotalLengths[iSection + 1] - TotalLengths[iSection]);
            int iSubSection = iSection * TRACK_SUB_SECTIONS;
            int iIndex;
            for (iIndex = 0; iIndex < TRACK_SUB_SECTIONS; iIndex++, iSubSection++) {
                if (m_pfSubTotalLengths[iSubSection + 1] >= fDistance)
                    break;
            }
            u = (float)iIndex / 20.0f;
            float fSubSectionLength = m_pfSubTotalLengths[iSubSection + 1] - m_pfSubTotalLengths[iSubSection];
            float fDistanceInSubSection = fDistance - m_pfSubTotalLengths[iSubSection];
            if (fSubSectionLength > 0.0f && fDistanceInSubSection > 0.0f) {
                u += fDistanceInSubSection / fSubSectionLength / 20.0f;
                if (u > 1.0f)
                    u = 1.0f;
            }
        }
    }
    fLerp = u;
}

// Position in a section. Straight sections lerp between their pivots; a curved section next to a straight one mirrors
// the pivot across the straight end so the curve meets it smoothly.
void Asura_Cutscene_Track::GetPosition(int iSection, float fLerp, Asura_Vector_3 *pxOutput) const
{
    if (PointFlags[iSection] & POINT_FLAG_STRAIGHT) {
        *pxOutput = Pivots[iSection + 1] * (1.0f - fLerp) + Pivots[iSection + 2] * fLerp;
    } else {
        int bPreviousStraight = iSection > 0 ? PointFlags[iSection - 1] & POINT_FLAG_STRAIGHT : 0;
        int bNextStraight = iSection < NumberOfSections - 1 ? PointFlags[iSection + 1] & POINT_FLAG_STRAIGHT : 0;
        if (bPreviousStraight || bNextStraight) {
            Asura_Vector_3 axPivots[4];
            axPivots[1] = Pivots[iSection + 1];
            axPivots[2] = Pivots[iSection + 2];
            if (bPreviousStraight)
                axPivots[0] = Pivots[iSection + 2] + Pivots[iSection] - Pivots[iSection + 1];
            else
                axPivots[0] = Pivots[iSection];
            if (bNextStraight)
                axPivots[3] = Pivots[iSection + 1] + Pivots[iSection + 3] - Pivots[iSection + 2];
            else
                axPivots[3] = Pivots[iSection + 3];
            SmoothTrackPosition(axPivots, fLerp, pxOutput);
        } else {
            SmoothTrackPosition(&Pivots[iSection], fLerp, pxOutput);
        }
    }
}

// Section length: straight, or summed over 20 smoothed steps.
float LengthOfTrackSection(Asura_Vector_3 *axPivots, int bStraight)
{
    if (bStraight & 1)
        return (axPivots[2] - axPivots[1]).Magnitude();
    Asura_Vector_3 axSegmentPoints[TRACK_SUB_SECTIONS + 1];
    int i;
    for (i = 0; i <= TRACK_SUB_SECTIONS; i++) {
        float f = (float)i / 20.0f;
        SmoothTrackPosition(axPivots, f, &axSegmentPoints[i]);
    }
    float fLength = 0.0f;
    for (i = 0; i < TRACK_SUB_SECTIONS; i++)
        fLength += (axSegmentPoints[i] - axSegmentPoints[i + 1]).Magnitude();
    return fLength;
}

// Catmull-Rom point at u between the second and third of four pivots.
#pragma auto_inline off
void SmoothTrackPosition(const Asura_Vector_3 *pivots, float u, Asura_Vector_3 *output)
{
    const Asura_Vector_3 *pivot_0 = pivots++;
    const Asura_Vector_3 *pivot_1 = pivots++;
    const Asura_Vector_3 *pivot_2 = pivots++;
    float u2 = u * u;
    float u3 = u2 * u;
    {
        float a = -pivot_0->x + 3.0f * pivot_1->x - 3.0f * pivot_2->x + pivots->x;
        float b = 2.0f * pivot_0->x - 5.0f * pivot_1->x + 4.0f * pivot_2->x - pivots->x;
        float c = -1.0f * pivot_0->x + pivot_2->x;
        output->x = pivot_1->x + (a * u3 + b * u2 + c * u) / 2.0f;
    }
    {
        float a = -pivot_0->y + 3.0f * pivot_1->y - 3.0f * pivot_2->y + pivots->y;
        float b = 2.0f * pivot_0->y - 5.0f * pivot_1->y + 4.0f * pivot_2->y - pivots->y;
        float c = -1.0f * pivot_0->y + pivot_2->y;
        output->y = pivot_1->y + (a * u3 + b * u2 + c * u) / 2.0f;
    }
    {
        float a = -pivot_0->z + 3.0f * pivot_1->z - 3.0f * pivot_2->z + pivots->z;
        float b = 2.0f * pivot_0->z - 5.0f * pivot_1->z + 4.0f * pivot_2->z - pivots->z;
        float c = -1.0f * pivot_0->z + pivot_2->z;
        output->z = pivot_1->z + (a * u3 + b * u2 + c * u) / 2.0f;
    }
}
#pragma auto_inline reset
