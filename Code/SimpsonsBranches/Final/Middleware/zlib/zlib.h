#ifndef ZLIB_H
#define ZLIB_H

// zlib 1.2.3, just the public interface Asura_Zlib.cpp uses. The library itself is linked in from its own sources.
typedef unsigned char Byte;
typedef unsigned int uInt;
typedef unsigned long uLong;
typedef Byte Bytef;
typedef void *voidpf;

typedef voidpf (*alloc_func)(voidpf opaque, uInt items, uInt size);
typedef void (*free_func)(voidpf opaque, voidpf address);

struct internal_state;

typedef struct z_stream_s {
    Bytef *next_in;                 // 0x0
    uInt avail_in;                  // 0x4
    uLong total_in;                 // 0x8
    Bytef *next_out;                // 0xC
    uInt avail_out;                 // 0x10
    uLong total_out;                // 0x14
    char *msg;                      // 0x18
    struct internal_state *state;   // 0x1C
    alloc_func zalloc;              // 0x20
    free_func zfree;                // 0x24
    voidpf opaque;                  // 0x28
    int data_type;                  // 0x2C
    uLong adler;                    // 0x30
    uLong reserved;                 // 0x34
} z_stream;
typedef z_stream *z_streamp;
typedef char ZStreamSize[sizeof(z_stream) == 56 ? 1 : -1];

#define ZLIB_VERSION "1.2.3"
#define Z_NO_FLUSH 0
#define Z_OK 0
#define Z_STREAM_END 1

extern "C" {
int inflate(z_streamp strm, int flush);
int inflateEnd(z_streamp strm);
int inflateInit2_(z_streamp strm, int windowBits, const char *version, int stream_size);
}
#define inflateInit2(strm, windowBits) inflateInit2_((strm), (windowBits), ZLIB_VERSION, sizeof(z_stream))

#endif
