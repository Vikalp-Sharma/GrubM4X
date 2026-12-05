#ifndef GRUBM4X_PNG_DECODE_H
#define GRUBM4X_PNG_DECODE_H

#include <stdint.h>
#include <stddef.h>

typedef void *(*gm4x_alloc_fn)(size_t size);
typedef void (*gm4x_free_fn)(void *ptr);

typedef struct {
    uint32_t width;
    uint32_t height;
    uint8_t *rgba; /* width * height * 4 bytes (R, G, B, A) */
} gm4x_image_t;

static inline uint32_t gm4x_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

typedef struct {
    const uint8_t *src;
    size_t len;
    size_t pos;
    uint32_t bitbuf;
    int bitcnt;
} gm4x_bitstream_t;

static inline void gm4x_bs_fill(gm4x_bitstream_t *bs, int n) {
    while (bs->bitcnt < n && bs->pos < bs->len) {
        bs->bitbuf |= ((uint32_t)bs->src[bs->pos++]) << bs->bitcnt;
        bs->bitcnt += 8;
    }
}

static inline uint32_t gm4x_bs_read(gm4x_bitstream_t *bs, int n) {
    if (n == 0) return 0;
    gm4x_bs_fill(bs, n);
    uint32_t val = bs->bitbuf & ((1U << n) - 1U);
    bs->bitbuf >>= n;
    bs->bitcnt -= n;
    return val;
}

static inline void gm4x_bs_align(gm4x_bitstream_t *bs) {
    int drop = bs->bitcnt & 7;
    bs->bitbuf >>= drop;
    bs->bitcnt -= drop;
}

#define GM4X_FAST_BITS 10
#define GM4X_FAST_SIZE (1 << GM4X_FAST_BITS)

typedef struct {
    uint16_t count[16];
    uint16_t symbol[288];
    uint16_t fast[GM4X_FAST_SIZE]; /* (len << 9) | sym, or 0 if > GM4X_FAST_BITS */
} gm4x_huff_t;

static int gm4x_build_huff(gm4x_huff_t *h, const uint8_t *lengths, int num_syms) {
    uint16_t offs[16];
    for (int i = 0; i < 16; i++) h->count[i] = 0;
    for (int i = 0; i < num_syms; i++) {
        if (lengths[i] > 15) return -1;
        h->count[lengths[i]]++;
    }
    h->count[0] = 0;

    uint16_t next_code[16];
    uint16_t code = 0;
    uint16_t total = 0;
    for (int bits = 1; bits <= 15; bits++) {
        offs[bits] = total;
        total = (uint16_t)(total + h->count[bits]);
        code = (uint16_t)((code + h->count[bits - 1]) << 1);
        next_code[bits] = code;
    }

    for (int i = 0; i < GM4X_FAST_SIZE; i++) h->fast[i] = 0;

    for (int i = 0; i < num_syms; i++) {
        uint8_t len = lengths[i];
        if (len != 0) {
            h->symbol[offs[len]++] = (uint16_t)i;
            uint16_t c = next_code[len]++;
            if (len <= GM4X_FAST_BITS) {
                /* Reverse bits of canonical code for LSB-first deflate stream lookup */
                uint16_t rev = 0;
                for (int b = 0; b < len; b++) {
                    rev = (uint16_t)((rev << 1) | ((c >> b) & 1));
                }
                uint16_t entry = (uint16_t)(((uint16_t)len << 9) | (uint16_t)i);
                uint16_t step = (uint16_t)(1U << len);
                for (uint16_t fill = rev; fill < GM4X_FAST_SIZE; fill = (uint16_t)(fill + step)) {
                    h->fast[fill] = entry;
                }
            }
        }
    }
    return 0;
}

