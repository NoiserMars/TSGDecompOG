// GUI text box widget. Editable string shown in one of its text elements (stars for a password field). Starts the
// platform text input when activated, scrolls long text with two buttons, mirrors the string into its console variable.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_TextBox.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_GUIMenu_Input.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_Font_System.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_Maths.h"
#include "MSL_wstring.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Widget_TextBox::Asura_GUIMenu_Widget_TextBox()
    : m_fOffsetYLimit(0.0f), m_pxActiveTextElement(0), m_uActiveTextFlagBackup(0), m_wszTextEntryString(0),
      m_uTextEntryMaxChars(0), m_bIsPasswordField(false), m_bAllowBlankString(false)
{
    m_uType = ASURA_GUIMENU_TYPEID_WIDGET_TEXTBOX;
}

Asura_GUIMenu_Widget_TextBox::~Asura_GUIMenu_Widget_TextBox()
{
    delete[] m_wszTextEntryString;
}

inline void Asura_GUIMenu_Widget_TextBox::SetTextEntryMaxChars(unsigned int uMaxChars)
{
    if (m_wszTextEntryString)
    {
        delete[] m_wszTextEntryString;
    }
    m_wszTextEntryString = new wchar_t[uMaxChars + 2];
    m_wszTextEntryString[0] = 0;
    m_uTextEntryMaxChars = uMaxChars;
}

void Asura_GUIMenu_Widget_TextBox::Render(unsigned int uState)
{
    if (m_uTextEntryMaxChars && m_wszTextEntryString && m_pxActiveTextElement)
    {
        if (m_bIsPasswordField)
        {
            if (Asura_GUIMenu_System::s_uTextInputID == m_uHashID)
            {
                wchar_t awcBuffer[64];
                static const unsigned int uMaxLen = 63;
                unsigned int uLen = Asura_Maths::ClampToRange((unsigned int)wcslen(m_wszTextEntryString), 0u, uMaxLen);
                for (unsigned int u = 0; u < uLen; u++)
                {
                    awcBuffer[u] = L'*';
                }
                awcBuffer[uLen] = 0;
                m_pxActiveTextElement->SetText(awcBuffer);
            }
            else if (m_wszTextEntryString[0])
            {
                m_pxActiveTextElement->SetText(L"********");
            }
            else
            {
                m_pxActiveTextElement->SetText(L"");
            }
        }
        else if (m_wszTextEntryString[0] || m_bAllowBlankString)
        {
            m_pxActiveTextElement->SetText(GetTextEntryString());
        }
        else
        {
            m_pxActiveTextElement->SetTextID(m_pxActiveTextElement->GetTextID());
        }
    }

    Asura_GUIMenu_Widget_Base::Render(uState);
}

void Asura_GUIMenu_Widget_TextBox::Update(float fElapsedTime)
{
    Asura_GUIMenu_Widget_Base::Update(fElapsedTime);
    BuildDisplayParams();
}

void Asura_GUIMenu_Widget_TextBox::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Widget_Base::Copy(pxSource);
    const Asura_GUIMenu_Widget_TextBox *pxSourceTextBox = static_cast<const Asura_GUIMenu_Widget_TextBox *>(pxSource);

    SetTextEntryMaxChars(pxSourceTextBox->m_uTextEntryMaxChars);

    m_bIsPasswordField = pxSourceTextBox->m_uTextEntryMaxChars && pxSourceTextBox->m_bIsPasswordField;

    m_xConsoleVar.Copy(&pxSourceTextBox->m_xConsoleVar);
}

bool Asura_GUIMenu_Widget_TextBox::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (m_uTextEntryMaxChars)
    {
        unsigned int uBufferSize = m_xConsoleVar.GetStringBufferSize();
        if (uBufferSize > 1)
        {
            SetTextEntryMaxChars(uBufferSize - 1);
        }
        m_xConsoleVar.GetStringValue(m_wszTextEntryString, m_uTextEntryMaxChars);
    }

    Asura_GUIMenu_Widget_Base::OnInit(pxMessage);
    return true;
}

bool Asura_GUIMenu_Widget_TextBox::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (m_uTextEntryMaxChars && !m_bAllowBlankString && m_wszTextEntryString[0] == 0 && m_pxActiveTextElement)
    {
        m_xConsoleVar.SetStringValue(m_pxActiveTextElement->GetTextUsingTextID());
    }
    return true;
}

bool Asura_GUIMenu_Widget_TextBox::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_TextBox::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_TextBox::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_TextBox::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_ON;
    return true;
}

bool Asura_GUIMenu_Widget_TextBox::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF;
    return true;
}

bool Asura_GUIMenu_Widget_TextBox::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_State eNewState;
    if (pxMessage->uData) {
        if (m_bCursorOver)
            eNewState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        else
            eNewState = ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
    } else {
        eNewState = ASURA_GUIMENU_WIDGET_STATE_DISABLED;
    }
    m_uCurrentState = eNewState;
    return true;
}

void Asura_GUIMenu_Widget_TextBox::TextInputEnded()
{
    m_xConsoleVar.SetStringValue(m_wszTextEntryString);
}

