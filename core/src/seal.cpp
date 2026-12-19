// 封装文件（加密 + 完整性校验）。布局见 docs/SECURITY.md。
//   [32 字节头][密文][16 字节认证标签]
// 密钥在构建时由 tools/gen_key_inc.py 生成到 mimus_key.inc，按项目区分。
#include "../../include/mimus2d.h"
#include "crypto.h"
#include "seal.h"

namespace mimus {

#ifdef MIMUS_HAVE_KEY
#include "mimus_key.inc"   // 定义 kShareA、kShareB、kOrder
static void get_key(u8 key[32]) {
    // 密钥拆成两份、打乱顺序存放，用的时候才拼起来；volatile 防止编译器提前把它们合成明文常量
    for (int i = 0; i < 32; i++) key[kOrder[i]] = (u8)(kShareA[i] ^ kShareB[31 - i]);
}
#endif

static inline u32 rd32(const u8* p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static inline void wr32(u8* p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }

bool is_sealed(const u8* data, u32 size) {
    return size >= 4 && rd32(data) == kSealMagic;
}

#ifdef MIMUS_HAVE_KEY
// 解封之后盖在文件头上的记号：只有持有密钥的核心算得出来
static u32 token_for(const u8 key[32], const u8* nonce) {
    u8 blk[64];
    chacha20_block(key, 0xFFFFFFFFu, nonce, blk);
    u32 t = rd32(blk) | 1;   // 保证不是 0（文件里这个位置原本是 0）
    for (int i = 0; i < 64; i++) blk[i] = 0;
    return t;
}
#endif

bool sealed_payload(const u8* data, u32 size, u32 kind, const u8** payload, u32* payload_size) {
#ifdef MIMUS_HAVE_KEY
    if (size < kSealHeader + kSealTag || rd32(data) != kSealMagic) return false;
    if ((rd32(data + 4) >> 16) != kind) return false;
    u32 n = rd32(data + 20);
    if (n != size - kSealHeader - kSealTag) return false;
    u8 key[32];
    get_key(key);
    u32 want = token_for(key, data + 8);
    for (int i = 0; i < 32; i++) key[i] = 0;
    if (rd32(data + 24) != want) return false;   // 还没解封，或者不是这个核心解封的
    *payload = data + kSealHeader;
    *payload_size = n;
    return true;
#else
    (void)data; (void)size; (void)kind; (void)payload; (void)payload_size;
    return false;
#endif
}

}  // namespace mimus

using namespace mimus;

extern "C" {

uint32_t mimus_unseal(void* vdata, uint32_t size, uint32_t kind) {
#ifdef MIMUS_HAVE_KEY
    u8* data = (u8*)vdata;
    if (!data || ((uintptr_t)data & 3)) return 0;
    if (size < kSealHeader + kSealTag || rd32(data) != kSealMagic) return 0;
    u32 ver_kind = rd32(data + 4);
    if ((ver_kind & 0xFFFF) != kSealVersion || (ver_kind >> 16) != kind) return 0;
    u32 n = rd32(data + 20);
    if (n != size - kSealHeader - kSealTag) return 0;
    if (rd32(data + 24) != 0 || rd32(data + 28) != 0) return 0;   // 已经解封过，或者头被改过

    u8 key[32], tag[16];
    get_key(key);
    const u8* nonce = data + 8;
    aead_tag(key, nonce, data, kSealHeader, data + kSealHeader, n, tag);
    bool ok = equal16(tag, data + kSealHeader + n);
    if (ok) {
        chacha20_xor(key, 1, nonce, data + kSealHeader, n);
        wr32(data + 24, token_for(key, nonce));
    }
    for (int i = 0; i < 32; i++) key[i] = 0;
    return ok ? n : 0;
#else
    (void)vdata; (void)size; (void)kind;
    return 0;
#endif
}

uint32_t mimus_sealed_only(void) {
#ifdef MIMUS_SEALED_ONLY
    return 1;
#else
    return 0;
#endif
}

}  // extern "C"