static inline int gm4x_decode_sym(gm4x_bitstream_t *bs, const gm4x_huff_t *h) {
    gm4x_bs_fill(bs, 16);
    uint16_t f = h->fast[bs->bitbuf & (GM4X_FAST_SIZE - 1U)];
    if (f != 0) {
        int len = f >> 9;
        if (bs->bitcnt >= len) {
            bs->bitbuf >>= len;
            bs->bitcnt -= len;
            return f & 0x1FF;
        }
    }

    int code = 0;
    int first = 0;
    int index = 0;
    for (int len = 1; len <= 15; len++) {
        code |= (int)gm4x_bs_read(bs, 1);
        int count = h->count[len];
        if (code - count < first) {
            return h->symbol[index + (code - first)];
        }
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static int gm4x_inflate(const uint8_t *in, size_t in_len, uint8_t *out, size_t out_cap, size_t *out_len) {
    static const uint16_t len_base[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const uint8_t len_extra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const uint16_t dist_base[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
    };
    static const uint8_t dist_extra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };
    static const uint8_t cl_order[19] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };

    if (in_len < 6) return -1;
    uint8_t cmf = in[0];
    uint8_t flg = in[1];
    if ((cmf & 0x0F) != 8) return -1;
    if (((((uint32_t)cmf) << 8) | flg) % 31 != 0) return -1;
    size_t hdr = (flg & 0x20) ? 6 : 2;
    if (in_len <= hdr) return -1;

    gm4x_bitstream_t bs = { in + hdr, in_len - hdr, 0, 0, 0 };
    size_t op = 0;

    int bfinal = 0;
    while (!bfinal) {
        bfinal = (int)gm4x_bs_read(&bs, 1);
        int btype = (int)gm4x_bs_read(&bs, 2);

        if (btype == 0) {
            gm4x_bs_align(&bs);
            if (bs.pos + 4 > bs.len) return -1;
            uint16_t len = (uint16_t)(bs.src[bs.pos] | (bs.src[bs.pos + 1] << 8));
            uint16_t nlen = (uint16_t)(bs.src[bs.pos + 2] | (bs.src[bs.pos + 3] << 8));
            bs.pos += 4;
            if ((uint16_t)(len ^ 0xFFFF) != nlen) return -1;
            if (bs.pos + len > bs.len || op + len > out_cap) return -1;
            for (uint16_t i = 0; i < len; i++) out[op++] = bs.src[bs.pos++];
        } else if (btype == 1 || btype == 2) {
            gm4x_huff_t lit_h, dist_h;
            if (btype == 1) {
                uint8_t ll[288], dl[32];
                for (int i = 0; i <= 143; i++) ll[i] = 8;
                for (int i = 144; i <= 255; i++) ll[i] = 9;
                for (int i = 256; i <= 279; i++) ll[i] = 7;
                for (int i = 280; i <= 287; i++) ll[i] = 8;
                for (int i = 0; i < 32; i++) dl[i] = 5;
                gm4x_build_huff(&lit_h, ll, 288);
                gm4x_build_huff(&dist_h, dl, 32);
            } else {
                int hlit = (int)gm4x_bs_read(&bs, 5) + 257;
                int hdist = (int)gm4x_bs_read(&bs, 5) + 1;
                int hclen = (int)gm4x_bs_read(&bs, 4) + 4;
                if (hlit > 286 || hdist > 30) return -1;
                uint8_t cl_len[19];
                for (int i = 0; i < 19; i++) cl_len[i] = 0;
                for (int i = 0; i < hclen; i++) cl_len[cl_order[i]] = (uint8_t)gm4x_bs_read(&bs, 3);
                gm4x_huff_t cl_h;
                if (gm4x_build_huff(&cl_h, cl_len, 19) != 0) return -1;

                uint8_t lens[316];
                int n = hlit + hdist;
                int i = 0;
                while (i < n) {
                    int sym = gm4x_decode_sym(&bs, &cl_h);
                    if (sym < 0) return -1;
                    if (sym < 16) {
                        lens[i++] = (uint8_t)sym;
                    } else {
                        uint8_t rep_val = 0;
                        int rep_cnt = 0;
                        if (sym == 16) {
                            if (i == 0) return -1;
                            rep_val = lens[i - 1];
                            rep_cnt = 3 + (int)gm4x_bs_read(&bs, 2);
                        } else if (sym == 17) {
                            rep_cnt = 3 + (int)gm4x_bs_read(&bs, 3);
                        } else {
                            rep_cnt = 11 + (int)gm4x_bs_read(&bs, 7);
                        }
                        if (i + rep_cnt > n) return -1;
                        for (int k = 0; k < rep_cnt; k++) lens[i++] = rep_val;
                    }
                }
                if (gm4x_build_huff(&lit_h, lens, hlit) != 0) return -1;
                if (gm4x_build_huff(&dist_h, lens + hlit, hdist) != 0) return -1;
            }

            for (;;) {
                int sym = gm4x_decode_sym(&bs, &lit_h);
                if (sym < 0) return -1;
                if (sym < 256) {
                    if (op >= out_cap) return -1;
                    out[op++] = (uint8_t)sym;
                } else if (sym == 256) {
                    break;
                } else {
                    int lidx = sym - 257;
                    if (lidx >= 29) return -1;
                    uint32_t match_len = len_base[lidx] + gm4x_bs_read(&bs, len_extra[lidx]);
                    int dsym = gm4x_decode_sym(&bs, &dist_h);
                    if (dsym < 0 || dsym >= 30) return -1;
                    uint32_t dist = dist_base[dsym] + gm4x_bs_read(&bs, dist_extra[dsym]);
                    if (dist == 0 || dist > op || op + match_len > out_cap) return -1;
                    for (uint32_t k = 0; k < match_len; k++) {
                        out[op] = out[op - dist];
                        op++;
                    }
                }
            }
        } else {
            return -1;
        }
    }

    if (out_len) *out_len = op;
    return 0;
}

static inline uint8_t gm4x_paeth(uint8_t a, uint8_t b, uint8_t c) {
    int p = (int)a + (int)b - (int)c;
    int pa = p - (int)a; if (pa < 0) pa = -pa;
    int pb = p - (int)b; if (pb < 0) pb = -pb;
    int pc = p - (int)c; if (pc < 0) pc = -pc;
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

static int gm4x_decode_png(const uint8_t *file_buf, size_t file_len,
                           gm4x_alloc_fn alloc_fn, gm4x_free_fn free_fn,
                           gm4x_image_t *out_img) {
    static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    if (!file_buf || file_len < 33 || !alloc_fn || !free_fn || !out_img) return -1;
    for (int i = 0; i < 8; i++) {
        if (file_buf[i] != sig[i]) return -1;
    }

    uint32_t w = 0, h = 0;
    uint8_t depth = 0, ctype = 0, comp = 0, filt = 0, interlace = 0;
    int have_ihdr = 0;

    uint8_t palette[256 * 3];
    uint8_t pal_alpha[256];
    int palette_entries = 0;
    for (int i = 0; i < 256; i++) pal_alpha[i] = 255;

    size_t pos = 8;
    size_t total_idat = 0;
    while (pos + 12 <= file_len) {
        uint32_t clen = gm4x_be32(file_buf + pos);
        const uint8_t *ctag = file_buf + pos + 4;
        if (pos + 12ULL + clen > file_len) return -1;
        if (ctag[0] == 'I' && ctag[1] == 'D' && ctag[2] == 'A' && ctag[3] == 'T') {
            total_idat += clen;
        } else if (ctag[0] == 'I' && ctag[1] == 'E' && ctag[2] == 'N' && ctag[3] == 'D') {
            break;
        }
        pos += 12ULL + clen;
    }
    if (total_idat == 0) return -1;

    uint8_t *idat = (uint8_t *)alloc_fn(total_idat);
    if (!idat) return -1;
    size_t idat_off = 0;

    pos = 8;
    while (pos + 12 <= file_len) {
        uint32_t clen = gm4x_be32(file_buf + pos);
        const uint8_t *ctag = file_buf + pos + 4;
        const uint8_t *cdata = file_buf + pos + 8;
        if (pos + 12ULL + clen > file_len) { free_fn(idat); return -1; }
        if (ctag[0] == 'I' && ctag[1] == 'H' && ctag[2] == 'D' && ctag[3] == 'R') {
            if (clen < 13) { free_fn(idat); return -1; }
            w = gm4x_be32(cdata);
            h = gm4x_be32(cdata + 4);
            depth = cdata[8];
            ctype = cdata[9];
            comp = cdata[10];
            filt = cdata[11];
            interlace = cdata[12];
            have_ihdr = 1;
        } else if (ctag[0] == 'P' && ctag[1] == 'L' && ctag[2] == 'T' && ctag[3] == 'E') {
            palette_entries = (int)(clen / 3);
            if (palette_entries > 256) palette_entries = 256;
            for (int i = 0; i < palette_entries * 3; i++) palette[i] = cdata[i];
        } else if (ctag[0] == 't' && ctag[1] == 'R' && ctag[2] == 'N' && ctag[3] == 'S') {
            int n = (int)clen;
            if (n > 256) n = 256;
            for (int i = 0; i < n; i++) pal_alpha[i] = cdata[i];
        } else if (ctag[0] == 'I' && ctag[1] == 'D' && ctag[2] == 'A' && ctag[3] == 'T') {
            for (uint32_t i = 0; i < clen; i++) idat[idat_off++] = cdata[i];
        } else if (ctag[0] == 'I' && ctag[1] == 'E' && ctag[2] == 'N' && ctag[3] == 'D') {
            break;
        }
        pos += 12ULL + clen;
    }

    if (!have_ihdr || w == 0 || h == 0 || w > 8192 || h > 8192 ||
        depth != 8 || comp != 0 || filt != 0 || interlace != 0) {
        free_fn(idat);
        return -1;
    }

    uint32_t bpp = 0;
    if (ctype == 0) bpp = 1;
    else if (ctype == 2) bpp = 3;
    else if (ctype == 3) bpp = 1;
    else if (ctype == 4) bpp = 2;
    else if (ctype == 6) bpp = 4;
    else { free_fn(idat); return -1; }

    size_t stride = (size_t)w * bpp;
    size_t raw_size = (size_t)h * (1 + stride);
    uint8_t *raw = (uint8_t *)alloc_fn(raw_size);
    if (!raw) { free_fn(idat); return -1; }

    size_t inflated_len = 0;
    int inf_rc = gm4x_inflate(idat, idat_off, raw, raw_size, &inflated_len);
    free_fn(idat);
    if (inf_rc != 0 || inflated_len != raw_size) {
        free_fn(raw);
        return -1;
    }

    uint8_t *rgba = (uint8_t *)alloc_fn((size_t)w * h * 4);
    if (!rgba) { free_fn(raw); return -1; }

    uint8_t *prev_row = NULL;
    for (uint32_t y = 0; y < h; y++) {
        uint8_t *line = raw + (size_t)y * (1 + stride);
        uint8_t ftype = line[0];
        uint8_t *row = line + 1;
        for (size_t x = 0; x < stride; x++) {
            uint8_t a = (x >= bpp) ? row[x - bpp] : 0;
            uint8_t b = prev_row ? prev_row[x] : 0;
            uint8_t c = (prev_row && x >= bpp) ? prev_row[x - bpp] : 0;
            if (ftype == 1) row[x] = (uint8_t)(row[x] + a);
            else if (ftype == 2) row[x] = (uint8_t)(row[x] + b);
            else if (ftype == 3) row[x] = (uint8_t)(row[x] + (((uint16_t)a + (uint16_t)b) >> 1));
            else if (ftype == 4) row[x] = (uint8_t)(row[x] + gm4x_paeth(a, b, c));
            else if (ftype != 0) { free_fn(rgba); free_fn(raw); return -1; }
        }

        uint8_t *dst = rgba + (size_t)y * w * 4;
        if (ctype == 2) {
            for (uint32_t x = 0; x < w; x++) {
                dst[x * 4 + 0] = row[x * 3 + 0];
                dst[x * 4 + 1] = row[x * 3 + 1];
                dst[x * 4 + 2] = row[x * 3 + 2];
                dst[x * 4 + 3] = 255;
            }
        } else if (ctype == 6) {
            for (size_t i = 0; i < (size_t)w * 4; i++) dst[i] = row[i];
        } else if (ctype == 0) {
            for (uint32_t x = 0; x < w; x++) {
                dst[x * 4 + 0] = row[x];
                dst[x * 4 + 1] = row[x];
                dst[x * 4 + 2] = row[x];
                dst[x * 4 + 3] = 255;
            }
        } else if (ctype == 4) {
            for (uint32_t x = 0; x < w; x++) {
                dst[x * 4 + 0] = row[x * 2 + 0];
                dst[x * 4 + 1] = row[x * 2 + 0];
                dst[x * 4 + 2] = row[x * 2 + 0];
                dst[x * 4 + 3] = row[x * 2 + 1];
            }
        } else {
            for (uint32_t x = 0; x < w; x++) {
                uint8_t idx = row[x];
                if (idx < palette_entries) {
                    dst[x * 4 + 0] = palette[idx * 3 + 0];
                    dst[x * 4 + 1] = palette[idx * 3 + 1];
                    dst[x * 4 + 2] = palette[idx * 3 + 2];
                    dst[x * 4 + 3] = pal_alpha[idx];
                } else {
                    dst[x * 4 + 0] = dst[x * 4 + 1] = dst[x * 4 + 2] = 0;
                    dst[x * 4 + 3] = 255;
                }
            }
        }
        prev_row = row;
    }

    free_fn(raw);
    out_img->width = w;
    out_img->height = h;
    out_img->rgba = rgba;
    return 0;
}

#endif
