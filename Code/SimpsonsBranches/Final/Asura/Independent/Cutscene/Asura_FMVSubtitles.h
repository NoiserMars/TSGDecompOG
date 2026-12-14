#ifndef ASURA_FMVSUBTITLES_H
#define ASURA_FMVSUBTITLES_H

// Subtitle pages shown over a full-screen movie, looked up by movie time.
class Asura_Bounding_Rectangle;

// Subtitle page: start, end, text ID.
class Asura_FMVSubtitle {
public:
    float m_fStartTime;     // 0x00
    float m_fEndTime;       // 0x04
    unsigned int m_uTextID; // 0x08
};

// Static FMV subtitle service. Font, font scale, text colour, screen rectangle and whether subtitles show all come
// from the platform and project hooks.
class Asura_FMVSubtitles {
public:
    static void Initialise();
    static void Shutdown();
    static void RenderSubtitleByTime(float fTime);
    // Subtitle text at a time (in the shared buffer), or 0. fAlpha gets the page's fade.
    static const wchar_t *GetSubtitleByTime(float fTime, float &fAlpha);
    static void RenderSubtitle(const wchar_t *pwszText, float fAlpha);
    static wchar_t s_wszBuffer[768];
private:
    static int PlatformProject_GetFontHandleForSubtitles();
    static float PlatformProject_GetFontScale();
    static void PlatformProject_GetBoundingRect(const wchar_t *&pwszText, Asura_Bounding_Rectangle &xRect,
                                                unsigned int &uFlags);
    static bool Project_ShouldDisplaySubtitles();
    static unsigned int Project_GetTextARGB();

public:
    static int s_iNumSubtitles;
    static Asura_FMVSubtitle *s_pxSubtitles;
};

#endif
