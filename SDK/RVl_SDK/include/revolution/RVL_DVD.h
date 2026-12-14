#ifndef RVL_DVD_H
#define RVL_DVD_H

// Revolution SDK DVD: file open / close, async reads and seeks, directory reading.
extern "C" {
struct DVDDiskID;
typedef struct DVDCommandBlock DVDCommandBlock;
typedef struct DVDFileInfo DVDFileInfo;

struct DVDCommandBlock {
    DVDCommandBlock *next;              // 0x00
    DVDCommandBlock *prev;              // 0x04
    unsigned long command;              // 0x08
    long state;                         // 0x0C
    unsigned long offset;               // 0x10
    unsigned long length;               // 0x14
    void *addr;                         // 0x18
    unsigned long currTransferSize;     // 0x1C
    unsigned long transferredSize;      // 0x20
    DVDDiskID *id;                      // 0x24
    void (*callback)(long, DVDCommandBlock *);   // 0x28
    void *userData;                     // 0x2C
};

struct DVDFileInfo {
    DVDCommandBlock cb;                 // 0x00
    unsigned long startAddr;            // 0x30
    unsigned long length;               // 0x34
    void (*callback)(long, DVDFileInfo *);       // 0x38
};

void DVDInit(void);
int DVDOpen(const char *pcFileName, DVDFileInfo *pxFileInfo);
int DVDClose(DVDFileInfo *pxFileInfo);
int DVDReadAsyncPrio(DVDFileInfo *pxFileInfo, void *pvAddress, long lLength, long lOffset,
                     void (*pfnCallback)(long, DVDFileInfo *), long lPriority);
int DVDSeekAsyncPrio(DVDFileInfo *pxFileInfo, long lOffset, void (*pfnCallback)(long, DVDFileInfo *), long lPriority);
int DVDSetAutoFatalMessaging(int bEnable);
long DVDConvertPathToEntrynum(const char *pcPathName);
int DVDFastOpen(long lEntryNum, DVDFileInfo *pxFileInfo);
long DVDGetDriveStatus(void);
// Directory reader.
typedef struct DVDDir {
    unsigned long entryNum;             // 0x00
    unsigned long location;             // 0x04
    unsigned long next;                 // 0x08
} DVDDir;
typedef struct DVDDirEntry {
    unsigned long entryNum;             // 0x00
    int isDir;                          // 0x04
    char *name;                         // 0x08
} DVDDirEntry;
int DVDOpenDir(const char *pcDirName, DVDDir *pxDir);
int DVDReadDir(DVDDir *pxDir, DVDDirEntry *pxDirEntry);
int DVDCloseDir(DVDDir *pxDir);
}

typedef char RVLDVDCommandBlockSize[sizeof(DVDCommandBlock) == 48 ? 1 : -1];
typedef char RVLDVDFileInfoSize[sizeof(DVDFileInfo) == 60 ? 1 : -1];
typedef char RVLDVDDirSize[sizeof(DVDDir) == 12 ? 1 : -1];
typedef char RVLDVDDirEntrySize[sizeof(DVDDirEntry) == 12 ? 1 : -1];

extern "C" int DVDCheckDiskAsync(DVDCommandBlock *pxBlock, void (*pfnCallback)(long, DVDCommandBlock *));

#endif
