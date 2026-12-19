#include "crypto.h"

namespace mimus {
namespace {

inline u32 rotl(u32 v, int n) { return (v << n) | (v >> (32 - n)); }
inline u32 load32(const u8* p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
inline void store32(u8* p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }

#define QR(a, b, c, d) \
    a += b; d ^= a; d = rotl(d, 16); c += d; b ^= c; b = rotl(b, 12); \
    a += b; d ^= a; d = rotl(d, 8);  c += d; b ^= c; b = rotl(b, 7);

// Poly1305，26 位一段的五段表示（32 位整数就够用，WASM 上也快）
struct Poly {
    u32 r[5], h[5], pad[4];
    void init(const u8 key[32]) {
        r[0] = load32(key) & 0x3ffffff;
        r[1] = (load32(key + 3) >> 2) & 0x3ffff03;
        r[2] = (load32(key + 6) >> 4) & 0x3ffc0ff;
        r[3] = (load32(key + 9) >> 6) & 0x3f03fff;
        r[4] = (load32(key + 12) >> 8) & 0x00fffff;
        for (int i = 0; i < 5; i++) h[i] = 0;
        for (int i = 0; i < 4; i++) pad[i] = load32(key + 16 + i * 4);
    }
    void block(const u8* m, u32 hibit) {
        const u32 s1 = r[1] * 5, s2 = r[2] * 5, s3 = r[3] * 5, s4 = r[4] * 5;
        u32 h0 = h[0] + (load32(m) & 0x3ffffff);
        u32 h1 = h[1] + ((load32(m + 3) >> 2) & 0x3ffffff);
        u32 h2 = h[2] + ((load32(m + 6) >> 4) & 0x3ffffff);
        u32 h3 = h[3] + ((load32(m + 9) >> 6) & 0x3ffffff);
        u32 h4 = h[4] + ((load32(m + 12) >> 8) | hibit);
        u64 d0 = (u64)h0 * r[0] + (u64)h1 * s4 + (u64)h2 * s3 + (u64)h3 * s2 + (u64)h4 * s1;
        u64 d1 = (u64)h0 * r[1] + (u64)h1 * r[0] + (u64)h2 * s4 + (u64)h3 * s3 + (u64)h4 * s2;
        u64 d2 = (u64)h0 * r[2] + (u64)h1 * r[1] + (u64)h2 * r[0] + (u64)h3 * s4 + (u64)h4 * s3;
        u64 d3 = (u64)h0 * r[3] + (u64)h1 * r[2] + (u64)h2 * r[1] + (u64)h3 * r[0] + (u64)h4 * s4;
        u64 d4 = (u64)h0 * r[4] + (u64)h1 * r[3] + (u64)h2 * r[2] + (u64)h3 * r[1] + (u64)h4 * r[0];
        u32 c = (u32)(d0 >> 26); h0 = (u32)d0 & 0x3ffffff;
        d1 += c; c = (u32)(d1 >> 26); h1 = (u32)d1 & 0x3ffffff;
        d2 += c; c = (u32)(d2 >> 26); h2 = (u32)d2 & 0x3ffffff;
        d3 += c; c = (u32)(d3 >> 26); h3 = (u32)d3 & 0x3ffffff;
        d4 += c; c = (u32)(d4 >> 26); h4 = (u32)d4 & 0x3ffffff;
        h0 += c * 5; c = h0 >> 26; h0 &= 0x3ffffff;
        h1 += c;
        h[0] = h0; h[1] = h1; h[2] = h2; h[3] = h3; h[4] = h4;
    }
    // 喂入一段数据，不足 16 字节的尾巴按 AEAD 的规定补 0（当作完整块）
    void update_padded(const u8* m, u64 len) {
        while (len >= 16) { block(m, 1u << 24); m += 16; len -= 16; }
        if (len) {
            u8 last[16] = {0};
            for (u64 i = 0; i < len; i++) last[i] = m[i];
            block(last, 1u << 24);
        }
    }
    void finish(u8 tag[16]) {
        u32 h0 = h[0], h1 = h[1], h2 = h[2], h3 = h[3], h4 = h[4];
        u32 c = h1 >> 26; h1 &= 0x3ffffff;
        h2 += c; c = h2 >> 26; h2 &= 0x3ffffff;
        h3 += c; c = h3 >> 26; h3 &= 0x3ffffff;
        h4 += c; c = h4 >> 26; h4 &= 0x3ffffff;
        h0 += c * 5; c = h0 >> 26; h0 &= 0x3ffffff;
        h1 += c;
        // 算 h - p，如果没有借位就用它
        u32 g0 = h0 + 5; c = g0 >> 26; g0 &= 0x3ffffff;
        u32 g1 = h1 + c; c = g1 >> 26; g1 &= 0x3ffffff;
        u32 g2 = h2 + c; c = g2 >> 26; g2 &= 0x3ffffff;
        u32 g3 = h3 + c; c = g3 >> 26; g3 &= 0x3ffffff;
        u32 g4 = h4 + c - (1u << 26);
        u32 mask = (g4 >> 31) - 1;          // 没借位时全 1
        h0 = (h0 & ~mask) | (g0 & mask);
        h1 = (h1 & ~mask) | (g1 & mask);
        h2 = (h2 & ~mask) | (g2 & mask);
        h3 = (h3 & ~mask) | (g3 & mask);
        h4 = (h4 & ~mask) | (g4 & mask);
        u32 w0 = h0 | (h1 << 26);
        u32 w1 = (h1 >> 6) | (h2 << 20);
        u32 w2 = (h2 >> 12) | (h3 << 14);
        u32 w3 = (h3 >> 18) | (h4 << 8);
        u64 f = (u64)w0 + pad[0]; store32(tag, (u32)f);
        f = (u64)w1 + pad[1] + (f >> 32); store32(tag + 4, (u32)f);
        f = (u64)w2 + pad[2] + (f >> 32); store32(tag + 8, (u32)f);
        f = (u64)w3 + pad[3] + (f >> 32); store32(tag + 12, (u32)f);
    }
};

}  // namespace

void chacha20_block(const u8 key[32], u32 counter, const u8 nonce[12], u8 out[64]) {
    u32 s[16] = {0x61707865, 0x3320646e, 0x79622d32, 0x6b206574};
    for (int i = 0; i < 8; i++) s[4 + i] = load32(key + i * 4);
    s[12] = counter;
    for (int i = 0; i < 3; i++) s[13 + i] = load32(nonce + i * 4);
    u32 x[16];
    for (int i = 0; i < 16; i++) x[i] = s[i];
    for (int round = 0; round < 10; round++) {
        QR(x[0], x[4], x[8], x[12]) QR(x[1], x[5], x[9], x[13])
        QR(x[2], x[6], x[10], x[14]) QR(x[3], x[7], x[11], x[15])
        QR(x[0], x[5], x[10], x[15]) QR(x[1], x[6], x[11], x[12])
        QR(x[2], x[7], x[8], x[13]) QR(x[3], x[4], x[9], x[14])
    }
    for (int i = 0; i < 16; i++) store32(out + i * 4, x[i] + s[i]);
}

void chacha20_xor(const u8 key[32], u32 counter, const u8 nonce[12], u8* data, u64 len) {
    u8 ks[64];
    while (len) {
        chacha20_block(key, counter++, nonce, ks);
        u64 n = len < 64 ? len : 64;
        for (u64 i = 0; i < n; i++) data[i] ^= ks[i];
        data += n;
        len -= n;
    }
    for (int i = 0; i < 64; i++) ks[i] = 0;
}

void aead_tag(const u8 key[32], const u8 nonce[12], const u8* aad, u64 aad_len,
              const u8* ct, u64 ct_len, u8 tag[16]) {
    u8 otk[64];
    chacha20_block(key, 0, nonce, otk);
    Poly p;
    p.init(otk);
    p.update_padded(aad, aad_len);
    p.update_padded(ct, ct_len);
    u8 lens[16];
    for (int i = 0; i < 8; i++) { lens[i] = (u8)(aad_len >> (8 * i)); lens[8 + i] = (u8)(ct_len >> (8 * i)); }
    p.block(lens, 1u << 24);
    p.finish(tag);
    for (int i = 0; i < 64; i++) otk[i] = 0;
}

bool equal16(const u8* a, const u8* b) {
    u8 d = 0;
    for (int i = 0; i < 16; i++) d |= (u8)(a[i] ^ b[i]);
    return d == 0;
}

}  // namespace mimus
