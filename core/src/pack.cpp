// 模型包：一个文件里装模型、贴图和别的附带文件。布局（小端）：
//   [16 字节头: "MIMP", 版本 = 1, 条目数, 总长度]
//   [条目表: 每条 16 字节 = 类型, 名字的位置, 数据的位置, 数据的长度]
//   [名字（以 0 结尾的字符串）][数据，每份按 8 字节对齐]
// 位置都相对包的开头。整个包通常再封装（加密）成一个文件，类型为 MIMUS_KIND_PACK。
#include "../../include/mimus2d.h"
#include "pack.h"
#include "seal.h"

namespace mimus {
namespace {

constexpr u32 kPackMagic = fourcc('M', 'I', 'M', 'P');
constexpr u32 kPackVersion = 1;
constexpr u32 kMaxEntries = 4096;
struct PackHeader { u32 magic, version, count, total; };
struct PackEntry { u32 kind, name, offset, size; };

// 取出包的明文并做完整的校验。之后 entry() 返回的每一条都可以放心使用。
bool open(const void* vdata, u32 size, const u8** pack, const PackEntry** entries, u32* count) {
    const u8* data = (const u8*)vdata;
    if (!data || ((uintptr_t)data & 7)) return false;       // 里面的模型要求对齐
    if (is_sealed(data, size)) {
        if (!sealed_payload(data, size, MIMUS_KIND_PACK, &data, &size)) return false;   // 没解封过，或者不是包
    } else {
#ifdef MIMUS_SEALED_ONLY
        return false;                                        // 这个构建只接受封装过的包
#endif
    }
    if (size < sizeof(PackHeader)) return false;
    const PackHeader* h = (const PackHeader*)data;
    if (h->magic != kPackMagic || h->version != kPackVersion) return false;
    if (h->total > size || h->count > kMaxEntries) return false;
    u64 table_end = sizeof(PackHeader) + (u64)h->count * sizeof(PackEntry);
    if (table_end > h->total) return false;
    const PackEntry* e = (const PackEntry*)(data + sizeof(PackHeader));
    for (u32 i = 0; i < h->count; i++) {
        if (e[i].kind < MIMUS_PACK_MODEL || e[i].kind > MIMUS_PACK_OTHER) return false;
        if ((e[i].offset & 7) || e[i].offset < table_end || e[i].offset > h->total || e[i].size > h->total - e[i].offset) return false;
        if (e[i].name < table_end || e[i].name >= h->total) return false;
        u32 end = e[i].name;
        while (end < h->total && data[end]) end++;
        if (end >= h->total) return false;                   // 名字没有结尾
    }
    *pack = data;
    *entries = e;
    *count = h->count;
    return true;
}

}  // namespace

bool pack_model(const void* data, u32 size, const u8** model, u32* model_size) {
    const u8* pack;
    const PackEntry* e;
    u32 n;
    if (!open(data, size, &pack, &e, &n)) return false;
    for (u32 i = 0; i < n; i++) {
        if (e[i].kind != MIMUS_PACK_MODEL) continue;
        *model = pack + e[i].offset;
        *model_size = e[i].size;
        return true;
    }
    return false;
}

bool is_pack(const u8* data, u32 size) {
    return size >= 4 && ((u32)data[0] | (u32)data[1] << 8 | (u32)data[2] << 16 | (u32)data[3] << 24) == kPackMagic;
}

}  // namespace mimus

using namespace mimus;

extern "C" {

uint32_t mimus_pack_count(const void* data, uint32_t size) {
    const u8* pack; const PackEntry* e; u32 n;
    return open(data, size, &pack, &e, &n) ? n : 0;
}
uint32_t mimus_pack_kind(const void* data, uint32_t size, uint32_t i) {
    const u8* pack; const PackEntry* e; u32 n;
    return open(data, size, &pack, &e, &n) && i < n ? e[i].kind : 0;
}
const char* mimus_pack_name(const void* data, uint32_t size, uint32_t i) {
    const u8* pack; const PackEntry* e; u32 n;
    return open(data, size, &pack, &e, &n) && i < n ? (const char*)(pack + e[i].name) : nullptr;
}
const void* mimus_pack_data(const void* data, uint32_t size, uint32_t i) {
    const u8* pack; const PackEntry* e; u32 n;
    return open(data, size, &pack, &e, &n) && i < n ? pack + e[i].offset : nullptr;
}
uint32_t mimus_pack_size(const void* data, uint32_t size, uint32_t i) {
    const u8* pack; const PackEntry* e; u32 n;
    return open(data, size, &pack, &e, &n) && i < n ? e[i].size : 0;
}

}  // extern "C"
