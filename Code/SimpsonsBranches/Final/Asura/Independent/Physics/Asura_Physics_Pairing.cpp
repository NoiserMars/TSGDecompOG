// Pairings: pooled list of overlapping body pairs, their island assignment, contact finding and collision response.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Physics_Pairing.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Physics_RigidBodyDefinition.h"
#include "Asura_Physics_Island.h"
#include "Asura_Physics.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_AVector3.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Maths_Sqrt.h"
#include "Asura_Physics_CCD.h"
#include "Asura_Physics_CollisionMesh.h"
#include "Asura_OBB.h"
#include "Asura_RoundToInt.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Asura_Physics_Pairing::s_uNumberOfActivePairings;
Asura_MempoolHashListTemplate<Asura_Physics_Pairing> Asura_Physics_Pairing::s_xPairingsList(16);

// Contact points relative to the two centres of mass, the normal speed it must reach, and the inverse of its normal
// impulse denominator.
class PairingVelocityConstraint {
public:
    PairingVelocityConstraint();

    Asura_AVector3 m_xRelA;                              // +0
    Asura_AVector3 m_xRelB;                              // +12
    float m_fRequiredNormalSpeed;                        // +24
    float m_fInvNormalDenom;                             // +28
};

// Rotates and then translates each of the triangle's vertices.
inline void Asura_Physics_Tri::Transform(const Asura_AMatrix3x3 &xOri, const Asura_AVector3 &xPos)
{
    for (unsigned int u = 0; u < 3; u++) {
        m_xV[u] = m_xV[u] * xOri + xPos;
    }
}

inline bool Asura_Physics_Pairing::IsBroken() const
{
    return m_uLastUpdateStamp != Asura_Physics_System::GetPhysicsUpdateCount();
}

inline bool Asura_Physics_Island::IsPairingPresent(const Asura_Physics_Pairing *pxPairing) const
{
    for (Asura_Physics_Island_PairingNode *pxNode = m_pxPairingNode; pxNode; pxNode = pxNode->m_pxNextPairingNode) {
        if (pxNode->m_pxPairing == pxPairing)
            return true;
    }
    return false;
}

inline void Asura_Physics_Island::AddPairing(Asura_Physics_Pairing *pxPairing)
{
    Asura_Physics_Island_PairingNode *pxNode =
        (Asura_Physics_Island_PairingNode *)s_xMemory.AllocateBytes(sizeof(Asura_Physics_Island_PairingNode));
    if (pxNode) {
        pxNode->m_pxNextPairingNode = m_pxPairingNode;
        pxNode->m_pxPairing = pxPairing;
        m_pxPairingNode = pxNode;
    }
}

inline void Asura_Physics_Island::AddPairingIfNotAlreadyPresent(Asura_Physics_Pairing *pxPairing)
{
    for (Asura_Physics_Island_PairingNode *pxNode = m_pxPairingNode; pxNode; pxNode = pxNode->m_pxNextPairingNode) {
        if (pxPairing == pxNode->m_pxPairing)
            return;
    }
    AddPairing(pxPairing);
}

// Moves the other island's objects and pairings to the end of this island's lists.
inline void Asura_Physics_Island::MergeIsland(Asura_Physics_Island *pxIsland)
{
    Asura_Physics_Island_ObjectNode *pxObjectNode;
    for (pxObjectNode = pxIsland->m_pxObjectNode; pxObjectNode; pxObjectNode = pxObjectNode->m_pxNextObjectNode)
        pxObjectNode->m_pxObject->SetIsland(this);
    if (m_pxObjectNode) {
        pxObjectNode = m_pxObjectNode;
        while (pxObjectNode->m_pxNextObjectNode)
            pxObjectNode = pxObjectNode->m_pxNextObjectNode;
        pxObjectNode->m_pxNextObjectNode = pxIsland->m_pxObjectNode;
    } else {
        m_pxObjectNode = pxIsland->m_pxObjectNode;
    }
    pxIsland->m_pxObjectNode = 0;
    if (m_pxPairingNode) {
        Asura_Physics_Island_PairingNode *pxPairingNode = m_pxPairingNode;
        while (pxPairingNode->m_pxNextPairingNode)
            pxPairingNode = pxPairingNode->m_pxNextPairingNode;
        pxPairingNode->m_pxNextPairingNode = pxIsland->m_pxPairingNode;
    } else {
        m_pxPairingNode = pxIsland->m_pxPairingNode;
    }
    pxIsland->m_pxPairingNode = 0;
}

// Puts the pairing (and its dynamic bodies) into one island, creating or merging islands as needed.
inline void Asura_Physics_Island::AssignSameIsland(Asura_Physics_RigidBodyInstance *pxInstanceA,
                                            Asura_Physics_RigidBodyInstance *pxInstanceB, Asura_Physics_Pairing *pxPairing)
{
    Asura_Physics_Island *pxIslandA = pxInstanceA->GetIsland();
    if (!pxIslandA && !pxInstanceB->GetIsland()) {
        Asura_Physics_Island *pxIsland = Create();
        if (pxPairing)
            pxIsland->AddPairing(pxPairing);
        if (pxInstanceA->IsDynamic()) {
            pxIsland->AddObject(pxInstanceA);
            pxInstanceA->SetIsland(pxIsland);
        }
        if (pxInstanceB->IsDynamic()) {
            pxIsland->AddObject(pxInstanceB);
            pxInstanceB->SetIsland(pxIsland);
        }
    } else {
        Asura_Physics_Island *pxIslandB;
        if (pxIslandA && (pxIslandB = pxInstanceB->GetIsland()) != 0) {
            if (pxIslandA == pxIslandB) {
                if (pxPairing && !pxIslandA->IsPairingPresent(pxPairing))
                    pxIslandA->AddPairing(pxPairing);
            } else {
                pxIslandA->MergeIsland(pxIslandB);
                pxInstanceA->GetIsland()->AddPairing(pxPairing);
            }
        } else if (pxIslandA) {
            if (pxInstanceB->IsDynamic()) {
                pxIslandA->AddObject(pxInstanceB);
                pxInstanceB->SetIsland(pxIslandA);
                if (pxPairing)
                    pxIslandA->AddPairing(pxPairing);
            } else if (pxPairing) {
                pxIslandA->AddPairingIfNotAlreadyPresent(pxPairing);
            }
        } else {
            pxIslandB = pxInstanceB->GetIsland();
            if (pxInstanceA->IsDynamic()) {
                pxIslandB->AddObject(pxInstanceA);
                pxInstanceA->SetIsland(pxIslandB);
                if (pxPairing)
                    pxIslandB->AddPairing(pxPairing);
            } else if (pxPairing) {
                pxIslandB->AddPairingIfNotAlreadyPresent(pxPairing);
            }
        }
    }
}

