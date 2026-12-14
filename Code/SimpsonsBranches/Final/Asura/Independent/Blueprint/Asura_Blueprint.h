#ifndef ASURA_BLUEPRINT_H
#define ASURA_BLUEPRINT_H

// Blueprints: named sets of parameter values from the level's blueprint chunk. A blueprint can inherit its parent
// blueprint's parameters.
class Asura_Chunk_Stream;
class Asura_ResizingMempool;
class Asura_Parameter;
class Asura_Value;

// How a blueprint's own parameter value combines with the value from its parent blueprint.
enum Asura_Blueprint_Override_Type {
    ABOT_NONE,
    ABOT_SCALE,
    ABOT_OFFSET,
    ABOT_FIXED,
    ABOT_END_OVERRIDE_TYPES
};

// Hash parameter value + display name.
class Asura_Blueprint_HashString {
public:
    unsigned int m_uHash;                       // 0x00
    char *m_pszName;                            // 0x04
};

// Typed parameter value (int, float, bool, hash or string) and the next value in its list.
class Asura_Value {
public:
    enum VALUE_TYPE {
        VT_INT = 0,
        VT_FLOAT = 1,
        VT_BOOL = 2,
        VT_HASH = 3,
        VT_STRING = 4,
        VT_END_VALUE_TYPES = 5
    };
    union Value {
        int m_iValue;
        float m_fValue;
        bool m_bValue;
        unsigned int m_uValue;
        Asura_Blueprint_HashString *m_pxValue;
    };

    Asura_Value()
    {
        m_eValueType = VT_INT;
        m_pxNext = 0;
        m_xValue.m_iValue = 0;
    }
    // Copies the type and value; the list link is kept.
    Asura_Value &operator=(const Asura_Value &xValue)
    {
        m_xValue = xValue.m_xValue;
        m_eValueType = xValue.m_eValueType;
        return *this;
    }
    void SetValue(const int iValue)
    {
        m_eValueType = VT_INT;
        m_xValue.m_iValue = iValue;
    }
    void SetValue(const float fValue)
    {
        m_eValueType = VT_FLOAT;
        m_xValue.m_fValue = fValue;
    }
    void SetValue(const bool bValue)
    {
        m_eValueType = VT_BOOL;
        m_xValue.m_bValue = bValue;
    }
    void SetHashValue(const unsigned int uValue)
    {
        m_eValueType = VT_HASH;
        m_xValue.m_uValue = uValue;
    }
    // Copies another value into this one and unlinks it from any list.
    void SetValue(const Asura_Value &xValue)
    {
        if (this != &xValue) {
            m_eValueType = xValue.m_eValueType;
            m_xValue = xValue.m_xValue;
            m_pxNext = 0;
        }
    }
    VALUE_TYPE GetValueType() const { return m_eValueType; }
    int GetIntValue() const { return m_xValue.m_iValue; }
    float GetFloatValue() const { return m_xValue.m_fValue; }
    bool GetBoolValue() const { return m_xValue.m_bValue; }
    unsigned int GetHashIDValue() const { return m_xValue.m_uValue; }
    Asura_Value *GetNext() const { return m_pxNext; }
    void SetNext(Asura_Value *pxNext) { m_pxNext = pxNext; }
    // Scales, offsets or replaces this value by a parent's override value.
    void ApplyOverride(const Asura_Blueprint_Override_Type eOverrideType, const Asura_Value &xValue);

private:
    VALUE_TYPE m_eValueType;                    // 0x00
    Value m_xValue;                             // 0x04
    Asura_Value *m_pxNext;                      // 0x08
};
typedef char AsuraValueSize[sizeof(Asura_Value) == 12 ? 1 : -1];

// Named blueprint parameter. Override type plus a value list allocated from a shared pool.
class Asura_Parameter {
public:
    Asura_Parameter()
    {
        m_uHashID = 0;
        m_eOverrideType = ABOT_NONE;
        m_uTemplate = 0;
        m_uArraySize = 1;
        m_pxValue = 0;
        SetArraySize(1);
    }
    ~Asura_Parameter() { DeallocateValueArray(); }

    void SetHashID(const unsigned int uHashID) { m_uHashID = uHashID; }
    void SetOverrideType(const Asura_Blueprint_Override_Type eOverrideType) { m_eOverrideType = eOverrideType; }
    // Frees the old values and allocates a list of uArraySize cleared ones.
    void SetArraySize(unsigned int uArraySize);
    unsigned int GetHashID() const { return m_uHashID; }
    Asura_Blueprint_Override_Type GetOverrideType() const { return m_eOverrideType; }
    unsigned int GetArraySize() const { return m_uArraySize; }
    Asura_Value &GetValue(unsigned int uIndex)
    {
        Asura_Value *pxValue = m_pxValue;
        while (uIndex) {
            pxValue = pxValue->GetNext();
            --uIndex;
        }
        return *pxValue;
    }

private:
    // Returns every value to the pool and empties the list.
    void DeallocateValueArray();

    unsigned int m_uHashID;                     // 0x00
    Asura_Blueprint_Override_Type m_eOverrideType;   // 0x04
    unsigned int m_uTemplate;                   // 0x08
    unsigned int m_uArraySize;                  // 0x0C
    Asura_Value *m_pxValue;                     // 0x10 the first value of the list

    // The values of every parameter.
    static Asura_ResizingMempool s_xValuePool;
};
typedef char AsuraParameterSize[sizeof(Asura_Parameter) == 20 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: A blueprint: hash, parent blueprint (linked by EstablishLinkage), parameters.
//-----------------------------------------------------------------------------
class Asura_Blueprint {
public:
    Asura_Blueprint();
    ~Asura_Blueprint();
    // Finds a parameter's value here or in the parents, applying this blueprint's override to the parent's value.
    bool GetParameterValue(const unsigned int uParameterHashID, Asura_Value &xValue) const;
    unsigned int GetParentHashID() const { return m_uParentHashID; }
    void EstablishLinkage(const unsigned int uTypeHashID);
    void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
private:
    Asura_Parameter *FindParameter(const unsigned int uParameterHashID) const
    {
        for (int i = 0; i < m_iNumParameters; i++)
            if (m_pxParameters[i].GetHashID() == uParameterHashID)
                return &m_pxParameters[i];
        return 0;
    }
    void ReadParameterFromStream(const int iChunkVersion, Asura_Chunk_Stream &xStream, Asura_Parameter &xParameter);

public:
    unsigned int m_uHashID;                     // 0x00
private:
    unsigned int m_uParentHashID;               // 0x04
    Asura_Blueprint *m_pxParent;                // 0x08
    Asura_Parameter *m_pxParameters;            // 0x0C
    int m_iNumParameters;                       // 0x10
};
typedef char AsuraBlueprintSize[sizeof(Asura_Blueprint) == 20 ? 1 : -1];

#endif
