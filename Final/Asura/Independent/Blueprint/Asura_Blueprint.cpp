// Blueprints: reading a blueprint and its parameters from the level's blueprint chunk (chunk versions 2 to 4),
// parameter value lists and their shared pool, parameter lookup through the parent blueprints.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_mempool.h"
#include "Asura_Blueprint.h"
#include "Asura_Blueprint_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_String.h"
#include "Asura_RoundToInt.h"
#include "MSL_new.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Pool all parameter values come from; 32 values per pool node.
Asura_ResizingMempool Asura_Parameter::s_xValuePool(32, sizeof(Asura_Value));

// NOTE: a header inline of Asura_Parameter, defined here where the pool's class is known.
inline void Asura_Parameter::DeallocateValueArray()
{
    Asura_Value *pxValue = m_pxValue;
    while (pxValue) {
        Asura_Value *pxDelete = pxValue;
        pxValue = pxValue->GetNext();
        s_xValuePool.Deallocate(pxDelete);
    }
    m_uArraySize = 0;
    m_pxValue = 0;
}

// NOTE: original is compiled with automatic inlining off here, so callers call it.
#pragma auto_inline off
void Asura_Parameter::SetArraySize(unsigned int uArraySize)
{
    DeallocateValueArray();
    m_uArraySize = uArraySize;
    Asura_Value *pxLast = 0;
    for (unsigned int i = 0; i < uArraySize; i++) {
        void *pvMemory = s_xValuePool.Allocate();
        if (pvMemory) {
            Asura_Value *pxValue = new (pvMemory) Asura_Value;
            if (!pxLast)
                m_pxValue = pxValue;
            else
                pxLast->SetNext(pxValue);
            pxLast = pxValue;
        }
    }
}
#pragma auto_inline reset

void Asura_Value::ApplyOverride(const Asura_Blueprint_Override_Type eOverrideType, const Asura_Value &xValue)
{
    switch (eOverrideType) {
    case ABOT_SCALE:
        switch (xValue.m_eValueType) {
        case VT_INT: {
            int iValue = xValue.GetIntValue();
            switch (m_eValueType) {
            case VT_INT:
                SetValue(iValue * GetIntValue());
                break;
            case VT_FLOAT:
                SetValue((float)iValue * GetFloatValue());
                break;
            }
            break;
        }
        case VT_FLOAT: {
            float fValue = xValue.GetFloatValue();
            switch (m_eValueType) {
            case VT_INT:
                SetValue(RoundToInt(fValue * (float)GetIntValue()));
                break;
            case VT_FLOAT:
                SetValue(fValue * GetFloatValue());
                break;
            }
            break;
        }
        }
        break;
    case ABOT_OFFSET:
        switch (xValue.m_eValueType) {
        case VT_INT: {
            int iValue = xValue.GetIntValue();
            switch (m_eValueType) {
            case VT_INT:
                SetValue(iValue + GetIntValue());
                break;
            case VT_FLOAT:
                SetValue((float)iValue + GetFloatValue());
                break;
            }
            break;
        }
        case VT_FLOAT: {
            float fValue = xValue.GetFloatValue();
            switch (m_eValueType) {
            case VT_INT:
                SetValue(RoundToInt(fValue + (float)GetIntValue()));
                break;
            case VT_FLOAT:
                SetValue(fValue + GetFloatValue());
                break;
            }
            break;
        }
        }
        break;
    case ABOT_FIXED:
        switch (xValue.m_eValueType) {
        case VT_INT:
            switch (m_eValueType) {
            case VT_INT:
                SetValue(xValue.GetIntValue());
                break;
            case VT_FLOAT:
                SetValue((float)xValue.GetIntValue());
                break;
            }
            break;
        case VT_FLOAT:
            switch (m_eValueType) {
            case VT_INT:
                SetValue(RoundToInt(xValue.GetFloatValue()));
                break;
            case VT_FLOAT:
                SetValue(xValue.GetFloatValue());
                break;
            }
            break;
        case VT_BOOL:
            if (m_eValueType == VT_BOOL)
                SetValue(xValue.m_xValue.m_bValue);
            break;
        case VT_HASH:
            if (m_eValueType == VT_HASH)
                SetHashValue(xValue.m_xValue.m_uValue);
            break;
        }
        break;
    }
}

Asura_Blueprint::Asura_Blueprint()
{
    m_uHashID = 0;
    m_uParentHashID = 0;
    m_pxParent = 0;
    m_pxParameters = 0;
    m_iNumParameters = 0;
}

Asura_Blueprint::~Asura_Blueprint()
{
    delete[] m_pxParameters;
}

// NOTE: out of line (no automatic inlining) so it doesn't inline into its parent lookup.
#pragma auto_inline off
bool Asura_Blueprint::GetParameterValue(const unsigned int uParameterHashID, Asura_Value &xValue) const
{
    Asura_Parameter *pxParameter = FindParameter(uParameterHashID);
    if (pxParameter) {
        if (pxParameter->GetOverrideType() == ABOT_NONE) {
            xValue.SetValue(pxParameter->GetValue(0));
            return true;
        }
        if (m_pxParent && m_pxParent->GetParameterValue(uParameterHashID, xValue)) {
            xValue.ApplyOverride(pxParameter->GetOverrideType(), pxParameter->GetValue(0));
            return true;
        }
        return false;
    }
    if (m_pxParent)
        return m_pxParent->GetParameterValue(uParameterHashID, xValue);
    return false;
}
#pragma auto_inline reset

