// AI behaviour managers. The create-goal message hands a manager its behaviour types. Run modes: in sequence (with
// loops), best-scoring, random or shuffled, or all at once.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Behaviour_Manager.h"
#include "Axon_Brain.h"
#include "Asura_Message.h"
#include "Asura_Random.h"
#include "Asura_Mem.h"   // memcpy

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Behaviour_Manager_Sequential::Axon_Behaviour_Manager_Sequential(Axon_Brain *pxBrain)
    : Axon_Behaviour(1), m_pxBrain(pxBrain), m_iNumBehaviours(0), m_puBehaviourTypes(0), m_iNumLoops(0),
      m_iBehaviourIndex(0), m_iLoopIndex(0)
{
}

Axon_Behaviour_Manager_Sequential::~Axon_Behaviour_Manager_Sequential()
{
    delete[] m_puBehaviourTypes;
}

bool Axon_Behaviour_Manager_Sequential::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage->m_usMsgID == ASURA_MSG_AXON_CREATE_GOAL) {
        const Axon_Msg_Create_Manager_Behaviour *pxData = (const Axon_Msg_Create_Manager_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            m_iNumBehaviours = pxData->m_iNumBehaviours;
            if (!m_iNumBehaviours)
                return false;
            m_puBehaviourTypes = new unsigned int[m_iNumBehaviours];
            if (!m_puBehaviourTypes)
                return false;
            memcpy(m_puBehaviourTypes, pxData->m_puBehaviourTypes, m_iNumBehaviours * sizeof(unsigned int));
            m_iNumLoops = pxData->m_iNumLoops;
            return true;
        }
    }
    return false;
}

bool Axon_Behaviour_Manager_Sequential::Activate()
{
    m_iBehaviourIndex = 0;
    m_iLoopIndex = 0;
    Axon_Behaviour *pxNewBehaviour = m_pxBrain->CreateBehaviour(m_puBehaviourTypes[0], 0);
    if (!pxNewBehaviour)
        return false;
    LinkChild(pxNewBehaviour);
    return true;
}

void Axon_Behaviour_Manager_Sequential::Deactivate()
{
    Axon_Behaviour *pxChildBehaviour = m_pxChild;
    if (pxChildBehaviour) {
        UnlinkChild(pxChildBehaviour);
        m_pxBrain->DestroyBehaviour(pxChildBehaviour);
    }
    m_iBehaviourIndex = 0;
    m_iLoopIndex = 0;
}

void Axon_Behaviour_Manager_Sequential::Update(const float fTimeslice)
{
    if (m_pxChild && m_pxChild->m_bIsFinished) {
        Axon_Behaviour *pxBehaviour = m_pxChild;
        UnlinkChild(pxBehaviour);
        pxBehaviour->DoDeactivate();
        m_pxBrain->DestroyBehaviour(pxBehaviour);
        if (++m_iBehaviourIndex == m_iNumBehaviours) {
            if (!m_iNumLoops || ++m_iLoopIndex < m_iNumLoops) {
                m_iBehaviourIndex = 0;
            } else {
                m_bIsFinished = true;
                return;
            }
        }
        pxBehaviour = m_pxBrain->CreateBehaviour(m_puBehaviourTypes[m_iBehaviourIndex], 0);
        if (!pxBehaviour) {
            m_bIsInError = true;
            return;
        }
        pxBehaviour->DoActivate();
        LinkChild(pxBehaviour);
    }
}

Axon_Behaviour_Manager_OneOf::Axon_Behaviour_Manager_OneOf(Axon_Brain *pxBrain)
    : Axon_Behaviour(2), m_pxBrain(pxBrain), m_iNumBehaviours(0), m_puBehaviourTypes(0), m_uCurrentBehaviourID(0)
{
}

Axon_Behaviour_Manager_OneOf::~Axon_Behaviour_Manager_OneOf()
{
    delete[] m_puBehaviourTypes;
}

bool Axon_Behaviour_Manager_OneOf::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage->m_usMsgID == ASURA_MSG_AXON_CREATE_GOAL) {
        const Axon_Msg_Create_Manager_Behaviour *pxData = (const Axon_Msg_Create_Manager_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            m_iNumBehaviours = pxData->m_iNumBehaviours;
            if (!m_iNumBehaviours)
                return false;
            m_puBehaviourTypes = new unsigned int[m_iNumBehaviours];
            if (!m_puBehaviourTypes)
                return false;
            memcpy(m_puBehaviourTypes, pxData->m_puBehaviourTypes, m_iNumBehaviours * sizeof(unsigned int));
            return true;
        }
    }
    return false;
}

