#ifndef ASURA_GRAPH_H
#define ASURA_GRAPH_H

#include "Asura_Chunk_Stream.h"

// Spline control point: value and time, linked to its neighbours in time order.
static inline float Asura_Graph_Lerp(float fFrom, float fTo, float fT)
{
    if (fT <= 0.0f) return fFrom;
    if (fT >= 1.0f) return fTo;
    return fFrom * (1.0f - fT) + fTo * fT;
}

template <class T> class Asura_Graph_Point {
public:
    Asura_Graph_Point(const T &xValue, float fTime) : m_xValue(xValue), m_fTime(fTime), m_pxNext(0), m_pxPrev(0) {}
    ~Asura_Graph_Point() {}
    void DeleteRecursive();

    T m_xValue;
    float m_fTime;
    Asura_Graph_Point<T> *m_pxNext;
    Asura_Graph_Point<T> *m_pxPrev;
};

// Deletes every point after this one.
template <class T> inline void Asura_Graph_Point<T>::DeleteRecursive()
{
    if (m_pxNext) {
        m_pxNext->DeleteRecursive();
        delete m_pxNext;
    }
}

// Graph source data: spline control points, clamp range and its two enable flags.
template <class T> class Asura_Graph_Source_Data {
public:
    Asura_Graph_Source_Data() : m_pxSpline_Points(0), m_uFlags(0) {}
    ~Asura_Graph_Source_Data()
    {
        if (m_pxSpline_Points) {
            m_pxSpline_Points->DeleteRecursive();
            delete m_pxSpline_Points;
        }
    }

    Asura_Graph_Point<T> *m_pxSpline_Points;
    float m_fClampMin;
    float m_fClampMax;
    union {
        unsigned int m_uFlags;
        struct {
            unsigned int m_bUseClampMin : 1;
            unsigned int m_bUseClampMax : 1;
            unsigned int SpareBits : 30;
        };
    };
};

// Graph of T over a domain, read from a file. Source data plus the discrete samples taken from it; values can be
// clamped to a min or max.
template <class T> class Asura_Graph {
public:
    Asura_Graph();
    Asura_Graph(const Asura_Graph<T> &xOther);
    Asura_Graph(Asura_Chunk_Stream &xStream);
    Asura_Graph(unsigned int uNumberOfDiscreteSamples, float fStartValue, float fEndValue, float fDomainMin,
                float fDomainMax);
    ~Asura_Graph();
    void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    void WriteToChunkStream(Asura_Chunk_Stream &xStream, bool bCompress, bool bUnused) const;
    void SetClampingValues(bool bUseClampMin, bool bUseClampMax, float fClampMin, float fClampMax);
    void Update();
    void ApplyClamp();
    float GetAreaUnderGraph(float fTime) const;
    unsigned int GetNumberOfSplinePoints() const;
    bool IsConstant() const;
    T GetAverageValue() const;
    // One discrete sample, and how many there are.
    T GetDiscreteSample(unsigned int uIndex) const { return m_pxDiscreteSamples[uIndex]; }
    unsigned int GetNumDiscreteSamples() const { return m_uNumberOfDiscreteSamples; }
    T GetZeroElement() const;
    void ClampToMinimum(T &xValue, float fMinimum) const;
    void ClampToMaximum(T &xValue, float fMaximum) const;
    void ProcessFromFileHandle(int iFileHandle);
    T GetValueAtTime_Discrete(float fTime) const;
    T GetValueAtTime(float fTime) const;
    Asura_Graph_Point<T> *GetControlPoints() const;
    void ClampValue(T &xValue) const;
    void AddPointInternal(T xValue, float fTime);
    void Initialise(unsigned int uNumberOfDiscreteSamples, T xStartValue, T xEndValue, float fDomainMin,
                    float fDomainMax);
    void ReCalculateEndPoints();
    void ReCalculateDiscreteSamples();
    void CopyFrom(const Asura_Graph<T> &xOther);

    Asura_Graph_Source_Data<T> *m_pxGraphSourceData;
    unsigned int m_uNumberOfDiscreteSamples;
    T *m_pxDiscreteSamples;
    float m_fDomainMin;
    float m_fDomainMax;
};

// First control point; none without source data.
template <class T> inline Asura_Graph_Point<T> *Asura_Graph<T>::GetControlPoints() const
{
    return m_pxGraphSourceData ? m_pxGraphSourceData->m_pxSpline_Points : 0;
}

