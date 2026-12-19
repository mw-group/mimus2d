#ifndef MIMUS_PACK_H
#define MIMUS_PACK_H

#include "format.h"

namespace mimus {
bool is_pack(const u8* data, u32 size);
// data 是一个模型包（已解封的封装文件，或开发构建下的明文包）：取出里面第一个模型的位置
bool pack_model(const void* data, u32 size, const u8** model, u32* model_size);
}

#endif