bool Axon_Behaviour_Manager_OneOf::Activate()
{
    int iBestIndex = 0;
    float fHighestScore = 0.0f;
    for (int i = 0; i < m_iNumBehaviours; i++) {
        float fScore = m_pxBrain->EvaluateBehaviour(m_puBehaviourTypes[i]);
        if (fScore > fHighestScore) {
            fHighestScore = fScore;
            iBestIndex = i;
        }
    }
    Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(m_puBehaviourTypes[iBestIndex], 0);
    if (!pxBehaviour)
        return false;
    LinkChild(pxBehaviour);
    return true;
}

void Axon_Behaviour_Manager_OneOf::Deactivate()
{
    Axon_Behaviour *pxChild = m_pxChild;
    while (pxChild) {
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = m_pxChild;
    }
}

void Axon_Behaviour_Manager_OneOf::Update(const float fTimeslice)
{
    if (m_bIsInError)
        return;
    int iBestIndex = 0;
    float fHighestScore = 0.0f;
    for (int i = 0; i < m_iNumBehaviours; i++) {
        float fScore = m_pxBrain->EvaluateBehaviour(m_puBehaviourTypes[i]);
        if (fScore > fHighestScore) {
            fHighestScore = fScore;
            iBestIndex = i;
        }
    }
    if (m_uCurrentBehaviourID != m_puBehaviourTypes[iBestIndex]) {
        Axon_Behaviour *pxBehaviour = m_pxChild;
        UnlinkChild(pxBehaviour);
        pxBehaviour->DoDeactivate();
        m_pxBrain->DestroyBehaviour(pxBehaviour);
        pxBehaviour = m_pxBrain->CreateBehaviour(m_puBehaviourTypes[iBestIndex], 0);
        if (!pxBehaviour) {
            m_bIsInError = true;
            return;
        }
        pxBehaviour->DoActivate();
        LinkChild(pxBehaviour);
        m_uCurrentBehaviourID = pxBehaviour->m_uID;
    }
}

Axon_Behaviour_Manager_Random::Axon_Behaviour_Manager_Random(Axon_Brain *pxBrain)
    : Axon_Behaviour(3), m_pxBrain(pxBrain), m_iNumBehaviours(0), m_puBehaviourTypes(0), m_iNumLoops(0),
      m_bOnceOnlyExecution(false), m_iLoopIndex(0), m_iBehaviourIndex(0)
{
}

Axon_Behaviour_Manager_Random::~Axon_Behaviour_Manager_Random()
{
    delete[] m_puBehaviourTypes;
}

bool Axon_Behaviour_Manager_Random::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage->m_usMsgID == ASURA_MSG_AXON_CREATE_GOAL) {
        const Axon_Msg_Create_Manager_Behaviour *pxData = (const Axon_Msg_Create_Manager_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            m_iNumBehaviours = pxData->m_iNumBehaviours;
            if (!m_iNumBehaviours)
                return false;
            m_puBehaviourTypes = new unsigned int[m_iNumBehaviours];
            if (!m_puBehaviourTypes)
                return false;
            memcpy(m_puBehaviourTypes, pxData->m_puBehaviourTypes, m_iNumBehaviours * sizeof(unsigned int));
            m_iNumLoops = pxData->m_iNumLoops;
            m_bOnceOnlyExecution = pxData->m_bOnceOnlyExecution;
            if (m_bOnceOnlyExecution) {
                for (int i = 0; i < m_iNumBehaviours; i++) {
                    int iSwap = Asura_Random::GetInt(i + 1, m_iNumBehaviours - 1);
                    int iTemp = m_puBehaviourTypes[i];
                    m_puBehaviourTypes[i] = m_puBehaviourTypes[iSwap];
                    m_puBehaviourTypes[iSwap] = iTemp;
                }
            }
            return true;
        }
    }
    return false;
}