// Clamps to the source data's min / max when enabled.
template <class T> inline void Asura_Graph<T>::ClampValue(T &xValue) const
{
    if (m_pxGraphSourceData->m_bUseClampMin) {
        ClampToMinimum(xValue, m_pxGraphSourceData->m_fClampMin);
    }
    if (m_pxGraphSourceData->m_bUseClampMax) {
        ClampToMaximum(xValue, m_pxGraphSourceData->m_fClampMax);
    }
}

// Blends the two discrete samples either side of the time. Outside the domain you get the end samples.
template <class T> inline T Asura_Graph<T>::GetValueAtTime_Discrete(float fTime) const
{
    int iIndex;
    int iLastIndex = m_uNumberOfDiscreteSamples - 1;
    float fIndex = (float)iLastIndex * ((fTime - m_fDomainMin) / (m_fDomainMax - m_fDomainMin));
    iIndex = (int)fIndex;
    if (iIndex < 0) {
        return m_pxDiscreteSamples[0];
    }
    if (iIndex >= iLastIndex) {
        return m_pxDiscreteSamples[iLastIndex];
    }
    float fScale = fIndex - (float)iIndex;
    return (1.0f - fScale) * m_pxDiscreteSamples[iIndex] + fScale * m_pxDiscreteSamples[iIndex + 1];
}

// Finds the control points either side of the time and interpolates: linear if either outer neighbour is missing,
// else along the clamped Catmull-Rom segment. No control points -> discrete samples.
template <class T> inline T Asura_Graph<T>::GetValueAtTime(float fTime) const
{
    if (GetControlPoints()) {
        Asura_Graph_Point<T> *pxPoint = GetControlPoints();
        while (pxPoint->m_pxNext && pxPoint->m_pxNext->m_fTime < fTime) {
            pxPoint = pxPoint->m_pxNext;
        }
        if (pxPoint->m_pxNext) {
            float fT = (fTime - pxPoint->m_fTime) / (pxPoint->m_pxNext->m_fTime - pxPoint->m_fTime);
            if (!pxPoint->m_pxPrev || !pxPoint->m_pxNext->m_pxNext) {
                return pxPoint->m_pxNext->m_xValue * fT + pxPoint->m_xValue * (1.0f - fT);
            }
            float fT2 = fT * fT;
            float fT3 = fT * fT2;
            T xP0 = pxPoint->m_pxPrev->m_xValue;
            T xP1 = pxPoint->m_xValue;
            T xP2 = pxPoint->m_pxNext->m_xValue;
            T xP3 = pxPoint->m_pxNext->m_pxNext->m_xValue;
            T xCubic = xP1 * 3.0f - xP2 * 3.0f + xP3 - xP0;
            T xQuadratic = xP0 * 2.0f - xP1 * 5.0f + xP2 * 4.0f - xP3;
            T xLinear = xP0 * -1.0f + xP2;
            T xReturnValue = (xCubic * fT3 + xQuadratic * fT2 + xLinear * fT) * 0.5f + xP1;
            ClampValue(xReturnValue);
            return xReturnValue;
        }
        return pxPoint->m_xValue;
    }
    return GetValueAtTime_Discrete(fTime);
}

// An empty graph over [0, 1].
template <class T> inline Asura_Graph<T>::Asura_Graph()
    : m_pxGraphSourceData(0), m_uNumberOfDiscreteSamples(0), m_pxDiscreteSamples(0), m_fDomainMin(0.0f),
      m_fDomainMax(1.0f)
{
}

// Copy of another graph: samples, domain, clamping, control points.
template <class T> inline Asura_Graph<T>::Asura_Graph(const Asura_Graph<T> &xOther)
    : m_pxGraphSourceData(0), m_uNumberOfDiscreteSamples(0), m_pxDiscreteSamples(0), m_fDomainMin(0.0f),
      m_fDomainMax(1.0f)
{
    CopyFrom(xOther);
}

// Inserts a control point after the last point not later than its time (or first).
template <class T> inline void Asura_Graph<T>::AddPointInternal(T xValue, float fTime)
{
    if (!GetControlPoints()) {
        if (!m_pxGraphSourceData) {
            m_pxGraphSourceData = new Asura_Graph_Source_Data<T>;
        }
        m_pxGraphSourceData->m_pxSpline_Points = new Asura_Graph_Point<T>(xValue, fTime);
    } else {
        Asura_Graph_Point<T> *pxPoint = GetControlPoints();
        while (pxPoint->m_pxNext && pxPoint->m_pxNext->m_fTime <= fTime) {
            pxPoint = pxPoint->m_pxNext;
        }
        Asura_Graph_Point<T> *pxNewPoint = new Asura_Graph_Point<T>(xValue, fTime);
        pxNewPoint->m_pxNext = pxPoint->m_pxNext;
        if (pxPoint->m_pxNext) {
            pxPoint->m_pxNext->m_pxPrev = pxNewPoint;
        }
        pxPoint->m_pxNext = pxNewPoint;
        pxNewPoint->m_pxPrev = pxPoint;
    }
}