// Pairing of two bodies whose boxes overlap and may collide; created if there isn't one yet.
Asura_Physics_Pairing *Asura_Physics_Pairing::GetOrCreatePairing(Asura_Physics_RigidBodyInstance *pxInstanceA,
                                                                 Asura_Physics_RigidBodyInstance *pxInstanceB,
                                                                 bool bAssignIslands)
{
    if (pxInstanceA->IsIgnore())
        return 0;
    if (pxInstanceA->GetHandleToIgnore() == pxInstanceB->GetHandle())
        return 0;
    if (pxInstanceB->IsIgnore())
        return 0;
    if (pxInstanceB->GetHandleToIgnore() == pxInstanceA->GetHandle())
        return 0;
    if (!pxInstanceA->CollisionGroupsAllowCollision(pxInstanceB))
        return 0;
    if (!pxInstanceA->GetBroadphaseAABB().Intersects(pxInstanceB->GetBroadphaseAABB()))
        return 0;
    unsigned int uHash = pxInstanceA->GetHandle() + (pxInstanceB->GetHandle() << 16);
    bool bNewNodeCreated;
    Asura_Physics_Pairing *pxPairing = s_xPairingsList.AddNode(uHash, bNewNodeCreated);
    if (!pxPairing)
        return 0;
    pxPairing->m_uLastUpdateStamp = Asura_Physics_System::GetPhysicsUpdateCount();
    if (bAssignIslands)
        Asura_Physics_Island::AssignSameIsland(pxInstanceA, pxInstanceB, pxPairing);
    if (bNewNodeCreated) {
        s_uNumberOfActivePairings++;
        pxPairing->m_pxInstanceA = pxInstanceA;
        pxPairing->m_pxInstanceB = pxInstanceB;
    }
    float fTotalInvMass = pxInstanceA->GetInvMass(true) + pxInstanceB->GetInvMass(true);
    if (fTotalInvMass > 0.0f)
        pxPairing->m_fMassCoefficient = 1.0f / fTotalInvMass;
    else
        pxPairing->m_fMassCoefficient = 0.0f;
    return pxPairing;
}

void Asura_Physics_Pairing::RemoveBrokenParings()
{
    s_xPairingsList.RemoveBrokenParings();
}

// Finds the contacts for the two bodies' collision proxies; true when the pairing should be destroyed.
bool Asura_Physics_Pairing::Update()
{
    if (m_pxInstanceA->IsAsleep() && m_pxInstanceB->IsAsleep())
        return false;
    if (m_pxInstanceA->IsIgnore() || m_pxInstanceB->IsIgnore())
        return true;
    if (!m_pxInstanceA->GetBroadphaseAABB().Intersects(m_pxInstanceB->GetBroadphaseAABB()))
        return true;
    if (m_pxInstanceA->GetCollisionProxy() == Asura_Physics_RigidBodyInstance::COLLISION_PROXY_POLYGONAL &&
        m_pxInstanceA->GetDefinition()->GetCollisionMesh()) {
        if (m_pxInstanceB->GetCollisionProxy() == Asura_Physics_RigidBodyInstance::COLLISION_PROXY_SPHERE)
            return !FindContactPoints_SweptSphereVsSweptPolygons(m_pxInstanceB, m_pxInstanceA);
        return !FindContactPoints_SweptOBBVsSweptPolygons(m_pxInstanceB, m_pxInstanceA);
    }
    if (m_pxInstanceB->GetCollisionProxy() == Asura_Physics_RigidBodyInstance::COLLISION_PROXY_POLYGONAL &&
        m_pxInstanceB->GetDefinition()->GetCollisionMesh()) {
        if (m_pxInstanceA->GetCollisionProxy() == Asura_Physics_RigidBodyInstance::COLLISION_PROXY_SPHERE)
            return !FindContactPoints_SweptSphereVsSweptPolygons(m_pxInstanceA, m_pxInstanceB);
        return !FindContactPoints_SweptOBBVsSweptPolygons(m_pxInstanceA, m_pxInstanceB);
    }
    if (m_pxInstanceA->GetCollisionProxy() == Asura_Physics_RigidBodyInstance::COLLISION_PROXY_SPHERE)
        return !FindContactPoints_SweptOBBVsSweptSphere(m_pxInstanceB, m_pxInstanceA);
    if (m_pxInstanceB->GetCollisionProxy() == Asura_Physics_RigidBodyInstance::COLLISION_PROXY_SPHERE)
        return !FindContactPoints_SweptOBBVsSweptSphere(m_pxInstanceA, m_pxInstanceB);
    return !FindContactPoints_SweptOBBs();
}

// Wakes the two bodies when the pairing goes (when asked to).
void Asura_Physics_Pairing::OnDeletion(bool bRemovePairingsFromIslands)
{
    s_uNumberOfActivePairings--;
    if (bRemovePairingsFromIslands) {
        m_pxInstanceA->WakeUp();
        m_pxInstanceB->WakeUp();
    }
}

bool Asura_Physics_Pairing::UsesInstance(const Asura_Physics_RigidBodyInstance *pxInstance) const
{
    bool bUsesInstance = false;
    if (pxInstance == m_pxInstanceA || pxInstance == m_pxInstanceB)
        bUsesInstance = true;
    return bUsesInstance;
}

