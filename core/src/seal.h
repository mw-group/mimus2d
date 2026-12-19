#ifndef MIMUS_SEAL_H
#define MIMUS_SEAL_H

#include "format.h"

namespace mimus {

constexpr u32 kSealMagic = fourcc('M', 'I', 'M', 'X');
constexpr u32 kSealVersion = 1;
constexpr u32 kSealHeader = 32;
constexpr u32 kSealTag = 16;

bool is_sealed(const u8* data, u32 size);
// 对一个已经用 mimus_unseal 解封过的缓冲区，取出里面的明文位置。没解封过或不合法时返回 false。
bool sealed_payload(const u8* data, u32 size, u32 kind, const u8** payload, u32* payload_size);

}  // namespace mimus
#endif
