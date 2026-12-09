/*
 * GrubM4X — Minimal Dual-Headlight UEFI Boot Selector
 * - Matches GOP video mode to exact image resolution (1:1 pixel fidelity)
 * - Fast-loads pre-decoded .gm4x frame cache when matching PNG size, or decodes .png directly
 * - Left Arrow  (Car-1.png) -> Windows
 * - Right Arrow (Car-2.png) -> Fedora Linux (Default)
 * - Enter                   -> Gradual medium-fast fade to black, then boot selected OS
 */

#include <stdint.h>
#include <stddef.h>

#define EFIAPI __attribute__((ms_abi))

typedef uint8_t  BOOLEAN;
typedef uint16_t CHAR16;
typedef uint64_t UINTN;
typedef int64_t  INTN;
typedef uint64_t UINT64;
typedef uint32_t UINT32;
typedef uint16_t UINT16;
typedef uint8_t  UINT8;
typedef UINTN    EFI_STATUS;
typedef void    *EFI_HANDLE;
typedef void    *EFI_EVENT;

#define EFI_SUCCESS 0ULL
#define TRUE  1
#define FALSE 0

typedef struct {
    UINT32 Data1;
    UINT16 Data2;
    UINT16 Data3;
    UINT8  Data4[8];
} EFI_GUID;

typedef struct {
    UINT64 Signature;
    UINT32 Revision;
    UINT32 HeaderSize;
    UINT32 CRC32;
    UINT32 Reserved;
} EFI_TABLE_HEADER;

typedef struct {
    UINT16 ScanCode;
    CHAR16 UnicodeChar;
} EFI_INPUT_KEY;

typedef struct {
    UINT32 KeyShiftState;
    UINT8  KeyToggleState;
} EFI_KEY_STATE;

typedef struct {
    EFI_INPUT_KEY Key;
    EFI_KEY_STATE KeyState;
} EFI_KEY_DATA;

typedef struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL EFI_SIMPLE_TEXT_INPUT_PROTOCOL;
struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL {
    EFI_STATUS (EFIAPI *Reset)(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *This, BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *ReadKeyStroke)(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *This, EFI_INPUT_KEY *Key);
    EFI_EVENT WaitForKey;
};

typedef struct _EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL;
struct _EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL {
    EFI_STATUS (EFIAPI *Reset)(EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL *This, BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *ReadKeyStrokeEx)(EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL *This, EFI_KEY_DATA *KeyData);
    EFI_EVENT WaitForKeyEx;
    void *SetState;
    void *RegisterKeyNotify;
    void *UnregisterKeyNotify;
};

typedef struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL;
struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL {
    EFI_STATUS (EFIAPI *Reset)(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This, BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *OutputString)(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This, CHAR16 *String);
    void *unused[7];
    void *Mode;
};

typedef struct {
    UINT8 Blue;
    UINT8 Green;
    UINT8 Red;
    UINT8 Reserved;
} EFI_GRAPHICS_OUTPUT_BLT_PIXEL;

typedef enum {
    EfiBltVideoFill,
    EfiBltVideoToBltBuffer,
    EfiBltBufferToVideo,
    EfiBltVideoToVideo,
    EfiGraphicsOutputBltOperationMax
} EFI_GRAPHICS_OUTPUT_BLT_OPERATION;

typedef enum {
    PixelRedGreenBlueReserved8BitPerColor,
    PixelBlueGreenRedReserved8BitPerColor,
    PixelBitMask,
    PixelBltOnly,
    PixelFormatMax
} EFI_GRAPHICS_PIXEL_FORMAT;

typedef struct {
    UINT32 Version;
    UINT32 HorizontalResolution;
    UINT32 VerticalResolution;
    EFI_GRAPHICS_PIXEL_FORMAT PixelFormat;
    struct { UINT32 RedMask, GreenMask, BlueMask, ReservedMask; } PixelInformation;
    UINT32 PixelsPerScanLine;
} EFI_GRAPHICS_OUTPUT_MODE_INFORMATION;

typedef struct {
    UINT32 MaxMode;
    UINT32 Mode;
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;
    UINTN SizeOfInfo;
    UINT64 FrameBufferBase;
    UINTN FrameBufferSize;
} EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE;

typedef struct _EFI_GRAPHICS_OUTPUT_PROTOCOL EFI_GRAPHICS_OUTPUT_PROTOCOL;
struct _EFI_GRAPHICS_OUTPUT_PROTOCOL {
    EFI_STATUS (EFIAPI *QueryMode)(EFI_GRAPHICS_OUTPUT_PROTOCOL *This, UINT32 ModeNumber, UINTN *SizeOfInfo, EFI_GRAPHICS_OUTPUT_MODE_INFORMATION **Info);
    EFI_STATUS (EFIAPI *SetMode)(EFI_GRAPHICS_OUTPUT_PROTOCOL *This, UINT32 ModeNumber);
    EFI_STATUS (EFIAPI *Blt)(EFI_GRAPHICS_OUTPUT_PROTOCOL *This, EFI_GRAPHICS_OUTPUT_BLT_PIXEL *BltBuffer, EFI_GRAPHICS_OUTPUT_BLT_OPERATION BltOperation, UINTN SourceX, UINTN SourceY, UINTN DestinationX, UINTN DestinationY, UINTN Width, UINTN Height, UINTN Delta);
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE *Mode;
};

typedef struct {
    UINT8 Type;
    UINT8 SubType;
    UINT8 Length[2];
} EFI_DEVICE_PATH_PROTOCOL;

typedef struct {
    UINT32 Revision;
    EFI_HANDLE ParentHandle;
    void *SystemTable;
    EFI_HANDLE DeviceHandle;
    EFI_DEVICE_PATH_PROTOCOL *FilePath;
    void *Reserved;
    UINT32 LoadOptionsSize;
    void *LoadOptions;
    void *ImageBase;
    UINT64 ImageSize;
    int ImageCodeType;
    int ImageDataType;
    EFI_STATUS (EFIAPI *Unload)(EFI_HANDLE ImageHandle);
} EFI_LOADED_IMAGE_PROTOCOL;

typedef struct {
    UINT64 Size;
    UINT64 FileSize;
    UINT64 PhysicalSize;
    UINT8  CreateTime[16];
    UINT8  LastAccessTime[16];
    UINT8  ModificationTime[16];
    UINT64 Attribute;
    CHAR16 FileName[1];
} EFI_FILE_INFO;