#pragma dont_inline on
// Sequential impulses for up to ten contacts between two bodies, then a friction impulse at their average point.
void Asura_Physics_Pairing::CalculateCollisionResponses(unsigned int uNumberOfContacts,
                                                        const Asura_AVector3 *pxContactsOnA,
                                                        const Asura_AVector3 *pxContactsOnB,
                                                        const Asura_AVector3 &xAxis)
{
    if (m_pxInstanceB->IsActor() && m_pxInstanceA->IsDynamic() && !m_pxInstanceA->IsActor() &&
        m_pxInstanceA->GetActorsDontPushMe()) {
        CalculateCollisionResponses(m_pxInstanceA, m_pxInstanceB, uNumberOfContacts, pxContactsOnA, xAxis);
        return;
    }
    if (m_pxInstanceA->IsActor() && m_pxInstanceB->IsDynamic() && !m_pxInstanceB->IsActor() &&
        m_pxInstanceB->GetActorsDontPushMe()) {
        CalculateCollisionResponses(m_pxInstanceB, m_pxInstanceA, uNumberOfContacts, pxContactsOnB, -xAxis);
        return;
    }
    PairingVelocityConstraint axContact[10];
    Asura_AVector3 xCentreA;
    Asura_AVector3 xCentreB;
    xCentreA.Zero();
    xCentreB.Zero();
    float fNumVerts = 0.0f;
    Asura_AMatrix3x3 xInvInertiaTensorA(m_pxInstanceA->GetInvInertiaTensorDiagonal());
    Asura_AMatrix3x3 xInvInertiaTensorB(m_pxInstanceB->GetInvInertiaTensorDiagonal());
    float fElasticity = Asura_Maths::Sqrt(m_pxInstanceA->GetElasticity() * m_pxInstanceB->GetElasticity());
    float fFriction = Asura_Maths::Sqrt(m_pxInstanceA->GetFriction() * m_pxInstanceB->GetFriction());
    fFriction = Asura_Maths::Min(1.0f, fFriction);
    float fFrictionNormalImpulse = 0.0f;
    for (unsigned int u = 0; u < uNumberOfContacts; u++) {
        PairingVelocityConstraint &xContact = axContact[u];
        xContact.m_xRelA = pxContactsOnA[u] - m_pxInstanceA->m_xCentreOfMass;
        xContact.m_xRelB = pxContactsOnB[u] - m_pxInstanceB->m_xCentreOfMass;
        Asura_AVector3 xDenomA = xContact.m_xRelA ^ xAxis;
        Asura_AVector3 xDenomB = xContact.m_xRelB ^ xAxis;
        xDenomA = xDenomA * xInvInertiaTensorA;
        xDenomB = xDenomB * xInvInertiaTensorB;
        Asura_AVector3 xDenom = (xDenomA ^ xContact.m_xRelA) + (xDenomB ^ xContact.m_xRelB);
        xContact.m_fInvNormalDenom =
            (m_pxInstanceA->GetInvMass(true) + m_pxInstanceB->GetInvMass(true)) + xDenom * xAxis;
        if (xContact.m_fInvNormalDenom != 0.0f)
            xContact.m_fInvNormalDenom = 1.0f / xContact.m_fInvNormalDenom;
        Asura_AVector3 xRelVelocity;
        Asura_AVector3 xVelocityB;
        m_pxInstanceA->CalculateVelocityOfRelativePointOnBody(xContact.m_xRelA, xRelVelocity);
        m_pxInstanceB->CalculateVelocityOfRelativePointOnBody(xContact.m_xRelB, xVelocityB);
        xRelVelocity -= xVelocityB;
        float fNormalVelocity = xRelVelocity * xAxis;
        if (fNormalVelocity < 0.0f) {
            xContact.m_fRequiredNormalSpeed = -fNormalVelocity * fElasticity;
            fFrictionNormalImpulse += xContact.m_fInvNormalDenom * (-fNormalVelocity * (1.0f + fElasticity));
            xCentreA += pxContactsOnA[u];
            xCentreB += pxContactsOnB[u];
            fNumVerts += 1.0f;
        } else {
            xContact.m_fRequiredNormalSpeed = fNormalVelocity;
        }
    }
    if (fNumVerts == 0.0f)
        return;
    for (unsigned int uIterations = 0; uIterations < 10; uIterations++) {
        bool bSatisfied = true;
        for (unsigned int u = 0; u < uNumberOfContacts; u++) {
            if (axContact[u].m_fInvNormalDenom != 0.0f) {
                Asura_AVector3 xRelVelocity;
                Asura_AVector3 xVelocityB;
                m_pxInstanceA->CalculateVelocityOfRelativePointOnBody(axContact[u].m_xRelA, xRelVelocity);
                m_pxInstanceB->CalculateVelocityOfRelativePointOnBody(axContact[u].m_xRelB, xVelocityB);
                xRelVelocity -= xVelocityB;
                float fNormalVelocity = xRelVelocity * xAxis;
                bSatisfied = false;
                Asura_AVector3 xImpulse =
                    xAxis * ((axContact[u].m_fRequiredNormalSpeed - fNormalVelocity) * axContact[u].m_fInvNormalDenom);
                m_pxInstanceA->ApplyImpulseAtRelativePosition(axContact[u].m_xRelA, xImpulse);
                xImpulse = -xImpulse;
                m_pxInstanceB->ApplyImpulseAtRelativePosition(axContact[u].m_xRelB, xImpulse);
            }
        }
        if (bSatisfied)
            break;
    }
    if (m_pxInstanceA->m_xAngularVelocity.Magnitude() < 0.0001f)
        m_pxInstanceA->m_xAngularVelocity.Zero();
    if (m_pxInstanceA->m_xLinearVelocity.Magnitude() < 0.0001f)
        m_pxInstanceA->m_xLinearVelocity.Zero();
    if (m_pxInstanceB->m_xAngularVelocity.Magnitude() < 0.0001f)
        m_pxInstanceB->m_xAngularVelocity.Zero();
    if (m_pxInstanceB->m_xLinearVelocity.Magnitude() < 0.0001f)
        m_pxInstanceB->m_xLinearVelocity.Zero();
    if (fNumVerts == 0.0f)
        return;
    xCentreA /= fNumVerts;
    xCentreB /= fNumVerts;
    Asura_AVector3 xRelA = xCentreA - m_pxInstanceA->m_xCentreOfMass;
    Asura_AVector3 xRelB = xCentreB - m_pxInstanceB->m_xCentreOfMass;
    Asura_AVector3 xRelVelocity;
    Asura_AVector3 xVelocityB;
    m_pxInstanceA->CalculateVelocityOfRelativePointOnBody(xRelA, xRelVelocity);
    m_pxInstanceB->CalculateVelocityOfRelativePointOnBody(xRelB, xVelocityB);
    xRelVelocity -= xVelocityB;
    Asura_AVector3 xTangent = xRelVelocity - xAxis * (xRelVelocity * xAxis);
    float fTangentSpeed = xTangent.NormaliseReturningMagnitude();
    if (fTangentSpeed > 0.0001f) {
        Asura_AVector3 xDenomA = xRelA ^ xTangent;
        Asura_AVector3 xDenomB = xRelB ^ xTangent;
        xDenomA = xDenomA * xInvInertiaTensorA;
        xDenomB = xDenomB * xInvInertiaTensorB;
        Asura_AVector3 xDenom = (xDenomA ^ xRelA) + (xDenomB ^ xRelB);
        float fImpulse = fTangentSpeed / (xDenom * xTangent + (m_pxInstanceA->GetInvMass(true) + m_pxInstanceB->GetInvMass(true)));
        fImpulse = Asura_Maths::Min(fImpulse, fFriction * Asura_Maths::Abs(fFrictionNormalImpulse));
        Asura_AVector3 xImpulse = -xTangent * fImpulse;
        m_pxInstanceA->ApplyImpulseAtRelativePosition(xRelA, xImpulse);
        xImpulse = -xImpulse;
        m_pxInstanceB->ApplyImpulseAtRelativePosition(xRelB, xImpulse);
        m_pxInstanceA->m_xAngularVelocity =
            m_pxInstanceA->m_xAngularVelocity - xAxis * (0.05f * (fFriction * (m_pxInstanceA->m_xAngularVelocity * xAxis)));
        m_pxInstanceB->m_xAngularVelocity =
            m_pxInstanceB->m_xAngularVelocity - xAxis * (0.05f * (fFriction * (m_pxInstanceB->m_xAngularVelocity * xAxis)));
    }
}

