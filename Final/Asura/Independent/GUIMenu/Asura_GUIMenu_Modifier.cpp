// GUI modifier: one typed value (a pointer of the union) that a GUI element applies in a given state. Texture names
// load into the texture table and get the image element's default texture flags.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Texture_Management.h"
#include "MSL_string.h"
#include "MSL_wstring.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Modifier::Asura_GUIMenu_Modifier()
    : m_uModifyState(2), m_uModifyType(0), m_eDataType(DATA_TYPE_NONE), m_pReserved(0)
{
}

Asura_GUIMenu_Modifier::~Asura_GUIMenu_Modifier()
{
    ReleaseExistingData();
}

Asura_GUIMenu_Modifier &Asura_GUIMenu_Modifier::operator=(const Asura_GUIMenu_Modifier &xOther)
{
    if (this == &xOther)
    {
        return *this;
    }
    Copy(&xOther);
    return *this;
}

inline void Asura_GUIMenu_Modifier::SetData(unsigned int uData)
{
    AllocateDataSpace(DATA_TYPE_UINT, 0);
    *m_puData = uData;
}

inline void Asura_GUIMenu_Modifier::SetData(int iData)
{
    AllocateDataSpace(DATA_TYPE_INT, 0);
    *m_piData = iData;
}

inline void Asura_GUIMenu_Modifier::SetData(float fData)
{
    AllocateDataSpace(DATA_TYPE_FLOAT, 0);
    *m_pfData = fData;
}

inline void Asura_GUIMenu_Modifier::SetData(const Asura_RGBA &xColourData)
{
    AllocateDataSpace(DATA_TYPE_RGBA, 0);
    *m_pxColourData = xColourData;
}

inline void Asura_GUIMenu_Modifier::SetData(const Asura_Vector_3 &xData)
{
    AllocateDataSpace(DATA_TYPE_VECTOR_3, 0);
    *m_pxVector3Data = xData;
}

inline void Asura_GUIMenu_Modifier::SetData(const wchar_t *pwszData)
{
    if (pwszData)
    {
        unsigned int uStrLen = wcslen(pwszData) + 1;
        AllocateDataSpace(DATA_TYPE_UNICODE_STRING, uStrLen);
        wcsncpy(m_pwszUnicodeCharStringData, pwszData, uStrLen);
    }
}

inline void Asura_GUIMenu_Modifier::SetData(const char *pcszString)
{
    if (pcszString)
    {
        unsigned int uStrLen = strlen(pcszString) + 1;
        AllocateDataSpace(DATA_TYPE_CHAR_STRING, uStrLen);
        strncpy(m_pcCharStringData, pcszString, uStrLen);
    }
}

inline void Asura_GUIMenu_Modifier::SetData(const Asura_GUIMenu_UV_Set &xUVSet)
{
    AllocateDataSpace(DATA_TYPE_UV_SET, 0);
    *m_pxUVSetData = xUVSet;
}

inline void Asura_GUIMenu_Modifier::SetTextureIndexData(int iData)
{
    AllocateDataSpace(DATA_TYPE_TEXTUREINDEX, 0);
    *m_piData = iData;
}

unsigned int Asura_GUIMenu_Modifier::GetUIntData() const
{
    return *m_puData;
}

int Asura_GUIMenu_Modifier::GetIntData() const
{
    return *m_piData;
}

float Asura_GUIMenu_Modifier::GetFloatData() const
{
    return *m_pfData;
}

Asura_RGBA Asura_GUIMenu_Modifier::GetColourData() const
{
    return *m_pxColourData;
}

Asura_Vector_3 Asura_GUIMenu_Modifier::GetVector3Data() const
{
    return *m_pxVector3Data;
}

wchar_t *Asura_GUIMenu_Modifier::GetUnicodeCharStringData() const
{
    return m_pwszUnicodeCharStringData;
}

char *Asura_GUIMenu_Modifier::GetCharStringData() const
{
    return m_pcCharStringData;
}