void Asura_Blueprint::EstablishLinkage(const unsigned int uTypeHashID)
{
    if (m_uParentHashID == 0) {
        m_pxParent = 0;
    } else {
        Asura_Blueprint_System::GetBlueprint(uTypeHashID, GetParentHashID(), m_pxParent);
    }
}

void Asura_Blueprint::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    xStream >> m_uHashID;
    xStream >> m_uParentHashID;
    {
        Asura_String xDummyString;
        xStream.ReadString(&xDummyString);
    }
    xStream >> m_iNumParameters;
    m_pxParameters = new Asura_Parameter[m_iNumParameters];
    if (m_pxParameters) {
        for (int i = 0; i < m_iNumParameters; i++)
            ReadParameterFromStream(iVersion, xStream, m_pxParameters[i]);
    }
}

void Asura_Blueprint::ReadParameterFromStream(const int iChunkVersion, Asura_Chunk_Stream &xStream,
                                              Asura_Parameter &xParameter)
{
    if (iChunkVersion == 4) {
        unsigned int uHashID;
        xStream >> uHashID;
        xParameter.SetHashID(uHashID);
        {
            Asura_String xDummyString;
            xStream.ReadString(&xDummyString);
        }
        int iOverrideType;
        xStream >> iOverrideType;
        xParameter.SetOverrideType((Asura_Blueprint_Override_Type)iOverrideType);
        unsigned int uTemplate;
        xStream >> uTemplate;
        unsigned int uArraySize;
        xStream >> uArraySize;
        xParameter.SetArraySize(uArraySize);
        for (unsigned int j = 0; j < xParameter.GetArraySize(); j++) {
            Asura_Value xValue;
            int iValueType;
            xStream >> iValueType;
            switch (iValueType) {
            default: {
                int iValue;
                xStream >> iValue;
                xValue.SetValue(iValue);
                break;
            }
            case Asura_Value::VT_FLOAT: {
                float fValue;
                xStream >> fValue;
                xValue.SetValue(fValue);
                break;
            }
            case Asura_Value::VT_BOOL: {
                bool bValue;
                xStream >> bValue;
                xValue.SetValue(bValue);
                break;
            }
            case Asura_Value::VT_HASH: {
                unsigned int uValue;
                xStream >> uValue;
                unsigned int uHashDisplayTextHash;
                xStream >> uHashDisplayTextHash;
                if (uHashDisplayTextHash) {
                    Asura_String xString;
                    xStream.ReadString(&xString);
                    xValue.SetHashValue(uValue);
                } else {
                    xValue.SetHashValue(uValue);
                }
                break;
            }
            }
            xParameter.GetValue(j) = xValue;
        }
    } else if (iChunkVersion == 3) {
        unsigned int uHashID;
        xStream >> uHashID;
        xParameter.SetHashID(uHashID);
        {
            Asura_String xDummyString;
            xStream.ReadString(&xDummyString);
        }
        int iOverrideType;
        xStream >> iOverrideType;
        xParameter.SetOverrideType((Asura_Blueprint_Override_Type)iOverrideType);
        unsigned int uTemplate;
        xStream >> uTemplate;
        unsigned int uArraySize;
        xStream >> uArraySize;
        xParameter.SetArraySize(uArraySize);
        for (unsigned int j = 0; j < xParameter.GetArraySize(); j++) {
            Asura_Value xValue;
            int iValueType;
            xStream >> iValueType;
            switch (iValueType) {
            default: {
                int iValue;
                xStream >> iValue;
                xValue.SetValue(iValue);
                break;
            }
            case Asura_Value::VT_FLOAT: {
                float fValue;
                xStream >> fValue;
                xValue.SetValue(fValue);
                break;
            }
            case Asura_Value::VT_BOOL: {
                bool bValue;
                xStream >> bValue;
                xValue.SetValue(bValue);
                break;
            }
            case Asura_Value::VT_HASH:
            case Asura_Value::VT_STRING: {
                unsigned int uValue;
                xStream >> uValue;
                Asura_String xString;
                if (uValue)
                    xStream.ReadString(&xString);
                xValue.SetHashValue(uValue);
                break;
            }
            }
            xParameter.GetValue(j) = xValue;
        }
    } else if (iChunkVersion == 2) {
        unsigned int uHashID;
        xStream >> uHashID;
        xParameter.SetHashID(uHashID);
        {
            Asura_String xDummyString;
            xStream.ReadString(&xDummyString);
        }
        int iOverrideType;
        xStream >> iOverrideType;
        xParameter.SetOverrideType((Asura_Blueprint_Override_Type)iOverrideType);
        unsigned int uTemplate;
        xStream >> uTemplate;
        xParameter.SetArraySize(1);
        for (unsigned int j = 0; j < xParameter.GetArraySize(); j++) {
            Asura_Value xValue;
            int iValueType;
            xStream >> iValueType;
            switch (iValueType) {
            default: {
                int iValue;
                xStream >> iValue;
                xValue.SetValue(iValue);
                break;
            }
            case Asura_Value::VT_FLOAT: {
                float fValue;
                xStream >> fValue;
                xValue.SetValue(fValue);
                break;
            }
            case Asura_Value::VT_BOOL: {
                bool bValue;
                xStream >> bValue;
                xValue.SetValue(bValue);
                break;
            }
            case Asura_Value::VT_HASH:
            case Asura_Value::VT_STRING: {
                unsigned int uValue;
                xStream >> uValue;
                Asura_String xString;
                if (uValue)
                    xStream.ReadString(&xString);
                xValue.SetHashValue(uValue);
                break;
            }
            }
            xParameter.GetValue(j) = xValue;
        }
    }
}
