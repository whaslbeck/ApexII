#ifndef APEX_ROMINFO_H
#define APEX_ROMINFO_H

/*
 * WPC ROM metadata: OS version, game version string, checksum, hashes.
 * Shared between apexmeta (CLI) and apeximgui (GUI info panel).
 *
 * Include once from a .c/.cpp file that needs it.  All functions are
 * declared static inline to allow inclusion in multiple translation
 * units without linker conflicts.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ── WPC ROM layout constants ───────────────────────────────────────────*/
#define APEX_ROMINFO_CSUM_END 18u  /* 0xFFEE: 16-bit checksum  */
#define APEX_ROMINFO_DELTA_END 20u /* 0xFFEC: fixup/delta word */
#define APEX_ROMINFO_RESET_END 2u  /* 0xFFFE: 6809 reset vec   */
#define APEX_ROMINFO_DISABLE_DELTA 0x00FFu

/* ── Metadata result struct ─────────────────────────────────────────────*/
typedef struct {
    /* OS version (2 bytes before reset routine) */
    int os_valid;
    uint8_t os_major;
    uint8_t os_minor;
    uint32_t reset_addr;

    /* Game revision as the OS prints it ("REV. L-7", "REV. 9.4H"); the offset is
       that of the ROM byte(s) it is formatted from */
    char game_version[32];
    size_t game_version_offset;

    /* Game identity: name / number / date, reached via three consecutive far
       pointers in the system (prime) bank.  game_id_found is 0 if not located. */
    int game_id_found;
    uint16_t game_id_ptr_addr; /* system-bank CPU addr of the first (name) far ptr */
    char game_name[32];
    char game_number[8];
    char game_date[16];
    uint8_t game_name_bank;
    uint16_t game_name_addr;
    uint8_t game_number_bank;
    uint16_t game_number_addr;
    uint8_t game_date_bank;
    uint16_t game_date_addr;

    /* WPC checksum */
    uint16_t stored_csum;
    uint16_t computed_csum;
    uint16_t stored_delta;
    size_t csum_file_off;
    size_t delta_file_off;

    /* File hashes */
    uint32_t crc32_val;
    uint8_t sha1[20];
    uint8_t sha256[32];
} ApexRomInfo;

/* ── Internal: read/write helpers ──────────────────────────────────────*/
static inline uint16_t ari_r16(const uint8_t *p, size_t o) {
    return (uint16_t)(((uint16_t)p[o] << 8) | p[o + 1]);
}
static inline void ari_w16(uint8_t *p, size_t o, uint16_t v) {
    p[o] = (uint8_t)(v >> 8);
    p[o + 1] = (uint8_t)(v & 0xFF);
}
#define ARI_RB32(p)                                                                                \
    ((uint32_t)(p)[0] << 24 | (uint32_t)(p)[1] << 16 | (uint32_t)(p)[2] << 8 | (uint32_t)(p)[3])
#define ARI_WB32(p, v)                                                                             \
    do {                                                                                           \
        (p)[0] = (uint8_t)((v) >> 24);                                                             \
        (p)[1] = (uint8_t)((v) >> 16);                                                             \
        (p)[2] = (uint8_t)((v) >> 8);                                                              \
        (p)[3] = (uint8_t)(v);                                                                     \
    } while (0)