#pragma dont_inline reset
inline PairingVelocityConstraint::PairingVelocityConstraint() {}
#pragma dont_inline on

// Same for a dynamic body pushed by an actor that doesn't move: only the dynamic body gets impulses.
void Asura_Physics_Pairing::CalculateCollisionResponses(Asura_Physics_RigidBodyInstance *pxDynamicInstance,
                                                        Asura_Physics_RigidBodyInstance *pxActorInstance,
                                                        unsigned int uNumberOfContacts,
                                                        const Asura_AVector3 *pxContacts, const Asura_AVector3 &xAxis)
{
    PairingVelocityConstraint axContact[10];
    Asura_AVector3 xCentre;
    Asura_AVector3 xCentreUnused;
    xCentre.Zero();
    xCentreUnused.Zero();
    float fNumVerts = 0.0f;
    Asura_AMatrix3x3 xInvInertiaTensor(pxDynamicInstance->GetInvInertiaTensorDiagonal());
    float fElasticity = Asura_Maths::Sqrt(pxDynamicInstance->GetElasticity() * pxActorInstance->GetElasticity());
    float fFriction = Asura_Maths::Sqrt(pxDynamicInstance->GetFriction() * pxActorInstance->GetFriction());
    fFriction = Asura_Maths::Min(1.0f, fFriction);
    float fFrictionNormalImpulse = 0.0f;
    for (unsigned int u = 0; u < uNumberOfContacts; u++) {
        PairingVelocityConstraint &xContact = axContact[u];
        xContact.m_xRelA = pxContacts[u] - pxDynamicInstance->m_xCentreOfMass;
        Asura_AVector3 xDenomA = xContact.m_xRelA ^ xAxis;
        xDenomA = xDenomA * xInvInertiaTensor;
        Asura_AVector3 xDenom = xDenomA ^ xContact.m_xRelA;
        xContact.m_fInvNormalDenom = pxDynamicInstance->GetInvMass(true) + xDenom * xAxis;
        if (xContact.m_fInvNormalDenom != 0.0f)
            xContact.m_fInvNormalDenom = 1.0f / xContact.m_fInvNormalDenom;
        Asura_AVector3 xRelVelocity;
        pxDynamicInstance->CalculateVelocityOfRelativePointOnBody(xContact.m_xRelA, xRelVelocity);
        float fNormalVelocity = xRelVelocity * xAxis;
        if (fNormalVelocity < 0.0f) {
            xContact.m_fRequiredNormalSpeed = -fNormalVelocity * fElasticity;
            fFrictionNormalImpulse += xContact.m_fInvNormalDenom * (-fNormalVelocity * (1.0f + fElasticity));
            xCentre += pxContacts[u];
            fNumVerts += 1.0f;
        } else {
            xContact.m_fRequiredNormalSpeed = fNormalVelocity;
        }
    }
    if (fNumVerts == 0.0f)
        return;
    for (unsigned int uIteration = 0; uIteration < 10; uIteration++) {
        bool bFinished = true;
        for (unsigned int u = 0; u < uNumberOfContacts; u++) {
            if (axContact[u].m_fInvNormalDenom != 0.0f) {
                Asura_AVector3 xRelVelocity;
                pxDynamicInstance->CalculateVelocityOfRelativePointOnBody(axContact[u].m_xRelA, xRelVelocity);
                float fNormalVelocity = xRelVelocity * xAxis;
                bFinished = false;
                Asura_AVector3 xImpulse =
                    xAxis * ((axContact[u].m_fRequiredNormalSpeed - fNormalVelocity) * axContact[u].m_fInvNormalDenom);
                pxDynamicInstance->ApplyImpulseAtRelativePosition(axContact[u].m_xRelA, xImpulse);
            }
        }
        if (bFinished)
            break;
    }
    if (pxDynamicInstance->m_xAngularVelocity.Magnitude() < 0.0001f)
        pxDynamicInstance->m_xAngularVelocity.Zero();
    if (pxDynamicInstance->m_xLinearVelocity.Magnitude() < 0.0001f)
        pxDynamicInstance->m_xLinearVelocity.Zero();
    if (fNumVerts == 0.0f)
        return;
    xCentre /= fNumVerts;
    Asura_AVector3 xRel = xCentre - pxDynamicInstance->m_xCentreOfMass;
    Asura_AVector3 xRelVelocity;
    pxDynamicInstance->CalculateVelocityOfRelativePointOnBody(xRel, xRelVelocity);
    Asura_AVector3 xTangent = xRelVelocity - xAxis * (xRelVelocity * xAxis);
    float fTangentSpeed = xTangent.NormaliseReturningMagnitude();
    Asura_AVector3 xDenomA = xRel ^ xTangent;
    xDenomA = xDenomA * xInvInertiaTensor;
    Asura_AVector3 xDenom = xDenomA ^ xRel;
    float fImpulse = fTangentSpeed / (pxDynamicInstance->GetInvMass(true) + xDenom * xTangent);
    fImpulse = Asura_Maths::Min(fImpulse, fFriction * Asura_Maths::Abs(fFrictionNormalImpulse));
    Asura_AVector3 xImpulse = -xTangent * fImpulse;
    pxDynamicInstance->ApplyImpulseAtRelativePosition(xRel, xImpulse);
    pxDynamicInstance->m_xAngularVelocity = pxDynamicInstance->m_xAngularVelocity -
        xAxis * (0.05f * (fFriction * (pxDynamicInstance->m_xAngularVelocity * xAxis)));
}
#pragma dont_inline reset