Asura_GUIMenu_UV_Set *Asura_GUIMenu_Modifier::GetUVSetData() const
{
    return m_pxUVSetData;
}

int Asura_GUIMenu_Modifier::GetTextureIndexData() const
{
    return *m_piData;
}

bool Asura_GUIMenu_Modifier::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uChunkVersion;
    xStream >> uChunkVersion;
    if (uChunkVersion != 0)
    {
        return false;
    }

    unsigned int uSpare, uCount;
    int iSpare;
    float fSpare;
    Asura_RGBA xColSpare;
    Asura_Vector_3 xVecSpare;
    Asura_GUIMenu_UV_Set xUVSet;

    xStream >> m_uModifyState;
    xStream >> m_uModifyType;
    xStream >> uSpare;
    m_eDataType = (MODIFIER_TYPE)uSpare;

    switch (m_eDataType)
    {
    case DATA_TYPE_UINT:
        xStream >> uSpare;
        SetData(uSpare);
        break;
    case DATA_TYPE_INT:
        xStream >> iSpare;
        SetData(iSpare);
        break;
    case DATA_TYPE_FLOAT:
        xStream >> fSpare;
        SetData(fSpare);
        break;
    case DATA_TYPE_RGBA:
        xStream >> xColSpare.m_fR;
        xStream >> xColSpare.m_fG;
        xStream >> xColSpare.m_fB;
        xStream >> xColSpare.m_fA;
        SetData(xColSpare);
        break;
    case DATA_TYPE_VECTOR_3:
        xStream >> xVecSpare.x;
        xStream >> xVecSpare.y;
        xStream >> xVecSpare.z;
        SetData(xVecSpare);
        break;
    case DATA_TYPE_UNICODE_STRING:
        {
            unsigned int uStrLen;
            xStream >> uStrLen;
            wchar_t *pwszSpare = new wchar_t[uStrLen + 1];
            for (uCount = 0; uCount < uStrLen; uCount++)
            {
                xStream >> pwszSpare[uCount];
                pwszSpare[uCount + 1] = 0;
            }
            SetData(pwszSpare);
            delete[] pwszSpare;
        }
        break;
    case DATA_TYPE_CHAR_STRING:
        {
            unsigned int uStrLen;
            xStream >> uStrLen;
            char *pcSpare = new char[uStrLen + 1];
            for (uCount = 0; uCount < uStrLen; uCount++)
            {
                xStream >> pcSpare[uCount];
                pcSpare[uCount + 1] = 0;
            }
            SetData(pcSpare);
            delete[] pcSpare;
        }
        break;
    case DATA_TYPE_UV_SET:
        xStream >> xUVSet.xUV0.u;
        xStream >> xUVSet.xUV0.v;
        xStream >> xUVSet.xUV1.u;
        xStream >> xUVSet.xUV1.v;
        SetData(xUVSet);
        break;
    case DATA_TYPE_TEXTUREINDEX:
        {
            char szTextureName[256];
            xStream.ReadString(szTextureName, 256);
            int iTextureIndex = -1;
            if (szTextureName[0])
            {
                iTextureIndex = Asura_Texture_Management::AddTextureWithResetGroup(
                    szTextureName, Asura_Texture_Management::s_uCurResetGroup, 0);
                if (iTextureIndex != -1)
                {
                    int iFlags = Asura_GUIMenu_Element_Image::s_iDefaultTextureFlags;
                    if (0 <= iTextureIndex && iTextureIndex < 350)
                    {
                        Asura_Texture_Management::TextureFlags[iTextureIndex] = iFlags;
                    }
                }
            }
            SetTextureIndexData(iTextureIndex);
        }
        break;
    }

    return true;
}

