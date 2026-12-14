// Renderable entity: the client entity the game draws. Keeps current pos, orientation and velocities (worked out from
// the positions and orientations the server reports) and the reasons it's invisible. Kept in a combined list (found
// by GUID) and, while drawn, in the renderable list.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Entity.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_CombinedList.h"
#include "Asura_Classified_List.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Quat_ToEuler.h"
#include "Asura_Maths_Scalar.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_Entity_Renderable>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_Entity_Renderable> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_Entity_Renderable>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Combined_List<Asura_Entity_Renderable> Asura_Entity_Renderable::s_xList(5);
Asura_Classified_List<Asura_Entity_Renderable> Asura_Entity_Renderable::s_xRenderableList;

inline void Asura_Entity_Renderable::AddToRenderableList() { s_xRenderableList.AddToList(this); }
inline void Asura_Entity_Renderable::RemoveFromRenderableList() { s_xRenderableList.RemoveFromList(this); }
inline void Asura_Entity_Renderable::AddToList()
{
    s_xList.AddToList(this);
    s_xRenderableList.AddToList(this);
}

// Starts at rest at the origin, visible, counted as moving, and dropped from the renderable list while invisible.
Asura_Entity_Renderable::Asura_Entity_Renderable()
{
    m_fLastReportedServerTimestamp = 0.0f;
    m_xCurrentVelocity.Zero();
    m_xCurrentPosition.Zero();
    m_xCurrentOrientation.Identity();
    m_ucInvisibleFlags = 0;
    m_bIgnoreVisibilityChecks = false;
    m_bIsEntityCurrentlyMoving = true;
    m_bEntityAlwaysMoves = false;
    m_bRemoveFromRenderableListIfInvisible = true;
    AddToList();
}

// Leaves both lists (one dropped for being invisible has already left the renderable list).
Asura_Entity_Renderable::~Asura_Entity_Renderable()
{
    s_xList.RemoveFromList(this);
    if (!m_bRemoveFromRenderableListIfInvisible || !IsInvisible())
        s_xRenderableList.RemoveFromList(this);
}

Asura_Vector_3 *Asura_Entity_Renderable::GetCurrentPosition() const
{
    return (Asura_Vector_3 *)&m_xCurrentPosition;
}

Asura_Matrix_3x3 *Asura_Entity_Renderable::GetCurrentOrientation() const
{
    return (Asura_Matrix_3x3 *)&m_xCurrentOrientation;
}

void Asura_Entity_Renderable::GetCurrentVelocity(Asura_Vector_3 &xVelocity) const
{
    xVelocity.x = m_xCurrentVelocity.x;
    xVelocity.y = m_xCurrentVelocity.y;
    xVelocity.z = m_xCurrentVelocity.z;
}

// Moves straight to a new pos and orientation, at rest.
void Asura_Entity_Renderable::TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation)
{
    m_xCurrentPosition = xPosition;
    m_xCurrentOrientation = xOrientation;
    m_xCurrentVelocity.Zero();
}

// Takes a pos and orientation reported by the server. Vel and angular vel come from the change since the last report;
// the entity is told when it starts or stops moving.
void Asura_Entity_Renderable::ProcessNewPositionAndOrientationData(const Asura_Vector_3 &xPosition,
                                                                   const Asura_Quat &xOrientation,
                                                                   float fServerTimestamp)
{
    Asura_Quat xOldOrientation;
    xOldOrientation.FromMatrix(m_xCurrentOrientation);

    bool bRotating = !(Asura_Maths::Abs(xOrientation.w * xOldOrientation.w + xOrientation.x * xOldOrientation.x +
                                        xOrientation.y * xOldOrientation.y + xOrientation.z * xOldOrientation.z) >= 0.999999f);
    bool bMoving = m_xCurrentPosition.x != xPosition.x || m_xCurrentPosition.y != xPosition.y ||
                   m_xCurrentPosition.z != xPosition.z;
    bool bCurrentlyMoving = m_bEntityAlwaysMoves || bRotating || bMoving;

    float fTimeDiff = fServerTimestamp - m_fLastReportedServerTimestamp;
    if (fTimeDiff > 0.0f)
    {
        if (bMoving)
            m_xCurrentVelocity = (xPosition - m_xCurrentPosition) * (1.0f / fTimeDiff);
        else
            m_xCurrentVelocity.Zero();

        if (bRotating)
        {
            Asura_Euler_3 xEuler0, xEuler1;
            xOrientation.ToEuler(xEuler1);
            xOldOrientation.ToEuler(xEuler0);
            m_xCurrentAngularVelocity = xEuler1 - xEuler0;

            if (m_xCurrentAngularVelocity.x < -3.1415927f)
                m_xCurrentAngularVelocity.x += 6.2831855f;
            else if (m_xCurrentAngularVelocity.x > 3.1415927f)
                m_xCurrentAngularVelocity.x -= 6.2831855f;
            if (m_xCurrentAngularVelocity.y < -3.1415927f)
                m_xCurrentAngularVelocity.y += 6.2831855f;
            else if (m_xCurrentAngularVelocity.y > 3.1415927f)
                m_xCurrentAngularVelocity.y -= 6.2831855f;
            if (m_xCurrentAngularVelocity.z < -3.1415927f)
                m_xCurrentAngularVelocity.z += 6.2831855f;
            else if (m_xCurrentAngularVelocity.z > 3.1415927f)
                m_xCurrentAngularVelocity.z -= 6.2831855f;

            m_xCurrentAngularVelocity *= 1.0f / fTimeDiff;
        }
        else
        {
            m_xCurrentAngularVelocity.Zero();
        }
    }
    else
    {
        m_xCurrentVelocity.Zero();
        m_xCurrentAngularVelocity.Zero();
    }

    m_xCurrentPosition = xPosition;
    xOrientation.ToMatrix(m_xCurrentOrientation);
    m_fLastReportedServerTimestamp = fServerTimestamp;

    if (m_bIsEntityCurrentlyMoving != bCurrentlyMoving)
        SetEntityCurrentlyMoving(bCurrentlyMoving);
}

// Hides / shows the entity for its physical object. If it's dropped from the renderable list while invisible, it
// leaves or rejoins that list as it becomes invisible or visible.
void Asura_Entity_Renderable::SetInvisibleByPhysicalFlag(bool bInvisible)
{
    bool bWasInvisible = IsInvisible();
    m_bInvisibleByPhysicalFlag = bInvisible;
    if (m_bRemoveFromRenderableListIfInvisible && bWasInvisible != IsInvisible())
    {
        if (bInvisible)
            RemoveFromRenderableList();
        else
            AddToRenderableList();
        OnVisibilityChanged();
    }
}

// Hides / shows the entity for a cutscene; same as SetInvisibleByPhysicalFlag.
void Asura_Entity_Renderable::SetInvisibleByCutscene(bool bInvisible)
{
    bool bWasInvisible = IsInvisible();
    m_bInvisibleByCutscene = bInvisible;
    if (m_bRemoveFromRenderableListIfInvisible && bWasInvisible != IsInvisible())
    {
        if (bInvisible)
            RemoveFromRenderableList();
        else
            AddToRenderableList();
        OnVisibilityChanged();
    }
}