unsigned int Asura_GUIMenu_Widget_TextBox::ProcessInputActivity(const Asura_GUIMenu_Input &xInput)
{
    unsigned int uButtonsTrapped = 0;
    unsigned int uButtons = xInput.m_uButtonPresses;

    if (m_pxActiveTextElement)
    {
        if ((uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT_HELD)) && !(uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)))
        {
            if (m_uCurrentState != ASURA_GUIMENU_WIDGET_STATE_DISABLED)
            {
                float fOffsetY = m_pxActiveTextElement->m_fOffsetY;
                if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_UP_HELD))
                {
                    uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_UP_HELD);
                    fOffsetY += 1.0f;
                    if (fOffsetY > 0.0f)
                    {
                        fOffsetY = 0.0f;
                    }
                }
                else if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_DOWN_HELD))
                {
                    uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_DOWN_HELD);
                    fOffsetY -= 1.0f;
                    if (fOffsetY <= m_fOffsetYLimit)
                    {
                        fOffsetY = m_fOffsetYLimit;
                    }
                }
                m_pxActiveTextElement->m_fOffsetY = fOffsetY;
            }
        }
        else
        {
            bool bActivate = false;
            if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT))
            {
                uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT);
                bActivate = true;
            }
            else if (xInput.m_bUseCursor && (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK)) && ContainsPos(xInput.m_xCursorPos))
            {
                uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK);
                bActivate = true;
            }

            if (bActivate)
            {
                Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_ACCEPT);
                if (m_uTextEntryMaxChars)
                {
                    Asura_GUIMenu_System::StartTextInput(m_uHashID, m_wszTextEntryString, m_uTextEntryMaxChars,
                                                         m_pxActiveTextElement->GetTextUsingTextID());
                }
            }

            uButtonsTrapped |= ProcessNavigationInput(uButtons);
        }
    }

    return uButtonsTrapped;
}

bool Asura_GUIMenu_Widget_TextBox::SetActiveText(unsigned int uHashTextElement)
{
    unsigned int i, uContainerCount;
    bool bRet = false;
    Asura_GUIMenu_Root *pxItem;

    uContainerCount = GetContainerCount();

    for (i = 0; i < uContainerCount; i++)
    {
        pxItem = GetContainerItem(i);
        if (uHashTextElement == pxItem->m_uHashID)
        {
            if (m_pxActiveTextElement)
            {
                m_pxActiveTextElement->ChangeFlag(m_uActiveTextFlagBackup, false);
            }
            m_pxActiveTextElement = static_cast<Asura_GUIMenu_Element_Text *>(pxItem);
            m_uActiveTextFlagBackup = m_pxActiveTextElement->GetFlags();
            m_pxActiveTextElement->ChangeFlag(0x443f, true);
            BuildDisplayParams();
            bRet = true;
            break;
        }
    }

    return bRet;
}

void Asura_GUIMenu_Widget_TextBox::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                       unsigned int uChunkVersion)
{
    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParent, 0xffffffff);
    ReadAllChildObjects(xStream, this);

    unsigned int uHashActiveText;
    xStream >> uHashActiveText;

    if (uChunkVersion >= 1)
    {
        unsigned int uMaxTextEntryChars;
        xStream >> uMaxTextEntryChars;
        SetTextEntryMaxChars(uMaxTextEntryChars);
    }
    if (uChunkVersion >= 3)
    {
        xStream >> m_bIsPasswordField;
    }
    if (uChunkVersion >= 4)
    {
        xStream >> m_bAllowBlankString;
    }
    if (uChunkVersion >= 2)
    {
        m_xConsoleVar.ReadFromChunkStream(xStream);
    }

    SetActiveText(uHashActiveText);
}

void Asura_GUIMenu_Widget_TextBox::SetupDefaultElements()
{
}

// Displayed text: the localised string if the element has a text ID, else its own text.
static inline wchar_t *ChooseText(unsigned int uPageHash, unsigned int uHashTextID, Asura_GUIMenu_Element_Text *pxText)
{
    return uHashTextID ? Asura_HashedLocalisedText::GetString(uPageHash, uHashTextID) : pxText->GetText();
}

void Asura_GUIMenu_Widget_TextBox::BuildDisplayParams()
{
    wchar_t *wszText;

    if (m_pxActiveTextElement && m_fOffsetYLimit >= 0.0f)
    {
        Asura_Bounding_Rectangle xTextBBox;
        Asura_Vector_3 xPos = m_pxActiveTextElement->GetLocalPos();
        Asura_GUIMenu_Dims xDims = m_pxActiveTextElement->GetDims();
        xTextBBox.MinX = xPos.x;
        xTextBBox.MinY = xPos.y;
        xTextBBox.MaxX = xPos.x + xDims.width;
        xTextBBox.MaxY = xPos.y + xDims.height;

        unsigned int uHashTextID = m_pxActiveTextElement->GetTextID();
        wszText = ChooseText(m_pxActiveTextElement->m_uTextPageHash, uHashTextID, m_pxActiveTextElement);

        if (wszText)
        {
            int iFontID = m_pxActiveTextElement->GetFontID();
            if (iFontID != -1)
            {
                Asura_Font_System::SetFont(iFontID);
                m_fOffsetYLimit = -Asura_Font_System::GetHeightOfText(wszText, &xTextBBox, 1.0f, 1.0f, 384);
                if (m_fOffsetYLimit != 0.0f)
                {
                    m_fOffsetYLimit += xTextBBox.MaxY - xTextBBox.MinY;
                }
            }
        }
    }
}