void Asura_GUIMenu_Modifier::Copy(const Asura_GUIMenu_Modifier *pxOriginalModifier)
{
    m_uModifyState = pxOriginalModifier->m_uModifyState;
    m_uModifyType = pxOriginalModifier->m_uModifyType;

    switch (pxOriginalModifier->m_eDataType)
    {
    case DATA_TYPE_UINT:
        SetData(pxOriginalModifier->GetUIntData());
        break;
    case DATA_TYPE_INT:
        SetData(pxOriginalModifier->GetIntData());
        break;
    case DATA_TYPE_FLOAT:
        SetData(pxOriginalModifier->GetFloatData());
        break;
    case DATA_TYPE_RGBA:
        SetData(pxOriginalModifier->GetColourData());
        break;
    case DATA_TYPE_VECTOR_3:
        SetData(pxOriginalModifier->GetVector3Data());
        break;
    case DATA_TYPE_UNICODE_STRING:
        SetData(pxOriginalModifier->GetUnicodeCharStringData());
        break;
    case DATA_TYPE_CHAR_STRING:
        SetData(pxOriginalModifier->GetCharStringData());
        break;
    case DATA_TYPE_UV_SET:
        SetData(*pxOriginalModifier->GetUVSetData());
        break;
    case DATA_TYPE_TEXTUREINDEX:
        SetTextureIndexData(pxOriginalModifier->GetTextureIndexData());
        break;
    }
}

void Asura_GUIMenu_Modifier::ReleaseExistingData()
{
    switch (m_eDataType)
    {
    case DATA_TYPE_UINT:
        if (m_puData)
        {
            delete m_puData;
            m_puData = 0;
        }
        break;
    case DATA_TYPE_INT:
    case DATA_TYPE_TEXTUREINDEX:
        if (m_piData)
        {
            delete m_piData;
            m_piData = 0;
        }
        break;
    case DATA_TYPE_FLOAT:
        if (m_pfData)
        {
            delete m_pfData;
            m_pfData = 0;
        }
        break;
    case DATA_TYPE_RGBA:
        if (m_pxColourData)
        {
            delete m_pxColourData;
            m_pxColourData = 0;
        }
        break;
    case DATA_TYPE_VECTOR_3:
        if (m_pxVector3Data)
        {
            delete m_pxVector3Data;
            m_pxVector3Data = 0;
        }
        break;
    case DATA_TYPE_UNICODE_STRING:
        if (m_pwszUnicodeCharStringData)
        {
            delete[] m_pwszUnicodeCharStringData;
            m_pwszUnicodeCharStringData = 0;
        }
        break;
    case DATA_TYPE_CHAR_STRING:
        if (m_pcCharStringData)
        {
            delete[] m_pcCharStringData;
            m_pcCharStringData = 0;
        }
        break;
    case DATA_TYPE_UV_SET:
        if (m_pxUVSetData)
        {
            delete m_pxUVSetData;
            m_pxUVSetData = 0;
        }
        break;
    default:
        m_pReserved = 0;
        break;
    }
}

void Asura_GUIMenu_Modifier::AllocateDataSpace(MODIFIER_TYPE eNewDataType, unsigned int uStringAllocationSize)
{
    ReleaseExistingData();

    switch (eNewDataType)
    {
    case DATA_TYPE_UINT:
        m_puData = new unsigned int;
        break;
    case DATA_TYPE_INT:
    case DATA_TYPE_TEXTUREINDEX:
        m_piData = new int;
        break;
    case DATA_TYPE_FLOAT:
        m_pfData = new float;
        break;
    case DATA_TYPE_RGBA:
        m_pxColourData = new Asura_RGBA;
        break;
    case DATA_TYPE_VECTOR_3:
        m_pxVector3Data = new Asura_Vector_3;
        break;
    case DATA_TYPE_UNICODE_STRING:
        m_pwszUnicodeCharStringData = new wchar_t[uStringAllocationSize];
        break;
    case DATA_TYPE_CHAR_STRING:
        m_pcCharStringData = new char[uStringAllocationSize];
        break;
    case DATA_TYPE_UV_SET:
        m_pxUVSetData = new Asura_GUIMenu_UV_Set;
        break;
    default:
        m_pReserved = 0;
        break;
    }

    m_eDataType = eNewDataType;
}
