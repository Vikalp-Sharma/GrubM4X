/*
 * GrubM4X — Minimal Dual-Headlight UEFI Boot Selector
 * Left Arrow  (Car-1.png) -> Windows
 * Right Arrow (Car-2.png) -> Fedora Linux (Default)
 * Enter                   -> Boot selected OS cleanly (zero menu box, zero black terminal box)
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

typedef struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL EFI_SIMPLE_TEXT_INPUT_PROTOCOL;
struct _EFI_SIMPLE_TEXT_INPUT_PROTOCOL {
    EFI_STATUS (EFIAPI *Reset)(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *This, BOOLEAN ExtendedVerification);
    EFI_STATUS (EFIAPI *ReadKeyStroke)(EFI_SIMPLE_TEXT_INPUT_PROTOCOL *This, EFI_INPUT_KEY *Key);
    EFI_EVENT WaitForKey;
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
typedef enum { TimerCancel = 0, TimerPeriodic = 1, TimerRelative = 2 } EFI_TIMER_DELAY;

#define EVT_TIMER 0x80000000U

typedef struct {
    EFI_TABLE_HEADER Hdr;
    void *RaiseTPL;
    void *RestoreTPL;
    void *AllocatePages;
    void *FreePages;
    void *GetMemoryMap;
    EFI_STATUS (EFIAPI *AllocatePool)(EFI_MEMORY_TYPE PoolType, UINTN Size, void **Buffer);
    EFI_STATUS (EFIAPI *FreePool)(void *Buffer);
    EFI_STATUS (EFIAPI *CreateEvent)(UINT32 Type, UINTN NotifyTpl, void *NotifyFunction, void *NotifyContext, EFI_EVENT *Event);
    EFI_STATUS (EFIAPI *SetTimer)(EFI_EVENT Event, EFI_TIMER_DELAY Type, UINT64 TriggerTime);
    EFI_STATUS (EFIAPI *WaitForEvent)(UINTN NumberOfEvents, EFI_EVENT *Event, UINTN *Index);
    void *SignalEvent;
    EFI_STATUS (EFIAPI *CloseEvent)(EFI_EVENT Event);
    EFI_STATUS (EFIAPI *CheckEvent)(EFI_EVENT Event);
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

static UINTN wstrlen16(const CHAR16 *s) {
    UINTN n = 0;
    while (s[n]) n++;
    return n;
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

/* Cover-scale decoded RGBA image into GOP BGRA framebuffer pixel array */
static EFI_GRAPHICS_OUTPUT_BLT_PIXEL *scale_to_gop(const gm4x_image_t *img, UINT32 sw, UINT32 sh) {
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

    /* Aspect-preserving cover crop */
    uint64_t crop_w = iw, crop_h = ih;
    uint64_t off_x = 0, off_y = 0;
    if ((uint64_t)iw * sh > (uint64_t)sw * ih) {
        crop_w = ((uint64_t)sw * ih) / sh;
        off_x = (iw - crop_w) / 2;
    } else {
        crop_h = ((uint64_t)iw * sh) / sw;
        off_y = (ih - crop_h) / 2;
    }

    uint32_t *map_x = (uint32_t *)efi_alloc((size_t)sw * sizeof(uint32_t));
    if (!map_x) { efi_free(dst); return NULL; }
    for (UINT32 x = 0; x < sw; x++) {
        map_x[x] = (uint32_t)(off_x + (((uint64_t)x * crop_w) / sw));
    }

    for (UINT32 y = 0; y < sh; y++) {
        uint32_t sy = (uint32_t)(off_y + (((uint64_t)y * crop_h) / sh));
        const uint8_t *row = img->rgba + ((size_t)sy * iw) * 4;
        EFI_GRAPHICS_OUTPUT_BLT_PIXEL *out = dst + (size_t)y * sw;
        for (UINT32 x = 0; x < sw; x++) {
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

static EFI_GRAPHICS_OUTPUT_BLT_PIXEL *load_car_frame(EFI_FILE_PROTOCOL *vol, CHAR16 *path, UINT32 sw, UINT32 sh) {
    size_t len = 0;
    uint8_t *file_buf = read_file_from_vol(vol, path, &len);
    if (!file_buf) return NULL;
    gm4x_image_t img = {0};
    int rc = gm4x_decode_png(file_buf, len, efi_alloc, efi_free, &img);
    efi_free(file_buf);
    if (rc != 0 || !img.rgba) return NULL;
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *gop_buf = scale_to_gop(&img, sw, sh);
    efi_free(img.rgba);
    return gop_buf;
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
    UINTN prefix_len = base_len - 4; /* strip trailing END node */
    UINTN str_bytes = (wstrlen16(filepath) + 1) * sizeof(CHAR16);
    UINTN node_len = 4 + str_bytes;
    UINTN total = prefix_len + node_len + 4;

    UINT8 *buf = (UINT8 *)efi_alloc(total);
    if (!buf) return NULL;
    memcpy(buf, dev_dp, prefix_len);

    EFI_DEVICE_PATH_PROTOCOL *fnode = (EFI_DEVICE_PATH_PROTOCOL *)(buf + prefix_len);
    fnode->Type = 4;    /* Media Device Path */
    fnode->SubType = 4; /* File Path */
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

    /* Check self ESP handle first, then all other SimpleFileSystem handles */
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
                EFI_STATUS st = gBS->LoadImage(TRUE, gImageHandle, fdp, NULL, 0, &child);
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

static void parse_cfg(const uint8_t *txt, size_t len, uint32_t *timeout_ms, uint32_t *fade_ms, int *def_side) {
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
        i++; /* skip '=' */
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
        } else if (klen == 7 && __builtin_memcmp(k, "default", 7) == 0) {
            if (vlen == 4 && __builtin_memcmp(v, "left", 4) == 0) *def_side = 0;
            else if (vlen == 5 && __builtin_memcmp(v, "right", 5) == 0) *def_side = 1;
        }
    }
}

static void crossfade_frames(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop,
                             const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *from,
                             const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *to,
                             EFI_GRAPHICS_OUTPUT_BLT_PIXEL *scratch,
                             UINT32 sw, UINT32 sh,
                             UINT32 x0, UINT32 y0, UINT32 bw, UINT32 bh,
                             uint32_t fade_ms) {
    (void)sh;
    if (!gop || !from || !to || !scratch || bw == 0 || bh == 0) return;

    if (fade_ms < 20) {
        gop->Blt(gop, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)to, EfiBltBufferToVideo, x0, y0, x0, y0, bw, bh, (UINTN)sw * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
        return;
    }

    const uint32_t steps = 10;
    UINTN step_us = ((UINTN)fade_ms * 1000U) / steps;
    for (uint32_t s = 1; s < steps; s++) {
        /* Smoothstep alpha fixed-point 0..256 */
        uint32_t t = (s * 256U) / steps;
        uint32_t a = (t * t * (768U - 2U * t)) >> 16;
        uint32_t ia = 256U - a;
        for (UINT32 y = 0; y < bh; y++) {
            const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *p0 = from + (size_t)(y0 + y) * sw + x0;
            const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *p1 = to + (size_t)(y0 + y) * sw + x0;
            EFI_GRAPHICS_OUTPUT_BLT_PIXEL *out = scratch + (size_t)y * bw;
            for (UINT32 x = 0; x < bw; x++) {
                out[x].Blue  = (UINT8)((ia * p0[x].Blue  + a * p1[x].Blue)  >> 8);
                out[x].Green = (UINT8)((ia * p0[x].Green + a * p1[x].Green) >> 8);
                out[x].Red   = (UINT8)((ia * p0[x].Red   + a * p1[x].Red)   >> 8);
                out[x].Reserved = 0;
            }
        }
        gop->Blt(gop, scratch, EfiBltBufferToVideo, 0, 0, x0, y0, bw, bh, (UINTN)bw * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
        gBS->Stall(step_us);
    }
    gop->Blt(gop, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)to, EfiBltBufferToVideo, x0, y0, x0, y0, bw, bh, (UINTN)sw * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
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

    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = NULL;
    if (gBS->LocateProtocol(&gGopGuid, NULL, (void **)&gop) != EFI_SUCCESS || !gop || !gop->Mode) {
        if (loaded) launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
        return 1;
    }

    /* Pick best GOP mode: prefer 1920x1080, otherwise highest resolution */
    UINT32 best_mode = gop->Mode->Mode;
    UINT64 best_score = 0;
    for (UINT32 m = 0; m < gop->Mode->MaxMode; m++) {
        EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info = NULL;
        UINTN sz = 0;
        if (gop->QueryMode(gop, m, &sz, &info) != EFI_SUCCESS || !info) continue;
        if (info->PixelFormat <= PixelBltOnly) {
            UINT64 score = (UINT64)info->HorizontalResolution * info->VerticalResolution;
            if (info->HorizontalResolution == 1920 && info->VerticalResolution == 1080) {
                score += 100000000ULL;
            }
            if (info->PixelFormat != PixelBltOnly) score += 1000ULL;
            if (score > best_score) {
                best_score = score;
                best_mode = m;
            }
        }
        efi_free(info);
    }
    if (best_mode != gop->Mode->Mode) {
        gop->SetMode(gop, best_mode);
    }

    UINT32 sw = gop->Mode->Info->HorizontalResolution;
    UINT32 sh = gop->Mode->Info->VerticalResolution;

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

    uint32_t timeout_ms = 6000; /* 6s silent default timeout; canceled on any arrow press */
    uint32_t fade_ms = 180;
    int selected = 1; /* 0 = Left (Car-1 / Windows), 1 = Right (Car-2 / Fedora, Default) */

    size_t cfg_len = 0;
    uint8_t *cfg = read_file_from_vol(root, L"\\EFI\\GrubM4X\\grubm4x.cfg", &cfg_len);
    if (cfg) {
        parse_cfg(cfg, cfg_len, &timeout_ms, &fade_ms, &selected);
        efi_free(cfg);
    }

    /* Decode default image FIRST so it hits screen immediately without black pause */
    CHAR16 *first_path  = (selected == 1) ? L"\\EFI\\GrubM4X\\Car-2.png" : L"\\EFI\\GrubM4X\\Car-1.png";
    CHAR16 *second_path = (selected == 1) ? L"\\EFI\\GrubM4X\\Car-1.png" : L"\\EFI\\GrubM4X\\Car-2.png";

    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *first_buf = load_car_frame(root, first_path, sw, sh);
    if (!first_buf) {
        root->Close(root);
        launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
        return 1;
    }
    gop->Blt(gop, first_buf, EfiBltBufferToVideo, 0, 0, 0, 0, sw, sh, (UINTN)sw * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));

    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *second_buf = load_car_frame(root, second_path, sw, sh);
    root->Close(root);

    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *buf_left  = (selected == 0) ? first_buf : second_buf;
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *buf_right = (selected == 1) ? first_buf : second_buf;
    if (!buf_left) buf_left = first_buf;
    if (!buf_right) buf_right = first_buf;

    /* Compute tight dirty bbox where Car-1 and Car-2 differ for ultra-fast smooth crossfade */
    UINT32 x0 = 0, y0 = 0, x1 = sw ? sw - 1 : 0, y1 = sh ? sh - 1 : 0;
    if (buf_left != buf_right) {
        UINT32 minx = sw, miny = sh, maxx = 0, maxy = 0;
        for (UINT32 y = 0; y < sh; y++) {
            const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *a = buf_left + (size_t)y * sw;
            const EFI_GRAPHICS_OUTPUT_BLT_PIXEL *b = buf_right + (size_t)y * sw;
            for (UINT32 x = 0; x < sw; x++) {
                int dr = (int)a[x].Red   - (int)b[x].Red;   if (dr < 0) dr = -dr;
                int dg = (int)a[x].Green - (int)b[x].Green; if (dg < 0) dg = -dg;
                int db = (int)a[x].Blue  - (int)b[x].Blue;  if (db < 0) db = -db;
                if (dr + dg + db > 4) {
                    if (x < minx) minx = x;
                    if (x > maxx) maxx = x;
                    if (y < miny) miny = y;
                    if (y > maxy) maxy = y;
                }
            }
        }
        if (maxx >= minx && maxy >= miny) {
            x0 = minx; y0 = miny; x1 = maxx; y1 = maxy;
        }
    }
    UINT32 bw = (x1 >= x0) ? (x1 - x0 + 1) : 1;
    UINT32 bh = (y1 >= y0) ? (y1 - y0 + 1) : 1;
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *fade_scratch = (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)efi_alloc((size_t)bw * bh * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));

    EFI_SIMPLE_TEXT_INPUT_PROTOCOL *conin = SystemTable->ConIn;
    if (conin && conin->Reset) conin->Reset(conin, FALSE);
    EFI_EVENT timer_ev = NULL;
    int timer_active = (timeout_ms > 0);
    if (gBS->CreateEvent(EVT_TIMER, 0, NULL, NULL, &timer_ev) == EFI_SUCCESS && timer_ev) {
        gBS->SetTimer(timer_ev, TimerPeriodic, 100000ULL /* 10ms */);
    }

    uint32_t elapsed_ms = 0;
    for (;;) {
        EFI_INPUT_KEY key = {0, 0};
        if (conin && conin->ReadKeyStroke(conin, &key) == EFI_SUCCESS) {
            if (key.ScanCode == 0x04 /* LEFT */) {
                timer_active = 0;
                if (selected != 0) {
                    crossfade_frames(gop, buf_right, buf_left, fade_scratch, sw, sh, x0, y0, bw, bh, fade_ms);
                    selected = 0;
                }
                continue;
            } else if (key.ScanCode == 0x03 /* RIGHT */) {
                timer_active = 0;
                if (selected != 1) {
                    crossfade_frames(gop, buf_left, buf_right, fade_scratch, sw, sh, x0, y0, bw, bh, fade_ms);
                    selected = 1;
                }
                continue;
            } else if (key.UnicodeChar == L'\r' || key.UnicodeChar == L'\n') {
                break;
            } else if (key.ScanCode != 0 || key.UnicodeChar != 0) {
                /* Any other key cancels silent auto-boot timeout cleanly */
                timer_active = 0;
                continue;
            }
        }

        if (timer_ev && conin && conin->WaitForKey) {
            EFI_EVENT events[2] = { conin->WaitForKey, timer_ev };
            UINTN idx = 0;
            gBS->WaitForEvent(2, events, &idx);
            if (idx == 1 && timer_active) {
                elapsed_ms += 10;
                if (elapsed_ms >= timeout_ms) {
                    break;
                }
            }
        } else {
            gBS->Stall(10000);
            if (timer_active) {
                elapsed_ms += 10;
                if (elapsed_ms >= timeout_ms) break;
            }
        }
    }

    if (timer_ev) gBS->CloseEvent(timer_ev);
    if (fade_scratch) efi_free(fade_scratch);
    if (buf_left && buf_left != first_buf) efi_free(buf_left);
    if (buf_right && buf_right != first_buf) efi_free(buf_right);
    efi_free(first_buf);

    /* Try target OS first, fall back to the other if absent */
    CHAR16 *win_candidates[] = {
        L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi"
    };

    if (selected == 0) {
        launch_efi_on_any_fs(loaded->DeviceHandle, win_candidates, 1);
    } else {
        launch_efi_on_any_fs(loaded->DeviceHandle, fed_candidates, 5);
    }

    /* Fallback: if chosen EFI failed to start, return control cleanly to firmware */
    return 1;
}
