#ifndef ASURA_CUTSCENE_TRACK_H
#define ASURA_CUTSCENE_TRACK_H

// Cutscene track. Catmull-Rom spline through its points with an arrival time (and optional pause) per point,
// per-section lengths for distance lookups, optional speeds and orientations at the points.
#include "Asura_String.h"

class Asura_Vector_3;
class Asura_Matrix_3x3;
class Asura_Quat;

class Asura_Cutscene_Track {
public:
    Asura_Cutscene_Track();
    virtual ~Asura_Cutscene_Track();

    virtual void SetPoints(int numberOfPoints, const Asura_Vector_3 *points);
    void CalculateEndControlPoints();
    void CalculateLengths();

    void GetPositionFromTime(float fTime, Asura_Vector_3 *pxOutput, const Asura_Cutscene_Track *pxNextTrack) const;
    void GetPositionFromDistance(float distanceAlongTrack, Asura_Vector_3 *output) const;
    void GetDirectionFromTime(float fTime, Asura_Vector_3 *pxOutput, const Asura_Cutscene_Track *pxNextTrack) const;
    void GetDirectionFromDistance(float distanceAlongTrack, Asura_Vector_3 *output) const;
    void GetOrientationFromTime(float fTime, Asura_Matrix_3x3 *pxOutput, const Asura_Cutscene_Track *pxNextTrack) const;
    float GetSpeedFromTime(float fTime) const;
    float GetDistanceFromTime(float fTime) const;
    float GetStartTime() const { return PointArrivalTimes[0]; }
    float GetEndTime() const;
    // Reads the track from a file: name, points, arrival times, flags, durations, track flags, orientations.
    void LoadFromChunkBuffer(int iFileHandle, int iNumberOfPoints, int iVersion, int iChunkFlags);

    // Point count the track was given. First and last pivots are the end control points.
    int GetNumberOfPoints() const { return NumberOfPivots <= 1 ? NumberOfPivots : NumberOfPivots - 2; }

    int NumberOfPivots;              // 0x04
    Asura_Vector_3 *Pivots;          // 0x08
    float *PointArrivalTimes;        // 0x0C
    float *PointDurations;           // 0x10
    int *PointFlags;                 // 0x14
    float *m_pfPointSpeeds;          // 0x18
    unsigned int m_uTrackFlags;      // 0x1C

protected:
    void GetPointOrientationFromTime(float fTime, Asura_Matrix_3x3 *pxOutput) const;
    float ConvertTimeToBeInRange(float fTime) const;
    void GetOrientationFromTimeMain(float fTime, Asura_Matrix_3x3 *pxOutput) const;
    void GetLerpAndSectionFromDistance(float fDistance, float &fLerp, int &iSection) const;
    void GetLerpAndSectionFromTime(float fTime, float &fLerp, int &iSection, unsigned int uTrackFlagsToIgnore) const;
    void GetPosition(int iSection, float fLerp, Asura_Vector_3 *pxOutput) const;

    int NumberOfSections;            // 0x20
    float *TotalLengths;             // 0x24
    float TrackLength;               // 0x28
    Asura_Quat *m_pxPointOrientations;   // 0x2C
    float *m_pfSubTotalLengths;      // 0x30

public:
    Asura_String TrackName;          // 0x34
};

// Smooths a track pos along the spline through the pivots at parameter u.
void SmoothTrackPosition(const Asura_Vector_3 *pivots, float u, Asura_Vector_3 *output);
float LengthOfTrackSection(Asura_Vector_3 *axPivots, int bStraight);

#endif