// SAT on the two swept boxes over the step (the 15 face and edge axes). On a hit: moves them back to the time of
// impact (or apart by the penetration), finds the contacts and responds.
bool Asura_Physics_Pairing::FindContactPoints_SweptOBBs()
{
    const Asura_AMatrix3x3 &xObjectAOrient = m_pxInstanceA->GetOrientation();
    const Asura_AMatrix3x3 &xObjectBOrient = m_pxInstanceB->GetOrientation();
    Asura_AVector3 axAxes[15] = {
        xObjectAOrient.GetColumn1() ^ xObjectBOrient.GetColumn1(),
        xObjectAOrient.GetColumn1() ^ xObjectBOrient.GetColumn2(),
        xObjectAOrient.GetColumn1() ^ xObjectBOrient.GetColumn3(),
        xObjectAOrient.GetColumn2() ^ xObjectBOrient.GetColumn1(),
        xObjectAOrient.GetColumn2() ^ xObjectBOrient.GetColumn2(),
        xObjectAOrient.GetColumn2() ^ xObjectBOrient.GetColumn3(),
        xObjectAOrient.GetColumn3() ^ xObjectBOrient.GetColumn1(),
        xObjectAOrient.GetColumn3() ^ xObjectBOrient.GetColumn2(),
        xObjectAOrient.GetColumn3() ^ xObjectBOrient.GetColumn3(),
        xObjectAOrient.GetColumn1(),
        xObjectAOrient.GetColumn2(),
        xObjectAOrient.GetColumn3(),
        xObjectBOrient.GetColumn1(),
        xObjectBOrient.GetColumn2(),
        xObjectBOrient.GetColumn3()
    };
    float afSeparationDistance[15];
    float fOverlapMinTime = 0.0f;
    float fOverlapMaxTime = 1.0f;
    unsigned int uBestAxis = 15;
    Asura_AVector3 xVelocityA = m_pxInstanceA->m_xCentreOfMass - m_pxInstanceA->m_xPreviousCentreOfMass;
    Asura_AVector3 xVelocityB = m_pxInstanceB->m_xCentreOfMass - m_pxInstanceB->m_xPreviousCentreOfMass;
    Asura_AVector3 xRelativeVelocity = xVelocityB - xVelocityA;
    const Asura_AVector3 xAToB = m_pxInstanceB->m_xPreviousCentreOfMass - m_pxInstanceA->m_xPreviousCentreOfMass;
    unsigned int u;
    for (u = 0; u < 15; u++) {
        afSeparationDistance[u] = 2.5e29f;
        if (axAxes[u].MagnitudeSquared() < 0.001f)
            continue;
        if (axAxes[u] * xAToB > 0.0f)
            axAxes[u] = -axAxes[u];
        axAxes[u].Normalise();
        float fCentreA = 0.0f;
        float fExtentsA = 0.0f;
        m_pxInstanceA->GetCentreAndHalfExtentAlongAxis(axAxes[u], fCentreA, fExtentsA);
        float fCentreB = 0.0f;
        float fExtentsB = 0.0f;
        m_pxInstanceB->GetCentreAndHalfExtentAlongAxis(axAxes[u], fCentreB, fExtentsB);
        float fRelativeVelocityAlongAxis = xRelativeVelocity * axAxes[u];
        float fMinkowskiSumMin = fCentreA - fCentreB - fExtentsA - fExtentsB;
        float fMinkowskiSumMax = fCentreA - fCentreB + fExtentsA + fExtentsB;
        float fRayMin = Asura_Maths::Min(0.0f, -fRelativeVelocityAlongAxis);
        float fRayMax = Asura_Maths::Max(0.0f, -fRelativeVelocityAlongAxis);
        if (fRayMax < fMinkowskiSumMin || fRayMin > fMinkowskiSumMax)
            return false;
        float fTime1 = 0.0f;
        float fTime2 = 1.0f;
        if (Asura_Maths::Abs(fRelativeVelocityAlongAxis) > 1e-5f) {
            fTime1 = (fMinkowskiSumMax + fRelativeVelocityAlongAxis) / fRelativeVelocityAlongAxis;
            fTime2 = (fMinkowskiSumMin + fRelativeVelocityAlongAxis) / fRelativeVelocityAlongAxis;
        }
        float fMinTime = Asura_Maths::Min(fTime1, fTime2);
        float fMaxTime = Asura_Maths::Max(fTime1, fTime2);
        if (fMinTime > fOverlapMinTime) {
            fOverlapMinTime = fMinTime;
            uBestAxis = u;
        }
        fOverlapMaxTime = Asura_Maths::Min(fOverlapMaxTime, fMaxTime);
        if (fOverlapMaxTime < fOverlapMinTime)
            return false;
        afSeparationDistance[u] = Asura_Maths::Min(fMinkowskiSumMax, -fMinkowskiSumMin);
    }
    float fMinimumDistance = 1e30f;
    if (fOverlapMinTime <= 0.0f) {
        uBestAxis = 15;
        for (u = 0; u < 15; u++) {
            if (axAxes[u].MagnitudeSquared() < 0.001f)
                continue;
            float fSeparation = afSeparationDistance[u];
            if (fSeparation > 0.0f && fSeparation < fMinimumDistance) {
                fMinimumDistance = fSeparation;
                uBestAxis = u;
            } else if (fSeparation <= 0.0f) {
                return false;
            }
        }
    }
    if (uBestAxis >= 15)
        return false;
    Asura_AVector3 xAxis(axAxes[uBestAxis]);
    Asura_AVector3 xImpulseA;
    Asura_AVector3 xImpulseB;
    xImpulseA.Zero();
    xImpulseB.Zero();
    if (fOverlapMinTime >= 1.0f)
        return false;
    if (fOverlapMinTime > 0.0f) {
        float fTime = 1.0f - fOverlapMinTime;
        if (m_pxInstanceA->IsDynamic() && !m_pxInstanceA->IsActor())
            xImpulseA = -xVelocityA * fTime;
        if (m_pxInstanceB->IsDynamic() && !m_pxInstanceB->IsActor())
            xImpulseB = -xVelocityB * fTime;
    } else {
        float fPush = m_fMassCoefficient * (0.001f + fMinimumDistance);
        float fPushA = Asura_Maths::Min(fPush * m_pxInstanceA->GetInvMass(true),
                                        0.9f * m_pxInstanceA->GetDefinition()->GetMinimumRadius());
        float fPushB = Asura_Maths::Min(fPush * m_pxInstanceB->GetInvMass(true),
                                        0.9f * m_pxInstanceB->GetDefinition()->GetMinimumRadius());
        xImpulseA = xAxis * fPushA;
        xImpulseB = -xAxis * fPushB;
    }
    Asura_AVector3 axContactPointsForA[10];
    Asura_AVector3 axContactPointsForB[10];
    unsigned int uNumberOfContactPoints = Asura_Physics_CCD::FindContactPointsFromSupportFeatures(
        axContactPointsForA, axContactPointsForB, GetInstanceA(), GetInstanceB(), xAxis);
    if (!uNumberOfContactPoints)
        return false;
    CalculateCollisionResponses(uNumberOfContactPoints, axContactPointsForA, axContactPointsForB, xAxis);
    if (m_pxInstanceA->IsDynamic())
        m_pxInstanceA->m_xCentreOfMass += xImpulseA;
    if (m_pxInstanceB->IsDynamic())
        m_pxInstanceB->m_xCentreOfMass += xImpulseB;
    NotifyObjectsOfCollision(xAxis);
    return true;
}