/* ── CRC-32 ─────────────────────────────────────────────────────────────*/
static inline uint32_t ari_crc32(const uint8_t *data, size_t len) {
    static uint32_t tbl[256];
    static int init = 0;
    uint32_t c = 0xFFFFFFFFu;
    size_t i;
    unsigned j;
    if (!init) {
        for (i = 0; i < 256; i++) {
            uint32_t x = (uint32_t)i;
            for (j = 0; j < 8; j++)
                x = (x & 1) ? (0xEDB88320u ^ (x >> 1)) : (x >> 1);
            tbl[i] = x;
        }
        init = 1;
    }
    for (i = 0; i < len; i++)
        c = tbl[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

/* ── SHA-1 ──────────────────────────────────────────────────────────────*/
#define ARI_ROL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
typedef struct {
    uint32_t h[5];
    uint64_t len;
    uint8_t buf[64];
    unsigned blen;
} AriSha1;
static inline void ari_sha1_compress(uint32_t h[5], const uint8_t *b) {
    uint32_t w[80], a, bc, c, d, e, tmp, f, k;
    int i;
    for (i = 0; i < 16; i++)
        w[i] = ARI_RB32(b + i * 4);
    for (; i < 80; i++)
        w[i] = ARI_ROL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    a = h[0];
    bc = h[1];
    c = h[2];
    d = h[3];
    e = h[4];
    for (i = 0; i < 80; i++) {
        if (i < 20) {
            f = (bc & c) | (~bc & d);
            k = 0x5A827999u;
        } else if (i < 40) {
            f = bc ^ c ^ d;
            k = 0x6ED9EBA1u;
        } else if (i < 60) {
            f = (bc & c) | (bc & d) | (c & d);
            k = 0x8F1BBCDCu;
        } else {
            f = bc ^ c ^ d;
            k = 0xCA62C1D6u;
        }
        tmp = ARI_ROL(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = ARI_ROL(bc, 30);
        bc = a;
        a = tmp;
    }
    h[0] += a;
    h[1] += bc;
    h[2] += c;
    h[3] += d;
    h[4] += e;
}
static inline void ari_sha1(const uint8_t *data, size_t n, uint8_t out[20]) {
    AriSha1 s;
    uint64_t l;
    int i;
    s.h[0] = 0x67452301;
    s.h[1] = 0xEFCDAB89;
    s.h[2] = 0x98BADCFE;
    s.h[3] = 0x10325476;
    s.h[4] = 0xC3D2E1F0;
    s.len = (uint64_t)n * 8;
    s.blen = 0;
    while (n--) {
        s.buf[s.blen++] = *data++;
        if (s.blen == 64) {
            ari_sha1_compress(s.h, s.buf);
            s.blen = 0;
        }
    }
    l = s.len;
    s.buf[s.blen++] = 0x80;
    if (s.blen > 56) {
        while (s.blen < 64)
            s.buf[s.blen++] = 0;
        ari_sha1_compress(s.h, s.buf);
        s.blen = 0;
    }
    while (s.blen < 56)
        s.buf[s.blen++] = 0;
    ARI_WB32(s.buf + 56, (uint32_t)(l >> 32));
    ARI_WB32(s.buf + 60, (uint32_t)l);
    ari_sha1_compress(s.h, s.buf);
    for (i = 0; i < 5; i++)
        ARI_WB32(out + i * 4, s.h[i]);
}

/* ── SHA-256 ─────────────────────────────────────────────────────────────*/
static const uint32_t ari_K256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
#define ARI_ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
#define ARI_EP0(x) (ARI_ROTR(x, 2) ^ ARI_ROTR(x, 13) ^ ARI_ROTR(x, 22))
#define ARI_EP1(x) (ARI_ROTR(x, 6) ^ ARI_ROTR(x, 11) ^ ARI_ROTR(x, 25))
#define ARI_SG0(x) (ARI_ROTR(x, 7) ^ ARI_ROTR(x, 18) ^ ((x) >> 3))
#define ARI_SG1(x) (ARI_ROTR(x, 17) ^ ARI_ROTR(x, 19) ^ ((x) >> 10))
#define ARI_CH(x, y, z) (((x) & (y)) ^ (~(x) & (z)))
#define ARI_MAJ(x, y, z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
typedef struct {
    uint32_t h[8];
    uint64_t len;
    uint8_t buf[64];
    unsigned blen;
} AriSha256;
static inline void ari_sha256_compress(uint32_t h[8], const uint8_t *b) {
    uint32_t w[64], t1, t2, a, bc, c, d, e, f, g, wh;
    int i;
    for (i = 0; i < 16; i++)
        w[i] = ARI_RB32(b + i * 4);
    for (; i < 64; i++)
        w[i] = ARI_SG1(w[i - 2]) + w[i - 7] + ARI_SG0(w[i - 15]) + w[i - 16];
    a = h[0];
    bc = h[1];
    c = h[2];
    d = h[3];
    e = h[4];
    f = h[5];
    g = h[6];
    wh = h[7];
    for (i = 0; i < 64; i++) {
        t1 = wh + ARI_EP1(e) + ARI_CH(e, f, g) + ari_K256[i] + w[i];
        t2 = ARI_EP0(a) + ARI_MAJ(a, bc, c);
        wh = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = bc;
        bc = a;
        a = t1 + t2;
    }
    h[0] += a;
    h[1] += bc;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += wh;
}
static inline void ari_sha256(const uint8_t *data, size_t n, uint8_t out[32]) {
    AriSha256 s;
    uint64_t l;
    int i;
    s.h[0] = 0x6a09e667;
    s.h[1] = 0xbb67ae85;
    s.h[2] = 0x3c6ef372;
    s.h[3] = 0xa54ff53a;
    s.h[4] = 0x510e527f;
    s.h[5] = 0x9b05688c;
    s.h[6] = 0x1f83d9ab;
    s.h[7] = 0x5be0cd19;
    s.len = (uint64_t)n * 8;
    s.blen = 0;
    while (n--) {
        s.buf[s.blen++] = *data++;
        if (s.blen == 64) {
            ari_sha256_compress(s.h, s.buf);
            s.blen = 0;
        }
    }
    l = s.len;
    s.buf[s.blen++] = 0x80;
    if (s.blen > 56) {
        while (s.blen < 64)
            s.buf[s.blen++] = 0;
        ari_sha256_compress(s.h, s.buf);
        s.blen = 0;
    }
    while (s.blen < 56)
        s.buf[s.blen++] = 0;
    ARI_WB32(s.buf + 56, (uint32_t)(l >> 32));
    ARI_WB32(s.buf + 60, (uint32_t)l);
    ari_sha256_compress(s.h, s.buf);
    for (i = 0; i < 8; i++)
        ARI_WB32(out + i * 4, s.h[i]);
}

/* ── Game identity (name / number / date via far pointers) ──────────────*/

/* Map a WPC (bank, cpu-addr) to a file offset, or (size_t)-1 if invalid.
   banks = number of 16 KB paged banks = size/16384 - 2.  The system (prime)
   bank is 0xFF at 0x8000-0xFFFF; paged banks are 0x4000-0x7FFF with id base
   0x3E-banks (the stored id byte is not trusted for identity). */
static inline size_t ari_bank_off(size_t size, size_t banks, uint8_t bank, uint16_t addr) {
    if (bank == 0xFFu) {
        if (addr < 0x8000u)
            return (size_t)-1;
        return banks * 0x4000u + (size_t)(addr - 0x8000u);
    } else {
        uint8_t base = (uint8_t)(0x3Eu - banks);
        size_t idx;
        if (banks == 0 || bank < base || addr < 0x4000u || addr >= 0x8000u)
            return (size_t)-1;
        idx = (size_t)(bank - base);
        if (idx >= banks)
            return (size_t)-1;
        return idx * 0x4000u + (size_t)(addr - 0x4000u);
    }
    (void)size;
}

/* Read a far pointer [addr_hi, addr_lo, bank] at system-bank CPU address A. */
static inline int ari_far_at(const uint8_t *rom, size_t size, size_t banks, uint16_t A,
                             uint8_t *tbank, uint16_t *taddr) {
    size_t o = ari_bank_off(size, banks, 0xFFu, A);
    if (o == (size_t)-1 || o + 3u > size)
        return 0;
    *taddr = (uint16_t)(((uint16_t)rom[o] << 8) | rom[o + 1]);
    *tbank = rom[o + 2];
    return 1;
}

/* Read a NUL-terminated printable string; returns length, or -1 if it is not a
   clean string (non-printable byte, or no terminator within max). */
static inline int ari_read_string(const uint8_t *rom, size_t size, size_t banks, uint8_t bank,
                                  uint16_t addr, char *out, int max) {
    size_t o = ari_bank_off(size, banks, bank, addr);
    int n = 0;
    if (o == (size_t)-1)
        return -1;
    while (n < max) {
        uint8_t c;
        if (o + (size_t)n >= size)
            return -1;
        c = rom[o + n];
        if (c == 0) {
            out[n] = '\0';
            return n;
        }
        if (c < 0x20u || c > 0x7Eu)
            return -1;
        out[n] = (char)c;
        n++;
    }
    return -1;
}

static inline int ari_is_name(const char *s) {
    int i, len = (int)strlen(s), letters = 0;
    if (len < 2 || len > 30)
        return 0;
    for (i = 0; i < len; i++) {
        if ((s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= 'a' && s[i] <= 'z'))
            letters++;
    }
    return letters >= 2;
}

/* Exactly five decimal digits, followed by a terminator or non-digit. */
static inline int ari_is_number5(const uint8_t *rom, size_t size, size_t banks, uint8_t bank,
                                 uint16_t addr) {
    size_t o = ari_bank_off(size, banks, bank, addr);
    int i;
    uint8_t nx;
    if (o == (size_t)-1 || o + 5u > size)
        return 0;
    for (i = 0; i < 5; i++)
        if (rom[o + i] < '0' || rom[o + i] > '9')
            return 0;
    nx = (o + 5u < size) ? rom[o + 5] : 0;
    return (nx == 0) || (nx < '0' || nx > '9');
}

static inline int ari_is_date(const char *s) {
    int i, len = (int)strlen(s), digits = 0, seps = 0;
    if (len < 4 || len > 12)
        return 0;
    for (i = 0; i < len; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9')
            digits++;
        else if (c == '/' || c == '-')
            seps++;
        else if (c != ' ')
            return 0;
    }
    return digits >= 3 && seps >= 1;
}

/* Scan the system bank for three consecutive far pointers (name, number, date)
   whose targets match the expected shapes.  The base shifts later across AppleOS
   versions (new pointers are prepended), so we locate it by content. */
static inline void apex_rominfo_find_game_id(const uint8_t *rom, size_t size, ApexRomInfo *info) {
    size_t banks = size / 0x4000u;
    uint32_t A;
    if (banks < 2u)
        return;
    banks -= 2u;
    for (A = 0x8000u; A <= 0x8FFFu; A++) {
        uint8_t nb, ub, db;
        uint16_t na, ua, da;
        char nm[32], dt[16];
        if (!ari_far_at(rom, size, banks, (uint16_t)A, &nb, &na) ||
            !ari_far_at(rom, size, banks, (uint16_t)(A + 3), &ub, &ua) ||
            !ari_far_at(rom, size, banks, (uint16_t)(A + 6), &db, &da))
            continue;
        if (ari_read_string(rom, size, banks, nb, na, nm, (int)sizeof(nm)) < 0 || !ari_is_name(nm))
            continue;
        if (!ari_is_number5(rom, size, banks, ub, ua))
            continue;
        if (ari_read_string(rom, size, banks, db, da, dt, (int)sizeof(dt)) < 0 || !ari_is_date(dt))
            continue;

        info->game_id_found = 1;
        info->game_id_ptr_addr = (uint16_t)A;
        strncpy(info->game_name, nm, sizeof(info->game_name) - 1);
        ari_read_string(rom, size, banks, ub, ua, info->game_number,
                        (int)sizeof(info->game_number) - 1);
        info->game_number[5] = '\0'; /* number is exactly five digits */
        strncpy(info->game_date, dt, sizeof(info->game_date) - 1);
        info->game_name_bank = nb;
        info->game_name_addr = na;
        info->game_number_bank = ub;
        info->game_number_addr = ua;
        info->game_date_bank = db;
        info->game_date_addr = da;
        return;
    }
}

/* ── Game version ───────────────────────────────────────────────────────*/
static inline size_t ari_find(const uint8_t *rom, size_t from, size_t to, const uint8_t *pat,
                              size_t n) {
    size_t i;
    if (to < n)
        return (size_t)-1;
    for (i = from; i + n <= to; i++)
        if (rom[i] == pat[0] && memcmp(rom + i, pat, n) == 0)
            return i;
    return (size_t)-1;
}

/* The byte behind a system-bank pointer: `LDA [ptr]` as the OS reads it. */
static inline int ari_sys_indirect(const uint8_t *rom, size_t size, uint16_t ptr, uint8_t *out) {
    size_t sys = size - 32768u;
    uint16_t q;
    if (ptr < 0x8000u || ptr == 0xFFFFu)
        return 0;
    q = ari_r16(rom, sys + (ptr - 0x8000u));
    if (q < 0x8000u)
        return 0;
    *out = rom[sys + (q - 0x8000u)];
    return 1;
}

/* The revision the OS prints at power-up ("REV. L-7", "REV. LX-2", "REV. 9.4H")
   is not stored as text: the OS formats it from a few ROM bytes, so it is
   recovered by finding that routine.

   - Older OS: `LDA $FFEF; CMPA #$D0` -- the low byte of the checksum is the
     revision; 0xD0 and above is a prototype ("P-n", n = byte - 0xD0).
   - Newer OS: `LDA $FFBE; LDB $FFBF` -- major and minor ("%X.%02X", a minor
     ending in 0 prints as one digit).
   Both may append a letter (LX-2, 9.4H, 1.2R) chosen by a byte of the game's
   header, read through a system-bank pointer right after the routine.

   Last resort is a literal "REV. X-N" string; on its own that is unreliable
   (The Addams Family has one in its credits that is not the ROM's revision). */
static inline void apex_rominfo_find_game_version(const uint8_t *rom, size_t size,
                                                  ApexRomInfo *info) {
    static const uint8_t kNew[] = {0xB6, 0xFF, 0xBE, 0xF6, 0xFF, 0xBF}; /* LDA $FFBE; LDB $FFBF */
    static const uint8_t kOld[] = {0xB6, 0xFF, 0xEF, 0x81, 0xD0};       /* LDA $FFEF; CMPA #$D0 */
    static const uint8_t kFmt[] = "REV. %XA.%OXB";
    size_t i, o, end;
    const char *sfx = "";
    uint8_t v;

    o = ari_find(rom, 0, size, kNew, sizeof(kNew));
    if (o != (size_t)-1) {
        uint8_t major = rom[size - 0x42u], minor = rom[size - 0x41u];
        char tail[8] = "";
        size_t n;
        end = o + 0x80u < size ? o + 0x80u : size;
        /* LDA [ptr]; ANDA #7 -- then a compare chain picking the letter */
        for (i = o; i + 6 <= end; i++) {
            if (rom[i] == 0xA6 && rom[i + 1] == 0x9F && rom[i + 4] == 0x84 && rom[i + 5] == 0x07) {
                static const char *const kSfx[8] = {"", "R", "B", "H", "F", "X", "A", "G"};
                if (ari_sys_indirect(rom, size, ari_r16(rom, i + 2), &v))
                    sfx = kSfx[v & 7u];
                break;
            }
        }
        /* a format with literal text instead of the letter (e.g. "...%OXBB") */
        i = ari_find(rom, 0, size, kFmt, sizeof(kFmt) - 1);
        if (i != (size_t)-1) {
            i += sizeof(kFmt) - 1;
            for (n = 0; n < sizeof(tail) - 1 && i + n < size; n++) {
                uint8_t c = rom[i + n];
                if (c == '%' || c < 0x20u || c > 0x7Eu)
                    break;
                tail[n] = (char)c;
            }
            tail[n] = '\0';
        }
        if ((minor & 0x0Fu) == 0)
            snprintf(info->game_version, sizeof(info->game_version), "REV. %X.%X%s%s", major,
                     minor >> 4, tail, sfx);
        else
            snprintf(info->game_version, sizeof(info->game_version), "REV. %X.%02X%s%s", major,
                     minor, tail, sfx);
        info->game_version_offset = size - 0x42u;
        return;
    }

    o = ari_find(rom, 0, size, kOld, sizeof(kOld));
    if (o != (size_t)-1) {
        v = rom[size - 0x11u];
        end = o + 0x60u < size ? o + 0x60u : size;
        /* LDA [ptr]; BITA #$10 -- then a bit-test chain picking the letter */
        for (i = o; i + 6 <= end; i++) {
            if (rom[i] == 0xA6 && rom[i + 1] == 0x9F && rom[i + 4] == 0x85 && rom[i + 5] == 0x10) {
                uint8_t b;
                if (ari_sys_indirect(rom, size, ari_r16(rom, i + 2), &b))
                    sfx = (b & 0x10u) ? "A" : (b & 0x08u) ? "X" : (b & 0x20u) ? "G" : "";
                break;
            }
        }
        if (v >= 0xD0u)
            snprintf(info->game_version, sizeof(info->game_version), "REV. P%s-%X", sfx,
                     (unsigned)(v - 0xD0u));
        else
            snprintf(info->game_version, sizeof(info->game_version), "REV. L%s-%X", sfx, v);
        info->game_version_offset = size - 0x11u;
        return;
    }

    for (i = 0; i + 8 < size; i++) {
        if (rom[i] == 'R' && rom[i + 1] == 'E' && rom[i + 2] == 'V' && rom[i + 3] == '.' &&
            rom[i + 4] == ' ' && rom[i + 5] >= 'A' && rom[i + 5] <= 'Z' && rom[i + 6] == '-' &&
            rom[i + 7] >= '0' && rom[i + 7] <= '9') {
            size_t j = 0;
            while (j < 31 && i + j < size && rom[i + j] >= 0x20 && rom[i + j] <= 0x7E) {
                info->game_version[j] = (char)rom[i + j];
                j++;
            }
            info->game_version[j] = '\0';
            info->game_version_offset = i;
            break;
        }
    }
}

/* ── Metadata reader ────────────────────────────────────────────────────*/
static inline void apex_rominfo_compute(const uint8_t *rom, size_t size, ApexRomInfo *info) {
    size_t i;
    uint32_t s = 0;
    memset(info, 0, sizeof(*info));
    if (size < 32768u)
        return;

    info->csum_file_off = size - APEX_ROMINFO_CSUM_END;
    info->delta_file_off = size - APEX_ROMINFO_DELTA_END;
    info->stored_csum = ari_r16(rom, info->csum_file_off);
    info->stored_delta = ari_r16(rom, info->delta_file_off);

    for (i = 0; i < size; i++)
        s += rom[i];
    info->computed_csum = (uint16_t)(s & 0xFFFF);

    info->reset_addr = ari_r16(rom, size - APEX_ROMINFO_RESET_END);
    if (info->reset_addr >= 0x8002u && info->reset_addr <= 0xFFFFu) {
        size_t roff = (size - 32768u) + (info->reset_addr - 0x8000u);
        if (roff >= 2 && roff <= size) {
            info->os_major = rom[roff - 2];
            info->os_minor = rom[roff - 1];
            info->os_valid = 1;
        }
    }

    apex_rominfo_find_game_version(rom, size, info);

    apex_rominfo_find_game_id(rom, size, info);

    info->crc32_val = ari_crc32(rom, size);
    ari_sha1(rom, size, info->sha1);
    ari_sha256(rom, size, info->sha256);
}

/* ── Checksum fix ───────────────────────────────────────────────────────*/
static inline int apex_rominfo_fix_checksum(uint8_t *rom, size_t size) {
    uint32_t s = 0, base;
    uint32_t oc = ari_r16(rom, size - APEX_ROMINFO_CSUM_END);
    uint32_t od = ari_r16(rom, size - APEX_ROMINFO_DELTA_END);
    uint32_t td, tc, adj;
    size_t i;
    for (i = 0; i < size; i++)
        s += rom[i];
    s &= 0xFFFF;
    base = (s - (oc >> 8) - (oc & 0xFF) - (od >> 8) - (od & 0xFF)) & 0xFFFF;
    for (td = 0; td <= 0xFFFF; td++) {
        if (td == APEX_ROMINFO_DISABLE_DELTA)
            continue;
        for (tc = 0; tc <= 0xFFFF; tc += 0x100) {
            adj = (base + (tc >> 8) + (tc & 0xFF) + (td >> 8) + (td & 0xFF)) & 0xFFFF;
            if (adj == tc) {
                ari_w16(rom, size - APEX_ROMINFO_DELTA_END, (uint16_t)td);
                ari_w16(rom, size - APEX_ROMINFO_CSUM_END, (uint16_t)tc);
                return 1;
            }
        }
    }
    return 0;
}

#endif /* APEX_ROMINFO_H */