// Replaces the graph with a straight line: two end points plus an outer point past each (one domain length further,
// continuing the line), then samples it.
template <class T>
inline void Asura_Graph<T>::Initialise(unsigned int uNumberOfDiscreteSamples, T xStartValue, T xEndValue,
                                       float fDomainMin, float fDomainMax)
{
    if (m_pxDiscreteSamples) {
        delete[] m_pxDiscreteSamples;
        m_pxDiscreteSamples = 0;
    }
    if (m_pxGraphSourceData) {
        delete m_pxGraphSourceData;
        m_pxGraphSourceData = 0;
    }
    m_pxGraphSourceData = new Asura_Graph_Source_Data<T>;
    m_uNumberOfDiscreteSamples = uNumberOfDiscreteSamples;
    m_fDomainMin = fDomainMin;
    m_fDomainMax = fDomainMax;
    m_pxDiscreteSamples = new T[uNumberOfDiscreteSamples];
    AddPointInternal(xStartValue * 2.0f - xEndValue, fDomainMin * 2.0f - fDomainMax);
    AddPointInternal(xStartValue, fDomainMin);
    AddPointInternal(xEndValue, fDomainMax);
    AddPointInternal(xEndValue * 2.0f - xStartValue, fDomainMax * 2.0f - fDomainMin);
    ReCalculateEndPoints();
    ReCalculateDiscreteSamples();
}

// Moves the outer control points so each continues the line through its two neighbours.
template <class T> inline void Asura_Graph<T>::ReCalculateEndPoints()
{
    if (GetControlPoints()) {
        Asura_Graph_Point<T> *pxFirst = GetControlPoints();
        T xNext = GetControlPoints()->m_pxNext->m_xValue * 2.0f;
        pxFirst->m_xValue = xNext - GetControlPoints()->m_pxNext->m_pxNext->m_xValue;
        Asura_Graph_Point<T> *pxPoint = GetControlPoints();
        while (pxPoint->m_pxNext) {
            pxPoint = pxPoint->m_pxNext;
        }
        pxPoint->m_xValue = pxPoint->m_pxPrev->m_xValue * 2.0f - pxPoint->m_pxPrev->m_pxPrev->m_xValue;
    }
}

// Samples the curve evenly over the domain; a single sample takes the value at time 0.
template <class T> inline void Asura_Graph<T>::ReCalculateDiscreteSamples()
{
    if (m_uNumberOfDiscreteSamples == 1) {
        m_pxDiscreteSamples[0] = GetValueAtTime(0.0f);
        return;
    }
    for (unsigned int i = 0; i < m_uNumberOfDiscreteSamples; i++) {
        float fT = (float)i / (float)(m_uNumberOfDiscreteSamples - 1);
        float fTime = Asura_Graph_Lerp(m_fDomainMin, m_fDomainMax, fT);
        m_pxDiscreteSamples[i] = GetValueAtTime(fTime);
    }
}

// Replaces the graph's source data and samples with copies of another graph's.
template <class T> inline void Asura_Graph<T>::CopyFrom(const Asura_Graph<T> &xOther)
{
    if (m_pxDiscreteSamples) {
        delete[] m_pxDiscreteSamples;
        m_pxDiscreteSamples = 0;
    }
    if (m_pxGraphSourceData) {
        delete m_pxGraphSourceData;
        m_pxGraphSourceData = 0;
    }
    m_uNumberOfDiscreteSamples = xOther.m_uNumberOfDiscreteSamples;
    m_fDomainMin = xOther.m_fDomainMin;
    m_fDomainMax = xOther.m_fDomainMax;
    m_pxDiscreteSamples = new T[m_uNumberOfDiscreteSamples];
    if (xOther.m_pxGraphSourceData) {
        m_pxGraphSourceData = new Asura_Graph_Source_Data<T>;
        m_pxGraphSourceData->m_fClampMin = xOther.m_pxGraphSourceData->m_fClampMin;
        m_pxGraphSourceData->m_fClampMax = xOther.m_pxGraphSourceData->m_fClampMax;
        m_pxGraphSourceData->m_bUseClampMin = xOther.m_pxGraphSourceData->m_bUseClampMin;
        m_pxGraphSourceData->m_bUseClampMax = xOther.m_pxGraphSourceData->m_bUseClampMax;
        for (Asura_Graph_Point<T> *pxPoint = xOther.GetControlPoints(); pxPoint; pxPoint = pxPoint->m_pxNext) {
            AddPointInternal(pxPoint->m_xValue, pxPoint->m_fTime);
        }
    }
    for (unsigned int i = 0; i < m_uNumberOfDiscreteSamples; i++) {
        m_pxDiscreteSamples[i] = xOther.m_pxDiscreteSamples[i];
    }
}