// Sweeps the box against each triangle of the polygon body's mesh (in the polygon body's frame of motion). If the box
// already overlaps, each intersected triangle is resolved by penetration instead. A swept hit moves the bodies back to
// the earliest time of impact.
bool Asura_Physics_Pairing::FindContactPoints_SweptOBBVsSweptPolygons(Asura_Physics_RigidBodyInstance *pxOBBInstance,
                                                                      Asura_Physics_RigidBodyInstance *pxPolygonInstance)
{
    bool bCollisionOccurred = false;
    bool bPenetrationCase = false;
    Asura_OBB xOBB(pxOBBInstance->GetHalfExtents(), pxOBBInstance->m_xCentreOfMass, pxOBBInstance->GetOrientation());
    pxPolygonInstance->CalculateRenderingPosition();
    float fTimeToImpact = 1.0f;
    Asura_AVector3 xAxisOfImpact;
    xAxisOfImpact.Zero();
    Asura_Physics_Tri xImpactTri;
    Asura_AVector3 xRelativeVelocity =
        (pxOBBInstance->m_xCentreOfMass - pxOBBInstance->m_xPreviousCentreOfMass) -
        (pxPolygonInstance->m_xCentreOfMass - pxPolygonInstance->m_xPreviousCentreOfMass);
    xOBB.SetCentre(pxOBBInstance->m_xPreviousCentreOfMass +
                   (pxPolygonInstance->m_xCentreOfMass - pxPolygonInstance->m_xPreviousCentreOfMass));
    if (xRelativeVelocity.MagnitudeSquared() == 0.0f)
        bPenetrationCase = true;
    Asura_Physics_CollisionMesh_Iterator xTriIterator(pxPolygonInstance->GetDefinition()->GetCollisionMesh());
    xTriIterator.AccessFirstTri();
    Asura_Physics_Tri xTri;
    while (xTriIterator.GetCurrentTri(xTri)) {
        xTri.Transform(pxPolygonInstance->GetOrientation(), pxPolygonInstance->m_xInstancePosition);
        if (!bPenetrationCase) {
            Asura_AVector3 xAxis;
            unsigned int uFirstPlane = 0;
            bool bHitEdge;
            float fTime = Asura_Physics_CCD::FindTimeOfIntersection_SweptOBBVsTri(xOBB, xRelativeVelocity, xTri, xAxis,
                                                                                 uFirstPlane, bHitEdge, false);
            if (fTime <= 0.0f) {
                bPenetrationCase = true;
                xOBB.SetCentre(pxOBBInstance->m_xCentreOfMass);
            } else if (fTime < fTimeToImpact) {
                fTimeToImpact = fTime;
                xAxisOfImpact = xAxis;
                xImpactTri = xTri;
            }
        }
        if (bPenetrationCase) {
            float fPenetration;
            Asura_AVector3 xAxis;
            if (Asura_Physics_CCD::DoesOBBIntersectTri(xOBB, xTri, fPenetration, xAxis)) {
                bCollisionOccurred = true;
                Asura_AVector3 axContactPointsForA[10];
                Asura_AVector3 axContactPointsForB[10];
                unsigned int uNumberOfContactPoints = Asura_Physics_CCD::FindContactPoints_OBBTri(
                    axContactPointsForA, axContactPointsForB, pxOBBInstance, xTri, xAxis);
                Asura_AVector3 xPush = xAxis * (0.001f + fPenetration) * m_fMassCoefficient;
                Asura_AVector3 xImpulseOBB = xPush * pxOBBInstance->GetInvMass(true);
                Asura_AVector3 xImpulsePolygon = -xPush * pxPolygonInstance->GetInvMass(true);
                if (m_pxInstanceA == pxOBBInstance) {
                    NotifyObjectsOfCollision(xAxis);
                    CalculateCollisionResponses(uNumberOfContactPoints, axContactPointsForA, axContactPointsForB, xAxis);
                } else {
                    NotifyObjectsOfCollision(-xAxis);
                    CalculateCollisionResponses(uNumberOfContactPoints, axContactPointsForB, axContactPointsForA, -xAxis);
                }
                if (pxOBBInstance->IsDynamic()) {
                    pxOBBInstance->m_xCentreOfMass += xImpulseOBB;
                    xOBB.SetCentre(pxOBBInstance->m_xCentreOfMass);
                }
                if (pxPolygonInstance->IsDynamic()) {
                    pxPolygonInstance->m_xCentreOfMass += xImpulsePolygon;
                    pxPolygonInstance->m_xInstancePosition += xImpulsePolygon;
                }
            }
        }
        xTriIterator.AccessNextTri();
    }
    if (!bPenetrationCase && fTimeToImpact < 1.0f) {
        float fTime = 1.0f - fTimeToImpact;
        bCollisionOccurred = true;
        xAxisOfImpact.Normalise();
        Asura_AVector3 axContactPointsForA[10];
        Asura_AVector3 axContactPointsForB[10];
        unsigned int uNumberOfContactPoints = Asura_Physics_CCD::FindContactPoints_OBBTri(
            axContactPointsForA, axContactPointsForB, pxOBBInstance, xImpactTri, xAxisOfImpact);
        if (m_pxInstanceA == pxOBBInstance) {
            NotifyObjectsOfCollision(xAxisOfImpact);
            CalculateCollisionResponses(uNumberOfContactPoints, axContactPointsForA, axContactPointsForB, xAxisOfImpact);
        } else {
            NotifyObjectsOfCollision(-xAxisOfImpact);
            CalculateCollisionResponses(uNumberOfContactPoints, axContactPointsForB, axContactPointsForA, -xAxisOfImpact);
        }
        if (m_pxInstanceA->IsDynamic() && !m_pxInstanceA->IsActor()) {
            Asura_AVector3 xVelocity = m_pxInstanceA->m_xCentreOfMass - m_pxInstanceA->m_xPreviousCentreOfMass;
            m_pxInstanceA->m_xCentreOfMass -= xVelocity * fTime;
            m_pxInstanceA->m_xCentreOfMass += m_pxInstanceA->m_xLinearVelocity * fTime;
        }
        if (m_pxInstanceB->IsDynamic() && !m_pxInstanceB->IsActor()) {
            Asura_AVector3 xVelocity = m_pxInstanceB->m_xCentreOfMass - m_pxInstanceB->m_xPreviousCentreOfMass;
            m_pxInstanceB->m_xCentreOfMass -= xVelocity * fTime;
            m_pxInstanceB->m_xCentreOfMass += m_pxInstanceB->m_xLinearVelocity * fTime;
        }
    }
    return bCollisionOccurred;
}