typedef struct _EFI_FILE_PROTOCOL EFI_FILE_PROTOCOL;
struct _EFI_FILE_PROTOCOL {
    UINT64 Revision;
    EFI_STATUS (EFIAPI *Open)(EFI_FILE_PROTOCOL *This, EFI_FILE_PROTOCOL **NewHandle, CHAR16 *FileName, UINT64 OpenMode, UINT64 Attributes);
    EFI_STATUS (EFIAPI *Close)(EFI_FILE_PROTOCOL *This);
    EFI_STATUS (EFIAPI *Delete)(EFI_FILE_PROTOCOL *This);
    EFI_STATUS (EFIAPI *Read)(EFI_FILE_PROTOCOL *This, UINTN *BufferSize, void *Buffer);
    EFI_STATUS (EFIAPI *Write)(EFI_FILE_PROTOCOL *This, UINTN *BufferSize, void *Buffer);
    EFI_STATUS (EFIAPI *GetPosition)(EFI_FILE_PROTOCOL *This, UINT64 *Position);
    EFI_STATUS (EFIAPI *SetPosition)(EFI_FILE_PROTOCOL *This, UINT64 Position);
    EFI_STATUS (EFIAPI *GetInfo)(EFI_FILE_PROTOCOL *This, EFI_GUID *InformationType, UINTN *BufferSize, void *Buffer);
    void *SetInfo;
    void *Flush;
};

typedef struct _EFI_SIMPLE_FILE_SYSTEM_PROTOCOL EFI_SIMPLE_FILE_SYSTEM_PROTOCOL;
struct _EFI_SIMPLE_FILE_SYSTEM_PROTOCOL {
    UINT64 Revision;
    EFI_STATUS (EFIAPI *OpenVolume)(EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *This, EFI_FILE_PROTOCOL **Root);
};

typedef enum { EfiLoaderData = 2 } EFI_MEMORY_TYPE;

typedef struct {
    EFI_TABLE_HEADER Hdr;
    void *RaiseTPL;
    void *RestoreTPL;
    void *AllocatePages;
    void *FreePages;
    void *GetMemoryMap;
    EFI_STATUS (EFIAPI *AllocatePool)(EFI_MEMORY_TYPE PoolType, UINTN Size, void **Buffer);
    EFI_STATUS (EFIAPI *FreePool)(void *Buffer);
    void *CreateEvent;
    void *SetTimer;
    void *WaitForEvent;
    void *SignalEvent;
    void *CloseEvent;
    void *CheckEvent;
    void *InstallProtocolInterface;
    void *ReinstallProtocolInterface;
    void *UninstallProtocolInterface;
    EFI_STATUS (EFIAPI *HandleProtocol)(EFI_HANDLE Handle, EFI_GUID *Protocol, void **Interface);
    void *Reserved;
    void *RegisterProtocolNotify;
    void *LocateHandle;
    void *LocateDevicePath;
    void *InstallConfigurationTable;
    EFI_STATUS (EFIAPI *LoadImage)(BOOLEAN BootPolicy, EFI_HANDLE ParentImageHandle, EFI_DEVICE_PATH_PROTOCOL *DevicePath, void *SourceBuffer, UINTN SourceSize, EFI_HANDLE *ImageHandle);
    EFI_STATUS (EFIAPI *StartImage)(EFI_HANDLE ImageHandle, UINTN *ExitDataSize, CHAR16 **ExitData);
    EFI_STATUS (EFIAPI *Exit)(EFI_HANDLE ImageHandle, EFI_STATUS ExitStatus, UINTN ExitDataSize, CHAR16 *ExitData);
    void *UnloadImage;
    void *ExitBootServices;
    void *GetNextMonotonicCount;
    EFI_STATUS (EFIAPI *Stall)(UINTN Microseconds);
    EFI_STATUS (EFIAPI *SetWatchdogTimer)(UINTN Timeout, UINT64 WatchdogCode, UINTN DataSize, CHAR16 *WatchdogData);
    void *ConnectController;
    void *DisconnectController;
    void *OpenProtocol;
    void *CloseProtocol;
    void *OpenProtocolInformation;
    void *ProtocolsPerHandle;
    EFI_STATUS (EFIAPI *LocateHandleBuffer)(int SearchType, EFI_GUID *Protocol, void *SearchKey, UINTN *NoHandles, EFI_HANDLE **Buffer);
    EFI_STATUS (EFIAPI *LocateProtocol)(EFI_GUID *Protocol, void *Registration, void **Interface);
} EFI_BOOT_SERVICES;

typedef struct {
    EFI_TABLE_HEADER Hdr;
    CHAR16 *FirmwareVendor;
    UINT32 FirmwareRevision;
    EFI_HANDLE ConsoleInHandle;
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL *ConIn;
    EFI_HANDLE ConsoleOutHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *ConOut;
    EFI_HANDLE StandardErrorHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *StdErr;
    void *RuntimeServices;
    EFI_BOOT_SERVICES *BootServices;
} EFI_SYSTEM_TABLE;

static EFI_BOOT_SERVICES *gBS = NULL;
static EFI_HANDLE gImageHandle = NULL;
__attribute__((used)) static const char gm4x_id_marker[] = "GRUBM4X_MAGIC_V1";

void *memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) *d++ = *s++;
    return dst;
}