// Empty graph over [0, 1], filled from the stream.
template <class T> inline Asura_Graph<T>::Asura_Graph(Asura_Chunk_Stream &xStream)
    : m_pxGraphSourceData(0), m_uNumberOfDiscreteSamples(0), m_pxDiscreteSamples(0), m_fDomainMin(0.0f),
      m_fDomainMax(1.0f)
{
    ReadFromChunkStream(xStream);
}

template <class T> inline Asura_Graph<T>::~Asura_Graph()
{
    if (m_pxDiscreteSamples) {
        delete[] m_pxDiscreteSamples;
    }
    if (m_pxGraphSourceData) {
        delete m_pxGraphSourceData;
    }
}

// Replaces the graph with the discrete samples from the stream. Older versions also stored the control points (and
// after version 10000 the clamp values); those are skipped.
template <class T> inline void Asura_Graph<T>::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    if (m_pxDiscreteSamples) {
        delete[] m_pxDiscreteSamples;
        m_pxDiscreteSamples = 0;
    }
    if (m_pxGraphSourceData) {
        delete m_pxGraphSourceData;
        m_pxGraphSourceData = 0;
    }

    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion >= 10002) {
        unsigned int uCompressed = 0;
        xStream >> uCompressed;
        xStream >> m_uNumberOfDiscreteSamples;
        m_pxDiscreteSamples = new T[m_uNumberOfDiscreteSamples];
        for (unsigned int i = 0; i < m_uNumberOfDiscreteSamples; i++) {
            xStream >> m_pxDiscreteSamples[i];
        }
    } else {
        unsigned int uNumberOfPoints;
        if (uVersion < 10000) {
            uNumberOfPoints = uVersion;
            uVersion = 10000;
        } else {
            xStream >> uNumberOfPoints;
        }
        unsigned int uSkipSize = uNumberOfPoints * (sizeof(T) + sizeof(float));
        if (uVersion > 10000) {
            uSkipSize += 12;
        }
        xStream.Skip(uSkipSize);
        xStream >> m_uNumberOfDiscreteSamples;
        m_pxDiscreteSamples = new T[m_uNumberOfDiscreteSamples];
        for (unsigned int i = 0; i < m_uNumberOfDiscreteSamples; i++) {
            xStream >> m_pxDiscreteSamples[i];
        }
    }
}

// Reads the graph from a file through a chunk stream.
template <class T> inline void Asura_Graph<T>::ProcessFromFileHandle(int iFileHandle)
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    ReadFromChunkStream(xStream);
}

// Clamps the inner control points; the end points get recalculated from them.
template <class T> inline void Asura_Graph<T>::ApplyClamp()
{
    if (GetNumberOfSplinePoints() >= 4) {
        for (Asura_Graph_Point<T> *pxPoint = GetControlPoints()->m_pxNext; pxPoint->m_pxNext;
             pxPoint = pxPoint->m_pxNext) {
            ClampValue(pxPoint->m_xValue);
        }
    }
}

// Reapplies clamping, recalculates end points and discrete samples.
template <class T> inline void Asura_Graph<T>::Update()
{
    ApplyClamp();
    ReCalculateEndPoints();
    ReCalculateDiscreteSamples();
}

// Control point count.
template <class T> inline unsigned int Asura_Graph<T>::GetNumberOfSplinePoints() const
{
    Asura_Graph_Point<T> *pxPoint;
    unsigned int uNumberOfPoints = 0;
    pxPoint = GetControlPoints();
    while (pxPoint) {
        pxPoint = pxPoint->m_pxNext;
        uNumberOfPoints++;
    }
    return uNumberOfPoints;
}

