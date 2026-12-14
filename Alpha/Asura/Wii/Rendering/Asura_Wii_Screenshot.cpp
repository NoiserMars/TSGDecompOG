// Host-I/O (HIO2, USB) screenshot server. Over the mailbox the host asks for the frame sizes (command 4), the
// external frame buffer in 8 KB chunks (2), or the embedded frame buffer read back pixel by pixel as RGB (3). Kept
// in the SDK sample style (u8 / u32 C types, BOOL results compared with TRUE).
#include "RVL_HIO2_Prototype.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#define SCRNSHOT_SHARE_MEMORY_SIZE 0x2000

enum GRAB_STATUS {
    GRAB_NOT_TRANSFERRING,
    GRAB_TRANSFERRING
};

BOOL g_connected;
BOOL g_mail_waiting;
BOOL g_hio2Initilized;
HIO2DeviceType g_usb_type = HIO2_DEVICE_INVALID;
HIO2Handle g_usb_handle = -1;

static unsigned short s_ScreenEFBWidth = 640;
static unsigned short s_ScreenEFBHeight = 480;
static unsigned long s_ScreenEFBSize = 640 * 480 * 3;
static unsigned short s_ScreenXFBWidth = 640;
static unsigned short s_ScreenXFBHeight = 480;
static unsigned long s_ScreenXFBSize = 640 * 480 * 2;

static BOOL HostIOEnumCallback(HIO2DeviceType type)
{
    g_usb_type = type;
    return 0;
}

static void CopyoutPortionEFB(unsigned char *image_buffer, unsigned long width, unsigned long offset,
                              unsigned long totalBytes)
{
    unsigned long color;
    unsigned short x = (offset / 3) % width;
    unsigned short y = (offset / 3) / width;
    unsigned long component = offset % 3;

    unsigned long count = 0;

    while (count < totalBytes) {
        GXPeekARGB(x, y, &color);
        if (component == 0) {
            count++;
            image_buffer[0] = (unsigned char)(color >> 16);
        }
        if (component <= 1 && count < totalBytes) {
            count++;
            image_buffer[1 - component] = (unsigned char)(color >> 8);
        }
        if (component <= 2 && count < totalBytes) {
            count++;
            image_buffer[2 - component] = (unsigned char)color;
        }
        image_buffer += 3 - component;
        component = 0;
        x++;
        if (x >= width) {
            x = 0;
            y++;
        }
    }
}

static GRAB_STATUS GrabChunk(unsigned long mail, void *bufferXFB, void *workingBuffer)
{
    GRAB_STATUS status = GRAB_NOT_TRANSFERRING;
    unsigned long cmd = (mail >> 16) & 0xFF;
    unsigned long option = mail & 0xFFFF;

    switch (cmd) {
    case 2: {
        void *buffer;   // NOTE: unused, as in the original
        unsigned char *fb;
        fb = (unsigned char *)bufferXFB + option * SCRNSHOT_SHARE_MEMORY_SIZE;
        while (!HIO2Write(g_usb_handle, 0, fb, SCRNSHOT_SHARE_MEMORY_SIZE))
            ;
        while (!HIO2WriteMailbox(g_usb_handle, mail))
            ;
        if (option >= (s_ScreenXFBSize + SCRNSHOT_SHARE_MEMORY_SIZE - 1) / SCRNSHOT_SHARE_MEMORY_SIZE - 1)
            status = GRAB_NOT_TRANSFERRING;
        else
            status = GRAB_TRANSFERRING;
        break;
    }
    case 3: {
        void *buffer;   // NOTE: unused, as in the original
        unsigned long size = s_ScreenEFBSize - option * SCRNSHOT_SHARE_MEMORY_SIZE;
        if (size > SCRNSHOT_SHARE_MEMORY_SIZE)
            size = SCRNSHOT_SHARE_MEMORY_SIZE;
        CopyoutPortionEFB((unsigned char *)workingBuffer, s_ScreenEFBWidth, option * SCRNSHOT_SHARE_MEMORY_SIZE, size);
        DCFlushRange(workingBuffer, SCRNSHOT_SHARE_MEMORY_SIZE);
        while (!HIO2Write(g_usb_handle, 0, workingBuffer, size))
            ;
        while (!HIO2WriteMailbox(g_usb_handle, mail))
            ;
        if (option >= (s_ScreenEFBSize + SCRNSHOT_SHARE_MEMORY_SIZE - 1) / SCRNSHOT_SHARE_MEMORY_SIZE - 1)
            status = GRAB_NOT_TRANSFERRING;
        else
            status = GRAB_TRANSFERRING;
        break;
    }
    case 1:
        while (!HIO2WriteMailbox(g_usb_handle, mail))
            ;
        break;
    case 4: {
        unsigned short buf[16] __attribute__((aligned(32)));
        buf[0] = s_ScreenEFBWidth;
        buf[1] = s_ScreenEFBHeight;
        buf[2] = s_ScreenXFBWidth;
        buf[3] = s_ScreenXFBHeight;
        DCFlushRange(buf, sizeof(buf));
        while (!HIO2Write(g_usb_handle, 0, buf, sizeof(buf)))
            ;
        while (!HIO2WriteMailbox(g_usb_handle, mail))
            ;
        break;
    }
    }
    return status;
}

static void ReceiveMailCallback(HIO2Handle handle)
{
    g_mail_waiting = 1;
}

static void DisconnectCallback(HIO2Handle handle)
{
    g_connected = 0;
}

// Finds a USB host-I/O device, opens the mailbox connection.
static inline void ConnectToHost()
{
    if (g_connected)
        return;
    if (HIO2EnumDevices(HostIOEnumCallback) != 1)
        return;
    if (g_usb_type == HIO2_DEVICE_INVALID)
        return;
    g_usb_handle = HIO2Open(g_usb_type, ReceiveMailCallback, DisconnectCallback);
    if (g_usb_handle == -1)
        return;
    unsigned long mail = 0;
    HIO2ReadMailbox(g_usb_handle, &mail);
    g_connected = 1;
}

// Serves host requests until a transfer completes or three seconds pass without mail.
static inline void ServeHost(void *bufferXFB, void *workingBuffer)
{
    if (g_mail_waiting != 1)
        return;
    GRAB_STATUS status = GRAB_TRANSFERRING;
    OSTime start = OSGetTime();
    do {
        unsigned long mail;
        if (g_mail_waiting == 1 && HIO2ReadMailbox(g_usb_handle, &mail) == 1) {
            g_mail_waiting = 0;
            status = GrabChunk(mail, bufferXFB, workingBuffer);
            start = OSGetTime();
        }
        if (OSTicksToSeconds(OSGetTime() - start) > 3)
            return;
    } while (status == GRAB_TRANSFERRING);
}

extern "C" void SCREENSHOTService(void *bufferXFB, void *workingBuffer, unsigned long workingBufferSize)
{
    if (!(workingBufferSize >= SCRNSHOT_SHARE_MEMORY_SIZE))
        OSPanic("Asura_Wii_Screenshot.cpp", 331,
                "SCREENSHOTService: Argument workingBufferSize must be >= SCRNSHOT_SHARE_MEMORY_SIZE\n");
    if (!g_hio2Initilized) {
        if (HIO2Init() == 1)
            g_hio2Initilized = 1;
    }
    if (!g_connected)
        ConnectToHost();
    else
        ServeHost(bufferXFB, workingBuffer);
}
