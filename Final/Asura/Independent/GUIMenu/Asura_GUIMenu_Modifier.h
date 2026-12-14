#ifndef ASURA_GUIMENU_MODIFIER_H
#define ASURA_GUIMENU_MODIFIER_H

// Typed value that changes a property of a menu object in given states.
#include "Asura_RGBA.h"
#include "Asura_Vector_3.h"

class Asura_Chunk_Stream;
class Asura_GUIMenu_UV_Set;

// Modifier: states it applies in, what it modifies, and its value in allocated storage (unsigned / signed int,
// float, colour, vector, wide or narrow string, UV set or texture index).
class Asura_GUIMenu_Modifier {
public:
    enum MODIFIER_TYPE {
        DATA_TYPE_NONE,
        DATA_TYPE_UINT,
        DATA_TYPE_INT,
        DATA_TYPE_FLOAT,
        DATA_TYPE_RGBA,
        DATA_TYPE_VECTOR_3,
        DATA_TYPE_UNICODE_STRING,
        DATA_TYPE_CHAR_STRING,
        DATA_TYPE_UV_SET,
        DATA_TYPE_TEXTUREINDEX
    };

    Asura_GUIMenu_Modifier();
    ~Asura_GUIMenu_Modifier();
    Asura_GUIMenu_Modifier &operator=(const Asura_GUIMenu_Modifier &xOther);
    unsigned int GetUIntData() const;
    int GetIntData() const;
    float GetFloatData() const;
    Asura_RGBA GetColourData() const;
    Asura_Vector_3 GetVector3Data() const;
    wchar_t *GetUnicodeCharStringData() const;
    char *GetCharStringData() const;
    Asura_GUIMenu_UV_Set *GetUVSetData() const;
    int GetTextureIndexData() const;
    bool ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    void Copy(const Asura_GUIMenu_Modifier *pxOriginalModifier);
private:
    void ReleaseExistingData();
    void AllocateDataSpace(MODIFIER_TYPE eNewDataType, unsigned int uStringAllocationSize);
public:
    // Typed setters, defined inline in Asura_GUIMenu_Modifier.cpp.
    void SetData(unsigned int uData);
    void SetData(int iData);
    void SetData(float fData);
    void SetData(const Asura_RGBA &xColourData);
    void SetData(const Asura_Vector_3 &xData);
    void SetData(const wchar_t *pwszData);
    void SetData(const char *pcszString);
    void SetData(const Asura_GUIMenu_UV_Set &xUVSet);
    void SetTextureIndexData(int iData);

    unsigned int m_uModifyState; // 0x00
    unsigned int m_uModifyType;  // 0x04
private:
    MODIFIER_TYPE m_eDataType; // 0x08
    union {                    // 0x0C
        unsigned int *m_puData;
        int *m_piData;
        float *m_pfData;
        Asura_RGBA *m_pxColourData;
        Asura_Vector_3 *m_pxVector3Data;
        wchar_t *m_pwszUnicodeCharStringData;
        char *m_pcCharStringData;
        Asura_GUIMenu_UV_Set *m_pxUVSetData;
        void *m_pReserved;
    };
};

#endif