bool Axon_Behaviour_Manager_Random::Activate()
{
    m_iLoopIndex = 0;
    m_iBehaviourIndex = 0;
    int iBehaviourID;
    if (m_bOnceOnlyExecution)
        iBehaviourID = m_puBehaviourTypes[0];
    else
        iBehaviourID = m_puBehaviourTypes[Asura_Random::GetInt(0, m_iNumBehaviours - 1)];
    Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(iBehaviourID, 0);
    if (!pxBehaviour)
        return false;
    LinkChild(pxBehaviour);
    return true;
}

void Axon_Behaviour_Manager_Random::Deactivate()
{
    Axon_Behaviour *pxChildBehaviour = m_pxChild;
    if (pxChildBehaviour) {
        UnlinkChild(pxChildBehaviour);
        m_pxBrain->DestroyBehaviour(pxChildBehaviour);
    }
    m_iLoopIndex = 0;
    m_iBehaviourIndex = 0;
}

void Axon_Behaviour_Manager_Random::Update(const float fTimeslice)
{
    if (m_pxChild && m_pxChild->m_bIsFinished) {
        Axon_Behaviour *pxChildBehaviour = m_pxChild;
        UnlinkChild(pxChildBehaviour);
        pxChildBehaviour->DoDeactivate();
        m_pxBrain->DestroyBehaviour(pxChildBehaviour);
        int iBehaviourID;
        if (m_bOnceOnlyExecution) {
            if (++m_iBehaviourIndex == m_iNumBehaviours) {
                if (!m_iNumLoops || ++m_iLoopIndex < m_iNumLoops) {
                    m_iBehaviourIndex = 0;
                    for (int i = 0; i < m_iNumBehaviours; i++) {
                        int iSwap = Asura_Random::GetInt(i + 1, m_iNumBehaviours - 1);
                        int iTemp = m_puBehaviourTypes[i];
                        m_puBehaviourTypes[i] = m_puBehaviourTypes[iSwap];
                        m_puBehaviourTypes[iSwap] = iTemp;
                    }
                } else {
                    return;
                }
            }
            iBehaviourID = m_puBehaviourTypes[m_iBehaviourIndex];
        } else {
            iBehaviourID = m_puBehaviourTypes[Asura_Random::GetInt(0, m_iNumBehaviours - 1)];
        }
        Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(iBehaviourID, 0);
        if (!pxBehaviour) {
            m_bIsInError = true;
            return;
        }
        pxBehaviour->DoActivate();
        LinkChild(pxBehaviour);
    }
}

Axon_Behaviour_Manager_Concurrent::Axon_Behaviour_Manager_Concurrent(Axon_Brain *pxBrain)
    : Axon_Behaviour(4), m_pxBrain(pxBrain), m_iNumBehaviours(0), m_puBehaviourTypes(0)
{
}

Axon_Behaviour_Manager_Concurrent::~Axon_Behaviour_Manager_Concurrent()
{
    delete[] m_puBehaviourTypes;
}

bool Axon_Behaviour_Manager_Concurrent::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage->m_usMsgID == ASURA_MSG_AXON_CREATE_GOAL) {
        const Axon_Msg_Create_Manager_Behaviour *pxData = (const Axon_Msg_Create_Manager_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            m_iNumBehaviours = pxData->m_iNumBehaviours;
            if (!m_iNumBehaviours)
                return false;
            m_puBehaviourTypes = new unsigned int[m_iNumBehaviours];
            if (!m_puBehaviourTypes)
                return false;
            memcpy(m_puBehaviourTypes, pxData->m_puBehaviourTypes, m_iNumBehaviours * sizeof(unsigned int));
            return true;
        }
    }
    return false;
}

bool Axon_Behaviour_Manager_Concurrent::Activate()
{
    for (int i = 0; i < m_iNumBehaviours; i++) {
        Axon_Behaviour *pxBehaviour = m_pxBrain->CreateBehaviour(m_puBehaviourTypes[i], 0);
        if (!pxBehaviour)
            return false;
        LinkChild(pxBehaviour);
    }
    return true;
}

void Axon_Behaviour_Manager_Concurrent::Deactivate()
{
    Axon_Behaviour *pxChild = m_pxChild;
    while (pxChild) {
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = m_pxChild;
    }
}

void Axon_Behaviour_Manager_Concurrent::Update(const float fTimeslice)
{
    for (Axon_Behaviour *pxChild = m_pxChild; pxChild; pxChild = pxChild->m_pxSibling) {
        if (pxChild->m_bIsFinished) {
            m_bIsFinished = true;
            return;
        }
    }
}