// Steps the sphere along its movement in radius-sized steps until it touches the box (ignoring touches it's already
// moving away from), then pushes the two apart and responds at the contact.
bool Asura_Physics_Pairing::FindContactPoints_SweptOBBVsSweptSphere(Asura_Physics_RigidBodyInstance *pxOBBInstance,
                                                                    Asura_Physics_RigidBodyInstance *pxSphereInstance)
{
    float fPenetration;
    Asura_AVector3 xAxis;
    Asura_OBB xOBB(pxOBBInstance->GetHalfExtents(), pxOBBInstance->m_xCentreOfMass, pxOBBInstance->GetOrientation());
    float fSphereRadius = pxSphereInstance->GetDefinition()->GetMaximumRadius();
    Asura_AVector3 xSphereCentre = pxSphereInstance->m_xPreviousCentreOfMass;
    Asura_AVector3 xDisplacement = pxSphereInstance->m_xCentreOfMass - pxSphereInstance->m_xPreviousCentreOfMass;
    float fDistance = xDisplacement.NormaliseReturningMagnitude();
    unsigned int uIterations = RoundToInt(fDistance / fSphereRadius) + 1;
    float fStep = fDistance / uIterations;
    if (fStep > 0.0f)
        xDisplacement *= fStep;
    else
        xDisplacement.Zero();
    bool bCollisionOccurred =
        Asura_Physics_CCD::DoesOBBIntersectSphere(xOBB, xSphereCentre, fSphereRadius, fPenetration, xAxis);
    if (bCollisionOccurred && xAxis * xDisplacement < 0.0f)
        bCollisionOccurred = false;
    while (!bCollisionOccurred && uIterations--) {
        xSphereCentre += xDisplacement;
        bCollisionOccurred = Asura_Physics_CCD::DoesOBBIntersectSphere(xOBB, xSphereCentre, fSphereRadius, fPenetration,
                                                                       xAxis);
        if (uIterations && bCollisionOccurred && xAxis * xDisplacement < 0.0f)
            bCollisionOccurred = false;
    }
    pxSphereInstance->m_xCentreOfMass = xSphereCentre;
    if (bCollisionOccurred) {
        fPenetration *= m_fMassCoefficient;
        if (pxOBBInstance->IsDynamic())
            pxOBBInstance->m_xCentreOfMass +=
                xAxis * Asura_Maths::Max(fPenetration * pxOBBInstance->GetInvMass(true), 0.001f);
        if (pxSphereInstance->IsDynamic())
            pxSphereInstance->m_xCentreOfMass -=
                xAxis * Asura_Maths::Max(fPenetration * pxSphereInstance->GetInvMass(true), 0.001f);
        Asura_AVector3 xContact = pxSphereInstance->m_xCentreOfMass + xAxis * fSphereRadius;
        if (m_pxInstanceA == pxOBBInstance) {
            NotifyObjectsOfCollision(xAxis);
            CalculateCollisionResponses(1, &xContact, &xContact, xAxis);
        } else {
            NotifyObjectsOfCollision(-xAxis);
            CalculateCollisionResponses(1, &xContact, &xContact, -xAxis);
        }
    }
    return bCollisionOccurred;
}