// Mean of the discrete samples, trapezium rule.
template <class T> inline T Asura_Graph<T>::GetAverageValue() const
{
    if (GetNumDiscreteSamples() == 1) {
        return GetDiscreteSample(0);
    }
    T xTotal = 0.5f * (GetDiscreteSample(0) + GetDiscreteSample(GetNumDiscreteSamples() - 1));
    for (unsigned int i = 1; i < GetNumDiscreteSamples() - 1; i++) {
        xTotal += GetDiscreteSample(i);
    }
    xTotal /= (float)(GetNumDiscreteSamples() - 1);
    return xTotal;
}

// True if every control point (or every discrete sample, with no control points) holds the graph's starting value.
template <class T> inline bool Asura_Graph<T>::IsConstant() const
{
    Asura_Graph_Point<T> *pxPoint = GetControlPoints();
    if (!pxPoint) {
        T xFirstValue = GetValueAtTime_Discrete(m_fDomainMin);
        for (unsigned int i = 0; i < m_uNumberOfDiscreteSamples; i++) {
            if (xFirstValue != m_pxDiscreteSamples[i]) {
                return false;
            }
        }
        return true;
    }
    T xFirstValue = GetValueAtTime(m_fDomainMin);
    while (pxPoint) {
        if (pxPoint->m_xValue == xFirstValue) {
            pxPoint = pxPoint->m_pxNext;
        } else {
            return false;
        }
    }
    return true;
}

// Writes the graph. Compressed: a constant graph is one value, a four-point graph its two end values, anything else
// its discrete samples. Uncompressed: control points, clamp values, sample count, domain.
template <class T> inline void Asura_Graph<T>::WriteToChunkStream(Asura_Chunk_Stream &xStream, bool bCompress,
                                                                   bool bUnused) const
{
    xStream << (unsigned int)10003;
    if (bCompress) {
        xStream << (unsigned int)1;
        if (IsConstant()) {
            T xValue = GetValueAtTime(m_fDomainMin);
            xStream << (unsigned int)1;
            xStream << xValue;
        } else if (GetNumberOfSplinePoints() == 4) {
            xStream << (unsigned int)2;
            xStream << GetValueAtTime(m_fDomainMin);
            xStream << GetValueAtTime(m_fDomainMax);
        } else {
            xStream << m_uNumberOfDiscreteSamples;
            for (unsigned int i = 0; i < m_uNumberOfDiscreteSamples; i++) {
                xStream << m_pxDiscreteSamples[i];
            }
        }
    } else {
        xStream << (unsigned int)0;
        xStream << GetNumberOfSplinePoints();
        if (m_pxGraphSourceData) {
            for (Asura_Graph_Point<T> *pxPoint = m_pxGraphSourceData->m_pxSpline_Points; pxPoint;
                 pxPoint = pxPoint->m_pxNext) {
                xStream << pxPoint->m_xValue;
                xStream << pxPoint->m_fTime;
            }
            xStream << m_pxGraphSourceData->m_fClampMin;
            xStream << m_pxGraphSourceData->m_fClampMax;
            xStream << m_pxGraphSourceData->m_uFlags;
        } else {
            xStream << 0.0f;
            xStream << 0.0f;
            xStream << (unsigned int)0;
        }
        xStream << m_uNumberOfDiscreteSamples;
        xStream << m_fDomainMin;
        xStream << m_fDomainMax;
    }
}

// Area under the discrete samples from the domain start to the time (trapezium rule).
template <class T> inline float Asura_Graph<T>::GetAreaUnderGraph(float fTime) const
{
    if (m_uNumberOfDiscreteSamples == 1) {
        return (fTime - m_fDomainMin) * m_pxDiscreteSamples[0];
    }
    float fNumberOfIntervals = (float)(m_uNumberOfDiscreteSamples - 1);
    float fSampleWidth = (m_fDomainMax - m_fDomainMin) / fNumberOfIntervals;
    float fArea = GetZeroElement();
    for (unsigned int i = 1; i < m_uNumberOfDiscreteSamples; i++) {
        float fSampleTime = m_fDomainMin + fSampleWidth * (float)i;
        if (fSampleTime <= fTime) {
            fArea += 0.5f * (m_pxDiscreteSamples[i - 1] + m_pxDiscreteSamples[i]) * fSampleWidth;
        } else {
            float fPartialWidth = fSampleWidth + (fTime - fSampleTime);
            float fGradient = fNumberOfIntervals * (m_pxDiscreteSamples[i] - m_pxDiscreteSamples[i - 1]);
            fArea += fPartialWidth * (m_pxDiscreteSamples[i - 1] + 0.5f * (fGradient * fPartialWidth));
            break;
        }
    }
    return fArea;
}

#endif
