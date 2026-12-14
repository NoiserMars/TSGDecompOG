#ifndef RVL_NAND_H
#define RVL_NAND_H

// Revolution SDK NAND declarations (November 2, 2026, batch as327; Asura_Wii_NAND.cpp). Layouts and member names
// from prototype DIEs (CU 0x11cd6a): NANDFileInfo 0x11d051 (140 bytes), NANDCommandBlock 0x11d208 (184), NANDBanner
// 0x11d50c (61600). Pointer members whose pointee the DIE records as void stay void * (callback, fileInfo, bytes,
// inodes, status, copyBuf). C linkage; parameter types follow the retail call sites (Asura_Wii_NAND.cpp
// 0x8018c1e0..0x8018d740): path / file-info / buffer pointers, u32 lengths, u8 access mode, a callback and its
// command block. NAND_RESULT_CORRUPT (-4) and NAND_RESULT_EXISTS (-6) are the codes retail tests; access modes
// 1 / 2 / 3 and banner flag 16 are the values it passes. RECOVERY DEBT: the SDK header itself and its other
// declarations aren't in local evidence, so the constant and macro names below (NAND_RESULT_*, NAND_ACCESS_*,
// NAND_BANNER_*, NANDSetIconSpeed) are reconstruction names in the SDK's style. NANDInitBanner's text parameters
// are declared wchar_t (C linkage: no mangled type evidence).
extern "C" {
typedef struct NANDFileInfo {
    long fileDescriptor;                // +0
    long origFd;                        // +4
    char origPath[64];                  // +8
    char tmpPath[64];                   // +72
    unsigned char accType;              // +136
    unsigned char stage;                // +137
    unsigned char mark;                 // +138
} NANDFileInfo;

typedef struct NANDCommandBlock {
    void *userData;                     // +0
    void *callback;                     // +4
    void *fileInfo;                     // +8
    void *bytes;                        // +12
    void *inodes;                       // +16
    void *status;                       // +20
    unsigned long ownerId;              // +24
    unsigned short groupId;             // +28
    unsigned long attr;                 // +32
    unsigned long ownerAcc;             // +36
    unsigned long groupAcc;             // +40
    unsigned long othersAcc;            // +44
    unsigned long num;                  // +48
    char absPath[64];                   // +52
    unsigned long *length;              // +116
    unsigned long *pos;                 // +120
    int state;                          // +124
    void *copyBuf;                      // +128
    unsigned long bufLength;            // +132
    unsigned char *type;                // +136
    unsigned long uniqNo;               // +140
    unsigned long reqBlocks;            // +144
    unsigned long reqInodes;            // +148
    unsigned long *answer;              // +152
    unsigned long homeBlocks;           // +156
    unsigned long homeInodes;           // +160
    unsigned long userBlocks;           // +164
    unsigned long userInodes;           // +168
    unsigned long workBlocks;           // +172
    unsigned long workInodes;           // +176
    char **dir;                         // +180
} NANDCommandBlock;

typedef struct NANDBanner {
    unsigned long signature;            // +0
    unsigned long flag;                 // +4
    unsigned short iconSpeed;           // +8
    unsigned char reserved[22];         // +10
    unsigned short comment[2][32];      // +32
    unsigned char bannerTexture[24576]; // +160
    unsigned char iconTexture[8][4608]; // +24736
} NANDBanner;

typedef void (*NANDCallback)(long iResult, NANDCommandBlock *pxCommandBlock);

long NANDOpen(const char *path, NANDFileInfo *info, unsigned char accType);
long NANDOpenAsync(const char *path, NANDFileInfo *info, unsigned char accType, NANDCallback cb, NANDCommandBlock *block);
long NANDClose(NANDFileInfo *info);
long NANDCloseAsync(NANDFileInfo *info, NANDCallback cb, NANDCommandBlock *block);
long NANDSafeOpen(const char *path, NANDFileInfo *info, unsigned char accType, void *buf, unsigned long length);
long NANDSafeOpenAsync(const char *path, NANDFileInfo *info, unsigned char accType, void *buf, unsigned long length,
                       NANDCallback cb, NANDCommandBlock *block);
long NANDSafeClose(NANDFileInfo *info);
long NANDSafeCloseAsync(NANDFileInfo *info, NANDCallback cb, NANDCommandBlock *block);
long NANDRead(NANDFileInfo *info, void *buf, unsigned long length);
long NANDReadAsync(NANDFileInfo *info, void *buf, unsigned long length, NANDCallback cb, NANDCommandBlock *block);
long NANDWrite(NANDFileInfo *info, const void *buf, unsigned long length);
long NANDWriteAsync(NANDFileInfo *info, const void *buf, unsigned long length, NANDCallback cb, NANDCommandBlock *block);
long NANDGetLength(NANDFileInfo *info, unsigned long *length);
long NANDGetLengthAsync(NANDFileInfo *info, unsigned long *length, NANDCallback cb, NANDCommandBlock *block);
long NANDCreate(const char *path, unsigned char perm, unsigned char attr);
long NANDCreateAsync(const char *path, unsigned char perm, unsigned char attr, NANDCallback cb, NANDCommandBlock *block);
long NANDDelete(const char *path);
long NANDGetHomeDir(char *path);
long NANDChangeDir(const char *path);
long NANDReadDir(const char *path, char *nameList, unsigned long *num);
long NANDCheck(unsigned long fsBlock, unsigned long inode, unsigned long *answer);
void NANDInitBanner(NANDBanner *bnr, unsigned long flag, const wchar_t *title, const wchar_t *comment);
}

#define NAND_RESULT_OK 0
#define NAND_RESULT_CORRUPT -4
#define NAND_RESULT_EXISTS -6
#define NAND_ACCESS_READ 1
#define NAND_ACCESS_WRITE 2
#define NAND_ACCESS_RW 3
#define NAND_BANNER_FLAG_NOTCOPY 0x00000010
#define NAND_BANNER_ICON_ANIM_SPEED_END 0
#define NANDSetIconSpeed(bnr, n, s) \
    ((bnr)->iconSpeed = (unsigned short)(((bnr)->iconSpeed & ~(3 << (2 * (n)))) | ((s) << (2 * (n)))))

#endif
