// ChaCha20-Poly1305（RFC 8439）。公开的标准算法，这里是不依赖任何库的实现，
// 用 tests/ 里的 RFC 测试向量和 Python 的 cryptography 库交叉验证。
#ifndef MIMUS_CRYPTO_H
#define MIMUS_CRYPTO_H

#include "format.h"

namespace mimus {

// 生成第 counter 个 64 字节密钥流块
void chacha20_block(const u8 key[32], u32 counter, const u8 nonce[12], u8 out[64]);
// 原地加解密（两者是同一个操作），从第 counter 个块开始
void chacha20_xor(const u8 key[32], u32 counter, const u8 nonce[12], u8* data, u64 len);
// 认证标签：对 aad 和密文算出 16 字节
void aead_tag(const u8 key[32], const u8 nonce[12], const u8* aad, u64 aad_len,
              const u8* ct, u64 ct_len, u8 tag[16]);
// 不随内容提前返回的比较
bool equal16(const u8* a, const u8* b);

}  // namespace mimus
#endif