// Steps the sphere along its movement in radius-sized steps, testing every triangle of the polygon body at each step
// (ignoring touches it's moving away from until the last step), then pushes it out and responds at the contact.
bool Asura_Physics_Pairing::FindContactPoints_SweptSphereVsSweptPolygons(Asura_Physics_RigidBodyInstance *pxSphereInstance,
                                                                         Asura_Physics_RigidBodyInstance *pxPolygonInstance)
{
    bool bCollisionOccurred = false;
    float fPenetration;
    Asura_AVector3 xAxis;
    Asura_AVector3 xContactPoint;
    float fSphereRadius = pxSphereInstance->GetDefinition()->GetMaximumRadius();
    Asura_AVector3 xSphereCentre = pxSphereInstance->m_xPreviousCentreOfMass;
    Asura_AVector3 xDisplacement = pxSphereInstance->m_xCentreOfMass - pxSphereInstance->m_xPreviousCentreOfMass;
    float fDistance = xDisplacement.NormaliseReturningMagnitude();
    unsigned int uIterations = RoundToInt(fDistance / fSphereRadius) + 1;
    float fStep = fDistance / uIterations;
    if (fStep > 0.0f)
        xDisplacement *= fStep;
    else
        xDisplacement.Zero();
    Asura_Physics_CollisionMesh_Iterator xTriIterator(pxPolygonInstance->GetDefinition()->GetCollisionMesh());
    Asura_Physics_Tri xTri;
    xTriIterator.AccessFirstTri();
    while (xTriIterator.GetCurrentTri(xTri)) {
        xTri.Transform(pxPolygonInstance->GetOrientation(), pxPolygonInstance->m_xInstancePosition);
        bool bCollisionWithThisTri = Asura_Physics_CCD::FindPenetration_SphereVsTri(xTri, xSphereCentre, fSphereRadius,
                                                                                   fPenetration, xAxis, xContactPoint);
        if (bCollisionWithThisTri && xAxis * xDisplacement < 0.0f) {
            bCollisionOccurred = true;
            fPenetration *= m_fMassCoefficient;
            if (pxSphereInstance->IsDynamic()) {
                xSphereCentre += xAxis * Asura_Maths::Max(fPenetration * pxSphereInstance->GetInvMass(true), 0.001f);
                pxSphereInstance->m_xCentreOfMass = xSphereCentre;
            }
            Asura_AVector3 xContact = xSphereCentre - xAxis * fSphereRadius;
            if (m_pxInstanceA == pxSphereInstance) {
                NotifyObjectsOfCollision(xAxis);
                CalculateCollisionResponses(1, &xContact, &xContact, xAxis);
            } else {
                NotifyObjectsOfCollision(-xAxis);
                CalculateCollisionResponses(1, &xContact, &xContact, -xAxis);
            }
        }
        xTriIterator.AccessNextTri();
    }
    while (!bCollisionOccurred && uIterations--) {
        xSphereCentre += xDisplacement;
        xTriIterator.AccessFirstTri();
        while (xTriIterator.GetCurrentTri(xTri)) {
            xTri.Transform(pxPolygonInstance->GetOrientation(), pxPolygonInstance->m_xInstancePosition);
            bool bCollisionWithThisTri = Asura_Physics_CCD::FindPenetration_SphereVsTri(
                xTri, xSphereCentre, fSphereRadius, fPenetration, xAxis, xContactPoint);
            if (bCollisionWithThisTri && (!uIterations || xAxis * xDisplacement < 0.0f)) {
                bCollisionOccurred = true;
                fPenetration *= m_fMassCoefficient;
                if (pxSphereInstance->IsDynamic()) {
                    xSphereCentre +=
                        xAxis * Asura_Maths::Max(fPenetration * pxSphereInstance->GetInvMass(true), 0.001f);
                    pxSphereInstance->m_xCentreOfMass = xSphereCentre;
                }
                Asura_AVector3 xContact = xSphereCentre - xAxis * fSphereRadius;
                if (m_pxInstanceA == pxSphereInstance) {
                    NotifyObjectsOfCollision(xAxis);
                    CalculateCollisionResponses(1, &xContact, &xContact, xAxis);
                } else {
                    NotifyObjectsOfCollision(-xAxis);
                    CalculateCollisionResponses(1, &xContact, &xContact, -xAxis);
                }
            }
            xTriIterator.AccessNextTri();
        }
    }
    pxSphereInstance->m_xCentreOfMass = xSphereCentre;
    return bCollisionOccurred;
}

// Wakes the bodies, marks awake partners, reports the collision, links rest frames and marks floor contact.
void Asura_Physics_Pairing::NotifyObjectsOfCollision(const Asura_AVector3 &xAxis)
{
    if (m_pxInstanceA->IsAsleep())
        m_pxInstanceA->WakeUp();
    if (m_pxInstanceB->IsAsleep())
        m_pxInstanceB->WakeUp();
    if (m_pxInstanceB->IsWideAwake())
        m_pxInstanceA->m_bHasAwakePartner = true;
    if (m_pxInstanceA->IsWideAwake())
        m_pxInstanceB->m_bHasAwakePartner = true;
    m_pxInstanceA->AddObjectCollisionReport(m_pxInstanceB);
    m_pxInstanceB->AddObjectCollisionReport(m_pxInstanceA);
    if (m_pxInstanceA->m_bOwnsRestFrame && !m_pxInstanceB->m_bOwnsRestFrame && xAxis.m_fY > 0.70710677f)
        m_pxInstanceB->LinkToRestFrame(m_pxInstanceA->m_pxRestFrame);
    if (m_pxInstanceB->m_bOwnsRestFrame && !m_pxInstanceA->m_bOwnsRestFrame && xAxis.m_fY < -0.70710677f)
        m_pxInstanceA->LinkToRestFrame(m_pxInstanceB->m_pxRestFrame);
    if (m_pxInstanceA->IsDynamic() && xAxis.m_fY < -0.70710677f) {
        if (!m_pxInstanceA->m_bActor || !m_pxInstanceB->m_bActorsSlideOffMe)
            m_pxInstanceA->m_bIsInContactWithFloor = true;
        m_pxInstanceA->m_xJumpVelocity.Zero();
    }
    if (m_pxInstanceB->IsDynamic() && xAxis.m_fY > 0.70710677f) {
        if (!m_pxInstanceB->m_bActor || !m_pxInstanceA->m_bActorsSlideOffMe)
            m_pxInstanceB->m_bIsInContactWithFloor = true;
        m_pxInstanceB->m_xJumpVelocity.Zero();
    }
}
