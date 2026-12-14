#ifndef MSL_CTYPE_H
#define MSL_CTYPE_H

// MSL locale character classification. <ctype.h>'s inline tests read the current locale's tables; the wide tests
// are library calls.
// NOTE: declared here because the project builds with -nodefaults and cannot include the MSL header directly.
extern "C" {
struct _loc_ctype_cmpt {
    char CmptName[8];
    const unsigned short *ctype_map_ptr;
    const unsigned char *upper_map_ptr;
    const unsigned char *lower_map_ptr;
    const unsigned short *wctype_map_ptr;
    const wchar_t *wupper_map_ptr;
    const wchar_t *wlower_map_ptr;
    void *decode_mb;
    void *encode_wc;
};
struct __locale {
    struct __locale *next_locale;
    char locale_name[48];
    void *coll_cmpt_ptr;
    struct _loc_ctype_cmpt *ctype_cmpt_ptr;
    void *mon_cmpt_ptr;
    void *num_cmpt_ptr;
    void *time_cmpt_ptr;
};
extern struct __locale _current_locale;
int iswspace(wchar_t c) __attribute__((nothrow));
int iswdigit(wchar_t c) __attribute__((nothrow));
}

#define MSL_CTYPE_DIGIT 0x0008
#define MSL_CTYPE_LOWER 0x0020
#define MSL_CTYPE_SPACE 0x0100
#define MSL_CTYPE_UPPER 0x0200

inline int isdigit(int c)
{
    return ((c < 0) || (c >= 256)) ? 0 : (int)(_current_locale.ctype_cmpt_ptr->ctype_map_ptr[c] & MSL_CTYPE_DIGIT);
}
inline int isspace(int c)
{
    return ((c < 0) || (c >= 256)) ? 0 : (int)(_current_locale.ctype_cmpt_ptr->ctype_map_ptr[c] & MSL_CTYPE_SPACE);
}
inline int islower(int c)
{
    return ((c < 0) || (c >= 256)) ? 0 : (int)(_current_locale.ctype_cmpt_ptr->ctype_map_ptr[c] & MSL_CTYPE_LOWER);
}
inline int isupper(int c)
{
    return ((c < 0) || (c >= 256)) ? 0 : (int)(_current_locale.ctype_cmpt_ptr->ctype_map_ptr[c] & MSL_CTYPE_UPPER);
}
inline int tolower(int c)
{
    return ((c < 0) || (c >= 256)) ? c : (int)_current_locale.ctype_cmpt_ptr->lower_map_ptr[c];
}
inline int toupper(int c)
{
    return ((c < 0) || (c >= 256)) ? c : (int)_current_locale.ctype_cmpt_ptr->upper_map_ptr[c];
}

#endif
