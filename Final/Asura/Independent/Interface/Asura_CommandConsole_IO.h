#ifndef ASURA_COMMANDCONSOLE_IO_H
#define ASURA_COMMANDCONSOLE_IO_H

// Command-console IO interface (draws the console, supplies input) and its default implementation.

// Key IDs passed to the input callback. Enumerators unknown.
enum ASURA_KEYID {
};

// Display and input interface for the command console.
class Asura_CommandConsole_IO {
public:
    virtual ~Asura_CommandConsole_IO() {}
    virtual void Reset() = 0;
    virtual void Update() = 0;
    virtual void Render() = 0;
    virtual bool CanBeHidden() const = 0;
    virtual void SetDown(bool bDown, bool bImmediate) = 0;
    virtual void SetPartiallyDown(unsigned int uLines, bool bImmediate) = 0;
    virtual bool CanSupplyInput() const = 0;
    virtual void GetInput(void (*pfnCallback)(ASURA_KEYID)) = 0;
    virtual bool CanArchiveOutput() const = 0;
    virtual void AddOutput(const wchar_t *pwszText) = 0;
    virtual void ClearOutput() = 0;
    virtual void Scroll(bool bUp, bool bPage) = 0;
    virtual void SetTextScale(float fScale) = 0;
    virtual float GetTextScale() const = 0;
    virtual void SetBorderX(float fBorderX) = 0;
    virtual float GetBorderX() const = 0;
    virtual void SetTexture(int iTextureIdx) = 0;
    virtual void SetBackgroundColour(unsigned int uColour) = 0;
    virtual void SetFont(const char *pcFontName) = 0;
    virtual bool SetFont(int iFontHandle) = 0;
    virtual wchar_t *GetLineSplitPoint(const wchar_t *pwszText) = 0;
    virtual float GetBottomY() const = 0;
};

// Default console display. Moves towards its destination height when going up / down, draws the output lines in a
// font over a background colour or texture, blinks the cursor. No input, keeps no output.
class Asura_CommandConsole_IO_Default : public Asura_CommandConsole_IO {
public:
    Asura_CommandConsole_IO_Default();
    virtual ~Asura_CommandConsole_IO_Default() {}
    virtual void Reset();
    virtual void Update();
    virtual void Render();
    virtual bool CanBeHidden() const { return true; }
    virtual void SetDown(bool bDown, bool bInstantTransition);
    virtual void SetPartiallyDown(unsigned int uNumLines, bool bInstantTransition);
    virtual bool CanSupplyInput() const { return false; }
    virtual void GetInput(void (*pfnCallback)(ASURA_KEYID)) {}
    virtual bool CanArchiveOutput() const { return false; }
    virtual void AddOutput(const wchar_t *pwszText) {}
    virtual void ClearOutput() {}
    virtual void Scroll(bool bDown, bool bToEnd);
    virtual void SetTextScale(float fScale) { m_fFontScale = fScale; }
    virtual void SetBorderX(float fBorderX) { m_fBorderX = fBorderX; }
    virtual float GetTextScale() const { return m_fFontScale; }
    virtual float GetBorderX() const { return m_fBorderX; }
    virtual void SetTexture(int iTextureIdx) { m_iTextureIdx = iTextureIdx; }
    virtual void SetBackgroundColour(unsigned int uColour) { m_uBackgroundColour = uColour; }
    virtual void SetFont(const char *szFontName);
    virtual bool SetFont(int iHandle);
    virtual wchar_t *GetLineSplitPoint(const wchar_t *wszLine);
    virtual float GetBottomY() const { return m_fPosY; }

private:
    bool m_bDown;                           // 0x04
    bool m_bDisplayInputBuffer;             // 0x05
    float m_fPosY;                          // 0x08
    float m_fDestY;                         // 0x0C
    unsigned int m_uFirstLineToDisplay;     // 0x10
    float m_fBorderX;                       // 0x14
    int m_iTextureIdx;                      // 0x18
    unsigned int m_uBackgroundColour;       // 0x1C
public:
    int m_iFontHandle;                      // 0x20
    char *m_szFontName;                     // 0x24
    float m_fFontScale;                     // 0x28
private:
    float m_fTimeUntilNextBlink;            // 0x2C
    float m_fDurationOfCurBlink;            // 0x30
};

typedef char AsuraCommandConsoleIODefaultSize[sizeof(Asura_CommandConsole_IO_Default) == 52 ? 1 : -1];

#endif