void *memset(void *dst, int v, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    while (n--) *d++ = (uint8_t)v;
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else if (d > s) {
        d += n; s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

static void *efi_alloc(size_t size) {
    void *p = NULL;
    if (size == 0) size = 1;
    if (gBS->AllocatePool(EfiLoaderData, (UINTN)size, &p) != EFI_SUCCESS) return NULL;
    return p;
}

static void efi_free(void *ptr) {
    if (ptr) gBS->FreePool(ptr);
}

#include "png_decode.h"

static EFI_GUID gGopGuid = {0x9042a9de, 0x23dc, 0x4a38, {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a}};
static EFI_GUID gLoadedImageGuid = {0x5b1b31a1, 0x9562, 0x11d2, {0x8e, 0x3f, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static EFI_GUID gFsGuid = {0x964e5b22, 0x6459, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static EFI_GUID gFileInfoGuid = {0x09576e92, 0x6d3f, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static EFI_GUID gDevicePathGuid = {0x09576e91, 0x6d3f, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static EFI_GUID gTextInputExGuid = {0xdd9e7534, 0x7762, 0x4698, {0x8c, 0x14, 0xf5, 0x85, 0x17, 0xa6, 0x25, 0xaa}};

static inline uint64_t read_tsc(void) {
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

static UINTN wstrlen16(const CHAR16 *s) {
    UINTN n = 0;
    while (s[n]) n++;
    return n;
}

static uint64_t get_file_size(EFI_FILE_PROTOCOL *root, CHAR16 *path) {
    EFI_FILE_PROTOCOL *fh = NULL;
    if (root->Open(root, &fh, path, 1 /*READ*/, 0) != EFI_SUCCESS || !fh) return 0;
    UINT8 info_buf[512];
    UINTN info_sz = sizeof(info_buf);
    uint64_t sz = 0;
    if (fh->GetInfo(fh, &gFileInfoGuid, &info_sz, info_buf) == EFI_SUCCESS) {
        sz = ((EFI_FILE_INFO *)info_buf)->FileSize;
    }
    fh->Close(fh);
    return sz;
}

static uint8_t *read_file_from_vol(EFI_FILE_PROTOCOL *root, CHAR16 *path, size_t *out_len) {
    EFI_FILE_PROTOCOL *fh = NULL;
    if (root->Open(root, &fh, path, 1 /*READ*/, 0) != EFI_SUCCESS || !fh) return NULL;

    UINT8 info_buf[512];
    UINTN info_sz = sizeof(info_buf);
    if (fh->GetInfo(fh, &gFileInfoGuid, &info_sz, info_buf) != EFI_SUCCESS) {
        fh->Close(fh);
        return NULL;
    }
    EFI_FILE_INFO *fi = (EFI_FILE_INFO *)info_buf;
    UINTN fsz = (UINTN)fi->FileSize;
    if (fsz == 0 || fsz > 64 * 1024 * 1024) {
        fh->Close(fh);
        return NULL;
    }

    uint8_t *buf = (uint8_t *)efi_alloc(fsz + 1);
    if (!buf) {
        fh->Close(fh);
        return NULL;
    }

    UINTN total = 0;
    while (total < fsz) {
        UINTN chunk = fsz - total;
        if (fh->Read(fh, &chunk, buf + total) != EFI_SUCCESS || chunk == 0) break;
        total += chunk;
    }
    fh->Close(fh);
    if (total != fsz) {
        efi_free(buf);
        return NULL;
    }
    buf[fsz] = 0;
    if (out_len) *out_len = (size_t)fsz;
    return buf;
}

/* Fast-load cache header: "GM4X" + width(4) + height(4) + png_size(4) + BGR24 pixels */
typedef struct __attribute__((packed)) {
    uint8_t  magic[4];
    uint32_t width;
    uint32_t height;
    uint32_t png_size;
} gm4x_raw_hdr_t;

static int load_raw_header_dims(EFI_FILE_PROTOCOL *vol, CHAR16 *raw_path, CHAR16 *png_path,
                                  UINT32 *out_w, UINT32 *out_h) {
    uint64_t png_sz = get_file_size(vol, png_path);
    if (png_sz == 0) return -1;

    EFI_FILE_PROTOCOL *fh = NULL;
    if (vol->Open(vol, &fh, raw_path, 1, 0) != EFI_SUCCESS || !fh) return -1;
    gm4x_raw_hdr_t hdr;
    UINTN rsz = sizeof(hdr);
    EFI_STATUS st = fh->Read(fh, &rsz, &hdr);
    fh->Close(fh);
    if (st != EFI_SUCCESS || rsz != sizeof(hdr)) return -1;
    if (hdr.magic[0] != 'G' || hdr.magic[1] != 'M' || hdr.magic[2] != '4' || hdr.magic[3] != 'X') return -1;
    if ((uint64_t)hdr.png_size != png_sz || hdr.width == 0 || hdr.height == 0) return -1;
    *out_w = hdr.width;
    *out_h = hdr.height;
    return 0;
}

static EFI_GRAPHICS_OUTPUT_BLT_PIXEL *try_load_raw_frame(EFI_FILE_PROTOCOL *vol, CHAR16 *raw_path, CHAR16 *png_path,
                                                          UINT32 sw, UINT32 sh) {
    uint64_t png_sz = get_file_size(vol, png_path);
    if (png_sz == 0) return NULL;
    size_t len = 0;
    uint8_t *file_buf = read_file_from_vol(vol, raw_path, &len);
    if (!file_buf) return NULL;
    if (len < sizeof(gm4x_raw_hdr_t)) { efi_free(file_buf); return NULL; }

    const gm4x_raw_hdr_t *hdr = (const gm4x_raw_hdr_t *)file_buf;
    if (hdr->magic[0] != 'G' || hdr->magic[1] != 'M' || hdr->magic[2] != '4' || hdr->magic[3] != 'X' ||
        (uint64_t)hdr->png_size != png_sz || hdr->width != sw || hdr->height != sh) {
        efi_free(file_buf);
        return NULL;
    }

    size_t expected = sizeof(gm4x_raw_hdr_t) + (size_t)sw * sh * 3;
    if (len != expected) {
        efi_free(file_buf);
        return NULL;
    }

    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *dst = (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)efi_alloc((size_t)sw * sh * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
    if (!dst) { efi_free(file_buf); return NULL; }

    const uint8_t *s = file_buf + sizeof(gm4x_raw_hdr_t);
    size_t total = (size_t)sw * sh;
    for (size_t i = 0; i < total; i++) {
        dst[i].Blue     = s[i * 3 + 0];
        dst[i].Green    = s[i * 3 + 1];
        dst[i].Red      = s[i * 3 + 2];
        dst[i].Reserved = 0;
    }
    efi_free(file_buf);
    return dst;
}

static int decode_png_from_vol(EFI_FILE_PROTOCOL *vol, CHAR16 *path, gm4x_image_t *out_img) {
    size_t len = 0;
    uint8_t *file_buf = read_file_from_vol(vol, path, &len);
    if (!file_buf) return -1;
    int rc = gm4x_decode_png(file_buf, len, efi_alloc, efi_free, out_img);
    efi_free(file_buf);
    return rc;
}

static EFI_GRAPHICS_OUTPUT_BLT_PIXEL *image_to_gop(const gm4x_image_t *img, UINT32 sw, UINT32 sh) {
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *dst = (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)efi_alloc((size_t)sw * sh * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
    if (!dst) return NULL;

    uint32_t iw = img->width, ih = img->height;
    if (iw == sw && ih == sh) {
        const uint8_t *s = img->rgba;
        for (size_t i = 0; i < (size_t)sw * sh; i++) {
            dst[i].Red = s[i * 4 + 0];
            dst[i].Green = s[i * 4 + 1];
            dst[i].Blue = s[i * 4 + 2];
            dst[i].Reserved = 0;
        }
        return dst;
    }

    memset(dst, 0, (size_t)sw * sh * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
    UINT32 fit_w = sw, fit_h = sh;
    if ((uint64_t)iw * sh > (uint64_t)sw * ih) {
        fit_h = (UINT32)(((uint64_t)sw * ih) / iw);
    } else {
        fit_w = (UINT32)(((uint64_t)sh * iw) / ih);
    }
    if (fit_w == 0) fit_w = 1;
    if (fit_h == 0) fit_h = 1;
    UINT32 dst_x0 = (sw - fit_w) / 2;
    UINT32 dst_y0 = (sh - fit_h) / 2;

    uint32_t *map_x = (uint32_t *)efi_alloc((size_t)fit_w * sizeof(uint32_t));
    if (!map_x) { efi_free(dst); return NULL; }
    for (UINT32 x = 0; x < fit_w; x++) {
        map_x[x] = (uint32_t)(((uint64_t)x * iw) / fit_w);
    }

    for (UINT32 y = 0; y < fit_h; y++) {
        uint32_t sy = (uint32_t)(((uint64_t)y * ih) / fit_h);
        const uint8_t *row = img->rgba + ((size_t)sy * iw) * 4;
        EFI_GRAPHICS_OUTPUT_BLT_PIXEL *out = dst + (size_t)(dst_y0 + y) * sw + dst_x0;
        for (UINT32 x = 0; x < fit_w; x++) {
            const uint8_t *px = row + (size_t)map_x[x] * 4;
            out[x].Red = px[0];
            out[x].Green = px[1];
            out[x].Blue = px[2];
            out[x].Reserved = 0;
        }
    }
    efi_free(map_x);
    return dst;
}

static inline int check_direct_fb(const EFI_GRAPHICS_OUTPUT_PROTOCOL *gop, int *out_is_rgb) {
    const EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info = gop->Mode->Info;
    if (gop->Mode->FrameBufferBase == 0) return 0;
    if (info->PixelFormat == PixelBlueGreenRedReserved8BitPerColor) {
        *out_is_rgb = 0;
        return 1;
    }
    if (info->PixelFormat == PixelRedGreenBlueReserved8BitPerColor) {
        *out_is_rgb = 1;
        return 1;
    }
    if (info->PixelFormat == PixelBitMask) {
        if (info->PixelInformation.RedMask == 0x00FF0000U &&
            info->PixelInformation.GreenMask == 0x0000FF00U &&
            info->PixelInformation.BlueMask == 0x000000FFU) {
            *out_is_rgb = 0;
            return 1;
        }
        if (info->PixelInformation.RedMask == 0x000000FFU &&
            info->PixelInformation.GreenMask == 0x0000FF00U &&
            info->PixelInformation.BlueMask == 0x00FF0000U) {
            *out_is_rgb = 1;
            return 1;
        }
    }
    return 0;
}

static inline uint32_t pack_pixel(uint8_t r, uint8_t g, uint8_t b, int is_rgb) {
    if (is_rgb) {
        return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16);
    }
    return (uint32_t)b | ((uint32_t)g << 8) | ((uint32_t)r << 16);
}

static void blit_full_fast(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop,
                           const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *buf,
                           UINT32 sw, UINT32 sh) {
    int is_rgb = 0;
    if (check_direct_fb(gop, &is_rgb)) {
        UINT32 pps = gop->Mode->Info->PixelsPerScanLine;
        if (!is_rgb) {
            if (pps == sw && (sw & 1) == 0) {
                volatile uint64_t *fb64 = (volatile uint64_t *)(uintptr_t)gop->Mode->FrameBufferBase;
                const uint64_t *src64 = (const uint64_t *)buf;
                size_t qwords = ((size_t)sw * sh) >> 1;
                for (size_t i = 0; i < qwords; i++) fb64[i] = src64[i];
            } else {
                for (UINT32 y = 0; y < sh; y++) {
                    volatile uint32_t *row_fb = (volatile uint32_t *)(uintptr_t)gop->Mode->FrameBufferBase + (size_t)y * pps;
                    const uint32_t *row_s = (const uint32_t *)buf + (size_t)y * sw;
                    for (UINT32 x = 0; x < sw; x++) row_fb[x] = row_s[x];
                }
            }
        } else {
            for (UINT32 y = 0; y < sh; y++) {
                volatile uint32_t *row_fb = (volatile uint32_t *)(uintptr_t)gop->Mode->FrameBufferBase + (size_t)y * pps;
                const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *row_s = buf + (size_t)y * sw;
                for (UINT32 x = 0; x < sw; x++) {
                    row_fb[x] = pack_pixel(row_s[x].Red, row_s[x].Green, row_s[x].Blue, 1);
                }
            }
        }
        return;
    }
    gop->Blt(gop, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)buf, EfiBltBufferToVideo,
             0, 0, 0, 0, sw, sh, (UINTN)sw * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
}

static void fill_black_fast(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop, UINT32 sw, UINT32 sh) {
    int is_rgb = 0;
    if (check_direct_fb(gop, &is_rgb)) {
        UINT32 pps = gop->Mode->Info->PixelsPerScanLine;
        if (pps == sw && (sw & 1) == 0) {
            volatile uint64_t *fb64 = (volatile uint64_t *)(uintptr_t)gop->Mode->FrameBufferBase;
            size_t qwords = ((size_t)sw * sh) >> 1;
            for (size_t i = 0; i < qwords; i++) fb64[i] = 0ULL;
        } else {
            for (UINT32 y = 0; y < sh; y++) {
                volatile uint32_t *row_fb = (volatile uint32_t *)(uintptr_t)gop->Mode->FrameBufferBase + (size_t)y * pps;
                for (UINT32 x = 0; x < sw; x++) row_fb[x] = 0U;
            }
        }
        return;
    }
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL black = {0, 0, 0, 0};
    gop->Blt(gop, &black, EfiBltVideoFill, 0, 0, 0, 0, sw, sh, 0);
}

static UINTN dp_size(const EFI_DEVICE_PATH_PROTOCOL *dp) {
    const UINT8 *p = (const UINT8 *)dp;
    UINTN total = 0;
    for (;;) {
        const EFI_DEVICE_PATH_PROTOCOL *node = (const EFI_DEVICE_PATH_PROTOCOL *)p;
        UINT16 l = (UINT16)(node->Length[0] | ((UINT16)node->Length[1] << 8));
        if (l < 4) break;
        total += l;
        if (node->Type == 0x7F && node->SubType == 0xFF) break;
        p += l;
    }
    return total;
}

static EFI_DEVICE_PATH_PROTOCOL *build_file_dp(const EFI_DEVICE_PATH_PROTOCOL *dev_dp, const CHAR16 *filepath) {
    UINTN base_len = dp_size(dev_dp);
    if (base_len < 4) return NULL;
    UINTN prefix_len = base_len - 4;
    UINTN str_bytes = (wstrlen16(filepath) + 1) * sizeof(CHAR16);
    UINTN node_len = 4 + str_bytes;
    UINTN total = prefix_len + node_len + 4;

    UINT8 *buf = (UINT8 *)efi_alloc(total);
    if (!buf) return NULL;
    memcpy(buf, dev_dp, prefix_len);

    EFI_DEVICE_PATH_PROTOCOL *fnode = (EFI_DEVICE_PATH_PROTOCOL *)(buf + prefix_len);
    fnode->Type = 4;
    fnode->SubType = 4;
    fnode->Length[0] = (UINT8)(node_len & 0xFF);
    fnode->Length[1] = (UINT8)((node_len >> 8) & 0xFF);
    memcpy(buf + prefix_len + 4, filepath, str_bytes);

    EFI_DEVICE_PATH_PROTOCOL *end = (EFI_DEVICE_PATH_PROTOCOL *)(buf + prefix_len + node_len);
    end->Type = 0x7F;
    end->SubType = 0xFF;
    end->Length[0] = 4;
    end->Length[1] = 0;
    return (EFI_DEVICE_PATH_PROTOCOL *)buf;
}

static int file_exists(EFI_FILE_PROTOCOL *root, CHAR16 *path) {
    EFI_FILE_PROTOCOL *fh = NULL;
    if (root->Open(root, &fh, path, 1, 0) == EFI_SUCCESS && fh) {
        fh->Close(fh);
        return 1;
    }
    return 0;
}

static EFI_STATUS launch_efi_on_any_fs(EFI_HANDLE self_dev, CHAR16 *const *candidates, UINTN num_candidates) {
    EFI_HANDLE *handles = NULL;
    UINTN count = 0;
    if (gBS->LocateHandleBuffer(2 /*ByProtocol*/, &gFsGuid, NULL, &count, &handles) != EFI_SUCCESS || !handles) {
        return 1;
    }

    for (UINTN pass = 0; pass < 2; pass++) {
        for (UINTN i = 0; i < count; i++) {
            EFI_HANDLE h = handles[i];
            if ((pass == 0 && h != self_dev) || (pass == 1 && h == self_dev)) continue;

            EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs = NULL;
            EFI_FILE_PROTOCOL *root = NULL;
            if (gBS->HandleProtocol(h, &gFsGuid, (void **)&fs) != EFI_SUCCESS || !fs) continue;
            if (fs->OpenVolume(fs, &root) != EFI_SUCCESS || !root) continue;

            for (UINTN c = 0; c < num_candidates; c++) {
                if (!file_exists(root, candidates[c])) continue;
                EFI_DEVICE_PATH_PROTOCOL *dev_dp = NULL;
                if (gBS->HandleProtocol(h, &gDevicePathGuid, (void **)&dev_dp) != EFI_SUCCESS || !dev_dp) continue;
                EFI_DEVICE_PATH_PROTOCOL *fdp = build_file_dp(dev_dp, candidates[c]);
                if (!fdp) continue;

                EFI_HANDLE child = NULL;
                /* Try standard firmware BootPolicy first, then direct buffer/chainload fallback */
                EFI_STATUS st = gBS->LoadImage(TRUE, gImageHandle, fdp, NULL, 0, &child);
                if (st != EFI_SUCCESS || !child) {
                    st = gBS->LoadImage(FALSE, gImageHandle, fdp, NULL, 0, &child);
                }
                if (st != EFI_SUCCESS || !child) {
                    size_t elen = 0;
                    uint8_t *ebuf = read_file_from_vol(root, candidates[c], &elen);
                    if (ebuf) {
                        st = gBS->LoadImage(FALSE, gImageHandle, fdp, ebuf, (UINTN)elen, &child);
                        efi_free(ebuf);
                    }
                }
                efi_free(fdp);
                if (st == EFI_SUCCESS && child) {
                    root->Close(root);
                    efi_free(handles);
                    st = gBS->StartImage(child, NULL, NULL);
                    return st;
                }
            }
            root->Close(root);
        }
    }
    efi_free(handles);
    return 1;
}

static void parse_cfg(const uint8_t *txt, size_t len,
                      uint32_t *timeout_ms, uint32_t *fade_ms, uint32_t *fade_out_ms, int *def_side) {
    size_t i = 0;
    while (i < len) {
        while (i < len && (txt[i] == ' ' || txt[i] == '\t' || txt[i] == '\r' || txt[i] == '\n')) i++;
        if (i >= len) break;
        if (txt[i] == '#') {
            while (i < len && txt[i] != '\n') i++;
            continue;
        }
        size_t ks = i;
        while (i < len && txt[i] != '=' && txt[i] != '\n') i++;
        if (i >= len || txt[i] == '\n') { while (i < len && txt[i] != '\n') i++; continue; }
        size_t ke = i;
        while (ke > ks && (txt[ke - 1] == ' ' || txt[ke - 1] == '\t')) ke--;
        i++;
        while (i < len && (txt[i] == ' ' || txt[i] == '\t')) i++;
        size_t vs = i;
        while (i < len && txt[i] != '\r' && txt[i] != '\n' && txt[i] != '#') i++;
        size_t ve = i;
        while (ve > vs && (txt[ve - 1] == ' ' || txt[ve - 1] == '\t')) ve--;

        size_t klen = ke - ks;
        size_t vlen = ve - vs;
        const char *k = (const char *)(txt + ks);
        const char *v = (const char *)(txt + vs);

        if (klen == 7 && __builtin_memcmp(k, "timeout", 7) == 0) {
            uint32_t secs = 0;
            for (size_t j = 0; j < vlen && v[j] >= '0' && v[j] <= '9'; j++) secs = secs * 10 + (uint32_t)(v[j] - '0');
            *timeout_ms = secs * 1000U;
        } else if (klen == 7 && __builtin_memcmp(k, "fade_ms", 7) == 0) {
            uint32_t ms = 0;
            for (size_t j = 0; j < vlen && v[j] >= '0' && v[j] <= '9'; j++) ms = ms * 10 + (uint32_t)(v[j] - '0');
            if (ms <= 1000) *fade_ms = ms;
        } else if (klen == 11 && __builtin_memcmp(k, "fade_out_ms", 11) == 0) {
            uint32_t ms = 0;
            for (size_t j = 0; j < vlen && v[j] >= '0' && v[j] <= '9'; j++) ms = ms * 10 + (uint32_t)(v[j] - '0');
            if (ms <= 2000) *fade_out_ms = ms;
        } else if (klen == 7 && __builtin_memcmp(k, "default", 7) == 0) {
            if (vlen == 4 && __builtin_memcmp(v, "left", 4) == 0) *def_side = 0;
            else if (vlen == 5 && __builtin_memcmp(v, "right", 5) == 0) *def_side = 1;
        }
    }
}

typedef struct {
    uint32_t buf_idx;
    uint32_t fb_idx;
    uint32_t len;
} gm4x_span_t;

static gm4x_span_t *build_diff_spans(const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *a,
                                     const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *b,
                                     UINT32 sw, UINT32 sh, UINT32 pps,
                                     int threshold, size_t *out_count) {
    size_t count = 0;
    for (UINT32 y = 0; y < sh; y++) {
        const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *pa = a + (size_t)y * sw;
        const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *pb = b + (size_t)y * sw;
        UINT32 x = 0;
        while (x < sw) {
            int dr = (int)pa[x].Red   - (int)pb[x].Red;   if (dr < 0) dr = -dr;
            int dg = (int)pa[x].Green - (int)pb[x].Green; if (dg < 0) dg = -dg;
            int db = (int)pa[x].Blue  - (int)pb[x].Blue;  if (db < 0) db = -db;
            if (dr + dg + db > threshold) {
                count++;
                x++;
                while (x < sw) {
                    dr = (int)pa[x].Red   - (int)pb[x].Red;   if (dr < 0) dr = -dr;
                    dg = (int)pa[x].Green - (int)pb[x].Green; if (dg < 0) dg = -dg;
                    db = (int)pa[x].Blue  - (int)pb[x].Blue;  if (db < 0) db = -db;
                    if (dr + dg + db <= threshold) break;
                    x++;
                }
            } else {
                x++;
            }
        }
    }
    if (count == 0) { *out_count = 0; return NULL; }

    gm4x_span_t *spans = (gm4x_span_t *)efi_alloc(count * sizeof(gm4x_span_t));
    if (!spans) { *out_count = 0; return NULL; }

    size_t idx = 0;
    for (UINT32 y = 0; y < sh; y++) {
        const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *pa = a + (size_t)y * sw;
        const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *pb = b + (size_t)y * sw;
        UINT32 x = 0;
        while (x < sw) {
            int dr = (int)pa[x].Red   - (int)pb[x].Red;   if (dr < 0) dr = -dr;
            int dg = (int)pa[x].Green - (int)pb[x].Green; if (dg < 0) dg = -dg;
            int db = (int)pa[x].Blue  - (int)pb[x].Blue;  if (db < 0) db = -db;
            if (dr + dg + db > threshold) {
                UINT32 start = x;
                x++;
                while (x < sw) {
                    dr = (int)pa[x].Red   - (int)pb[x].Red;   if (dr < 0) dr = -dr;
                    dg = (int)pa[x].Green - (int)pb[x].Green; if (dg < 0) dg = -dg;
                    db = (int)pa[x].Blue  - (int)pb[x].Blue;  if (db < 0) db = -db;
                    if (dr + dg + db <= threshold) break;
                    x++;
                }
                spans[idx].buf_idx = (uint32_t)((size_t)y * sw + start);
                spans[idx].fb_idx  = (uint32_t)((size_t)y * pps + start);
                spans[idx].len     = (uint32_t)(x - start);
                idx++;
            } else {
                x++;
            }
        }
    }
    *out_count = count;
    return spans;
}

static void fade_to_black(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop,
                          const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *src,
                          EFI_GRAPHICS_OUTPUT_BLT_PIXEL *scratch,
                          UINT32 sw, UINT32 sh, UINT32 pps,
                          int direct_fb, int is_rgb,
                          uint32_t fade_out_ms, uint64_t tsc_per_ms) {
    if (!gop || !src || fade_out_ms < 20) {
        fill_black_fast(gop, sw, sh);
        return;
    }

    uint64_t total_tsc = (uint64_t)fade_out_ms * tsc_per_ms;
    uint64_t t_start = read_tsc();
    uint32_t last_lvl = 256U;

    for (uint32_t iter = 0; iter < 120; iter++) {
        uint64_t dt = read_tsc() - t_start;
        if (dt >= total_tsc) break;

        uint32_t t = (uint32_t)((dt * 256ULL) / total_tsc);
        if (t > 256U) t = 256U;
        uint32_t ss = (t * t * (768U - 2U * t)) >> 16;
        uint32_t lvl = 256U - ss;

        if (lvl != last_lvl) {
            last_lvl = lvl;
            if (direct_fb && (sw & 1) == 0 && !is_rgb) {
                for (UINT32 y = 0; y < sh; y++) {
                    volatile uint64_t *row_fb64 = (volatile uint64_t *)((volatile uint32_t *)(uintptr_t)gop->Mode->FrameBufferBase + (size_t)y * pps);
                    const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *row_s = src + (size_t)y * sw;
                    for (UINT32 x = 0; x < sw; x += 2) {
                        EFI_GRAPHICS_OUTPUT_BLT_PIXEL p0 = row_s[x];
                        EFI_GRAPHICS_OUTPUT_BLT_PIXEL p1 = row_s[x + 1];
                        uint32_t c0 = ((lvl * p0.Blue) >> 8) | (((lvl * p0.Green) >> 8) << 8) | (((lvl * p0.Red) >> 8) << 16);
                        uint32_t c1 = ((lvl * p1.Blue) >> 8) | (((lvl * p1.Green) >> 8) << 8) | (((lvl * p1.Red) >> 8) << 16);
                        row_fb64[x >> 1] = ((uint64_t)c1 << 32) | c0;
                    }
                }
            } else if (direct_fb) {
                for (UINT32 y = 0; y < sh; y++) {
                    volatile uint32_t *row_fb = (volatile uint32_t *)(uintptr_t)gop->Mode->FrameBufferBase + (size_t)y * pps;
                    const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *row_s = src + (size_t)y * sw;
                    for (UINT32 x = 0; x < sw; x++) {
                        uint8_t r = (uint8_t)((lvl * row_s[x].Red)   >> 8);
                        uint8_t g = (uint8_t)((lvl * row_s[x].Green) >> 8);
                        uint8_t b = (uint8_t)((lvl * row_s[x].Blue)  >> 8);
                        row_fb[x] = pack_pixel(r, g, b, is_rgb);
                    }
                }
            } else if (scratch) {
                size_t total = (size_t)sw * sh;
                for (size_t i = 0; i < total; i++) {
                    scratch[i].Red      = (uint8_t)((lvl * src[i].Red)   >> 8);
                    scratch[i].Green    = (uint8_t)((lvl * src[i].Green) >> 8);
                    scratch[i].Blue     = (uint8_t)((lvl * src[i].Blue)  >> 8);
                    scratch[i].Reserved = 0;
                }
                gop->Blt(gop, scratch, EfiBltBufferToVideo, 0, 0, 0, 0, sw, sh, (UINTN)sw * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
            }
        }
        gBS->Stall(8000);
    }

    fill_black_fast(gop, sw, sh);
}

static UINT32 pick_exact_gop_mode(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop, UINT32 target_w, UINT32 target_h) {
    UINT32 best_mode = gop->Mode->Mode;
    uint64_t best_score = 0;
    for (UINT32 m = 0; m < gop->Mode->MaxMode; m++) {
        EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info = NULL;
        UINTN sz = 0;
        if (gop->QueryMode(gop, m, &sz, &info) != EFI_SUCCESS || !info) continue;
        if (info->PixelFormat <= PixelBltOnly) {
            uint64_t score = (uint64_t)info->HorizontalResolution * info->VerticalResolution;
            if (info->HorizontalResolution == target_w && info->VerticalResolution == target_h) {
                score += 1000000000ULL;
            }
            if (info->PixelFormat == PixelBlueGreenRedReserved8BitPerColor ||
                info->PixelFormat == PixelRedGreenBlueReserved8BitPerColor) {
                score += 100000ULL;
            } else if (info->PixelFormat != PixelBltOnly) {
                score += 10000ULL;
            }
            if (score > best_score) {
                best_score = score;
                best_mode = m;
            }
        }
        efi_free(info);
    }
    return best_mode;
}

static int poll_key(EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL *conin_ex,
                    EFI_SIMPLE_TEXT_INPUT_PROTOCOL *conin,
                    EFI_INPUT_KEY *out_key) {
    out_key->ScanCode = 0;
    out_key->UnicodeChar = 0;
    if (conin_ex && conin_ex->ReadKeyStrokeEx) {
        EFI_KEY_DATA kd = {{0, 0}, {0, 0}};
        if (conin_ex->ReadKeyStrokeEx(conin_ex, &kd) == EFI_SUCCESS) {
            *out_key = kd.Key;
            return 1;
        }
    }
    if (conin && conin->ReadKeyStroke) {
        if (conin->ReadKeyStroke(conin, out_key) == EFI_SUCCESS) {
            return 1;
        }
    }
    return 0;
}

static uint64_t calibrate_tsc_per_ms(void) {
    /* Take minimum of 3 x 2ms stalls so firmware SMI interrupts cannot skew timing */
    uint64_t best_delta = ~0ULL;
    for (int i = 0; i < 3; i++) {
        uint64_t t0 = read_tsc();
        gBS->Stall(2000);
        uint64_t t1 = read_tsc();
        if (t1 > t0) {
            uint64_t d = t1 - t0;
            if (d < best_delta) best_delta = d;
        }
    }
    if (best_delta == ~0ULL || best_delta < 2000ULL) return 2000000ULL;
    return best_delta / 2ULL;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
    gImageHandle = ImageHandle;
    gBS = SystemTable->BootServices;
    gBS->SetWatchdogTimer(0, 0, 0, NULL);

    EFI_LOADED_IMAGE_PROTOCOL *loaded = NULL;
    gBS->HandleProtocol(ImageHandle, &gLoadedImageGuid, (void **)&loaded);

    CHAR16 *fed_candidates[] = {
        L"\\EFI\\fedora\\grubx64.efi",
        L"\\EFI\\fedora\\shimx64.efi",
        L"\\EFI\\ubuntu\\grubx64.efi",
        L"\\EFI\\arch\\grubx64.efi",
        L"\\EFI\\systemd\\systemd-bootx64.efi"
    };
    CHAR16 *win_candidates[] = {
        L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi"
    };

    EFI_SIMPLE_TEXT_INPUT_PROTOCOL *conin = SystemTable->ConIn;
    EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL *conin_ex = NULL;
    if (SystemTable->ConsoleInHandle) {
        gBS->HandleProtocol(SystemTable->ConsoleInHandle, &gTextInputExGuid, (void **)&conin_ex);
    }

    /* Drain stale POST keys BEFORE drawing the selector screen — never discard keys after display! */
    {
        EFI_INPUT_KEY dummy = {0, 0};
        for (int k = 0; k < 16 && poll_key(conin_ex, conin, &dummy); k++) {}
    }

    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = NULL;
    if (gBS->LocateProtocol(&gGopGuid, NULL, (void **)&gop) != EFI_SUCCESS || !gop || !gop->Mode) {
        if (loaded) launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
        return 1;
    }

    if (!loaded) {
        if (gBS->HandleProtocol(ImageHandle, &gLoadedImageGuid, (void **)&loaded) != EFI_SUCCESS || !loaded) {
            return 1;
        }
    }
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *self_fs = NULL;
    EFI_FILE_PROTOCOL *root = NULL;
    if (gBS->HandleProtocol(loaded->DeviceHandle, &gFsGuid, (void **)&self_fs) != EFI_SUCCESS || !self_fs ||
        self_fs->OpenVolume(self_fs, &root) != EFI_SUCCESS || !root) {
        launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
        return 1;
    }

    uint32_t timeout_ms = 5000;
    uint32_t fade_ms = 110;
    uint32_t fade_out_ms = 260;
    int selected = 1; /* 0 = Left (Car-1 / Windows), 1 = Right (Car-2 / Fedora, Default) */

    size_t cfg_len = 0;
    uint8_t *cfg = read_file_from_vol(root, L"\\EFI\\GrubM4X\\grubm4x.cfg", &cfg_len);
    if (cfg) {
        parse_cfg(cfg, cfg_len, &timeout_ms, &fade_ms, &fade_out_ms, &selected);
        efi_free(cfg);
    }

    CHAR16 *first_png  = (selected == 1) ? L"\\EFI\\GrubM4X\\Car-2.png"  : L"\\EFI\\GrubM4X\\Car-1.png";
    CHAR16 *first_raw  = (selected == 1) ? L"\\EFI\\GrubM4X\\Car-2.gm4x" : L"\\EFI\\GrubM4X\\Car-1.gm4x";
    CHAR16 *second_png = (selected == 1) ? L"\\EFI\\GrubM4X\\Car-1.png"  : L"\\EFI\\GrubM4X\\Car-2.png";
    CHAR16 *second_raw = (selected == 1) ? L"\\EFI\\GrubM4X\\Car-1.gm4x" : L"\\EFI\\GrubM4X\\Car-2.gm4x";

    /* Determine exact image dimensions (fast via .gm4x header if present, else decode .png) */
    UINT32 img_w = 0, img_h = 0;
    gm4x_image_t first_img = {0};
    int have_first_img = 0;
    if (load_raw_header_dims(root, first_raw, first_png, &img_w, &img_h) != 0) {
        if (decode_png_from_vol(root, first_png, &first_img) != 0 || !first_img.rgba) {
            root->Close(root);
            launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
            return 1;
        }
        img_w = first_img.width;
        img_h = first_img.height;
        have_first_img = 1;
    }

    /* Switch GOP to EXACT image resolution (e.g. 1920x1080) */
    UINT32 exact_mode = pick_exact_gop_mode(gop, img_w, img_h);
    if (exact_mode != gop->Mode->Mode) {
        gop->SetMode(gop, exact_mode);
    }

    UINT32 sw = gop->Mode->Info->HorizontalResolution;
    UINT32 sh = gop->Mode->Info->VerticalResolution;
    UINT32 pps = gop->Mode->Info->PixelsPerScanLine;

    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *first_buf = NULL;
    if (!have_first_img) {
        first_buf = try_load_raw_frame(root, first_raw, first_png, sw, sh);
    }
    if (!first_buf) {
        if (!have_first_img) {
            if (decode_png_from_vol(root, first_png, &first_img) != 0 || !first_img.rgba) {
                root->Close(root);
                launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
                return 1;
            }
        }
        first_buf = image_to_gop(&first_img, sw, sh);
        efi_free(first_img.rgba);
    }
    if (!first_buf) {
        root->Close(root);
        launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
        return 1;
    }
    blit_full_fast(gop, first_buf, sw, sh);

    /* Load second frame cleanly (~15ms via .gm4x cache, else .png) */
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *second_buf = try_load_raw_frame(root, second_raw, second_png, sw, sh);
    if (!second_buf) {
        gm4x_image_t second_img = {0};
        if (decode_png_from_vol(root, second_png, &second_img) == 0 && second_img.rgba) {
            second_buf = image_to_gop(&second_img, sw, sh);
            efi_free(second_img.rgba);
        }
    }
    root->Close(root);

    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *buf_left  = (selected == 0) ? first_buf : second_buf;
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *buf_right = (selected == 1) ? first_buf : second_buf;
    if (!buf_left) buf_left = first_buf;
    if (!buf_right) buf_right = first_buf;

    /* Calibrate RDTSC (min of 3 x 2ms stalls to reject SMI spikes) */
    uint64_t tsc_per_ms = calibrate_tsc_per_ms();

    int is_rgb = 0;
    int direct_fb = check_direct_fb(gop, &is_rgb);
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)gop->Mode->FrameBufferBase;

    size_t n_fast_spans = 0;
    gm4x_span_t *fast_spans = NULL;
    int spans_built = 0;

    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *blt_scratch = NULL;
    if (!direct_fb) {
        blt_scratch = (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)efi_alloc((size_t)sw * sh * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
    }

    int timer_active = (timeout_ms > 0);
    int animating = 0;
    int start_pos = (selected == 1) ? 256 : 0;
    int cur_pos   = start_pos;
    int tgt_pos   = start_pos;
    uint64_t anim_t0 = 0;
    uint64_t fade_tsc = (uint64_t)fade_ms * tsc_per_ms;

    uint64_t idle_t0 = read_tsc();
    uint64_t timeout_tsc = (uint64_t)timeout_ms * tsc_per_ms;

    /* Direct 8ms polling loop — immune to Insyde WaitForKey event dropouts */
    for (;;) {
        EFI_INPUT_KEY key = {0, 0};
        while (poll_key(conin_ex, conin, &key)) {
            if (key.ScanCode == 0x04 /* LEFT */) {
                timer_active = 0;
                if (selected != 0) {
                    if (!spans_built && direct_fb && buf_left != buf_right) {
                        fast_spans = build_diff_spans(buf_left, buf_right, sw, sh, pps, 14, &n_fast_spans);
                        spans_built = 1;
                    }
                    selected = 0;
                    start_pos = cur_pos;
                    tgt_pos = 0;
                    anim_t0 = read_tsc();
                    animating = (fade_ms >= 15 && buf_left != buf_right) ? 1 : 2;
                }
            } else if (key.ScanCode == 0x03 /* RIGHT */) {
                timer_active = 0;
                if (selected != 1) {
                    if (!spans_built && direct_fb && buf_left != buf_right) {
                        fast_spans = build_diff_spans(buf_left, buf_right, sw, sh, pps, 14, &n_fast_spans);
                        spans_built = 1;
                    }
                    selected = 1;
                    start_pos = cur_pos;
                    tgt_pos = 256;
                    anim_t0 = read_tsc();
                    animating = (fade_ms >= 15 && buf_left != buf_right) ? 1 : 2;
                }
            } else if (key.UnicodeChar == L'\r' || key.UnicodeChar == L'\n') {
                goto boot_selected;
            } else if (key.ScanCode != 0 || key.UnicodeChar != 0) {
                timer_active = 0;
            }
        }

        if (animating) {
            uint64_t dt = read_tsc() - anim_t0;
            if (animating == 2 || fade_tsc == 0 || dt >= fade_tsc) {
                cur_pos = tgt_pos;
                animating = 0;
                const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *dst_buf = (tgt_pos == 0) ? buf_left : buf_right;
                blit_full_fast(gop, dst_buf, sw, sh);
            } else {
                uint32_t t = (uint32_t)((dt * 256ULL) / fade_tsc);
                if (t > 256) t = 256;
                uint32_t inv = 256U - t;
                uint32_t ease = 256U - ((inv * inv) >> 8);
                int new_pos = start_pos + (((tgt_pos - start_pos) * (int)ease) >> 8);
                if (new_pos != cur_pos) {
                    cur_pos = new_pos;
                    uint32_t a = (uint32_t)cur_pos;
                    uint32_t ia = 256U - a;
                    if (direct_fb && fast_spans) {
                        for (size_t s = 0; s < n_fast_spans; s++) {
                            uint32_t bi = fast_spans[s].buf_idx;
                            uint32_t fi = fast_spans[s].fb_idx;
                            uint32_t len = fast_spans[s].len;
                            for (uint32_t k = 0; k < len; k++) {
                                EFI_GRAPHICS_OUTPUT_BLT_PIXEL p0 = buf_left[bi + k];
                                EFI_GRAPHICS_OUTPUT_BLT_PIXEL p1 = buf_right[bi + k];
                                uint8_t r = (uint8_t)((ia * p0.Red   + a * p1.Red)   >> 8);
                                uint8_t g = (uint8_t)((ia * p0.Green + a * p1.Green) >> 8);
                                uint8_t b = (uint8_t)((ia * p0.Blue  + a * p1.Blue)  >> 8);
                                fb[fi + k] = pack_pixel(r, g, b, is_rgb);
                            }
                        }
                    } else if (blt_scratch) {
                        size_t total = (size_t)sw * sh;
                        for (size_t i = 0; i < total; i++) {
                            blt_scratch[i].Red      = (uint8_t)((ia * buf_left[i].Red   + a * buf_right[i].Red)   >> 8);
                            blt_scratch[i].Green    = (uint8_t)((ia * buf_left[i].Green + a * buf_right[i].Green) >> 8);
                            blt_scratch[i].Blue     = (uint8_t)((ia * buf_left[i].Blue  + a * buf_right[i].Blue)  >> 8);
                            blt_scratch[i].Reserved = 0;
                        }
                        gop->Blt(gop, blt_scratch, EfiBltBufferToVideo, 0, 0, 0, 0, sw, sh, (UINTN)sw * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
                    }
                }
                gBS->Stall(4000);
                continue;
            }
        }

        if (timer_active && (read_tsc() - idle_t0) >= timeout_tsc) {
            goto boot_selected;
        }

        gBS->Stall(8000);
    }

boot_selected:
    {
        const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *chosen_buf = (selected == 0) ? buf_left : buf_right;
        if (animating && buf_left != buf_right) {
            blit_full_fast(gop, chosen_buf, sw, sh);
        }
        fade_to_black(gop, chosen_buf, blt_scratch, sw, sh, pps, direct_fb, is_rgb, fade_out_ms, tsc_per_ms);
    }

    if (fast_spans) efi_free(fast_spans);
    if (blt_scratch) efi_free(blt_scratch);
    if (buf_left && buf_left != first_buf) efi_free(buf_left);
    if (buf_right && buf_right != first_buf) efi_free(buf_right);
    efi_free(first_buf);

    if (selected == 0) {
        launch_efi_on_any_fs(loaded->DeviceHandle, win_candidates, 1);
        launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
    } else {
        launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
        launch_efi_on_any_fs(loaded->DeviceHandle, win_candidates, 1);
    }

    return 1;
}
