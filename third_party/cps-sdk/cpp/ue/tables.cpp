#include "tables.hpp"
#include <Windows.h>

namespace ue {
namespace {
// TMap<FName, uint8*> = TSet of {FName, uint8*, int32 next, int32 hash index}.
struct MapElement {
    FName key;
    uint8_t* value;
    int32_t next, hash;
};

static_assert(sizeof(MapElement) == 24);

struct SparseMap {
    MapElement* data;
    int32_t num, max;
    uint32_t inline_bits[4];
    uint32_t* secondary_bits;
    int32_t num_bits, max_bits;
    int32_t first_free, num_free;
};

bool readable(const void* p, size_t size) {
    MEMORY_BASIC_INFORMATION info{};
    auto at = reinterpret_cast<uintptr_t>(p), end = at + size;
    while (at < end) {
        if (!VirtualQuery(reinterpret_cast<void*>(at), &info, sizeof(info)) || info.State != MEM_COMMIT ||
            (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
            return false;
        at = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
    }
    return true;
}
} // namespace

std::string string_of(const FString& s) {
    if (!s.data || s.num <= 1)
        return {};
    int length = s.num - 1;
    int size = WideCharToMultiByte(CP_UTF8, 0, s.data, length, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data, length, out.data(), size, nullptr, nullptr);
    return out;
}

std::vector<std::pair<std::string, int64_t>> enum_entries(const UObject* enum_object) {
    std::vector<std::pair<std::string, int64_t>> out;
    static auto enum_class = find_class("/Script/CoreUObject.Enum");
    if (!enum_object || !is_a(enum_object, enum_class))
        return out;

    // UEnum::Names is a TArray<TPair<FName, int64>> at 0x40.
    struct Pair {
        FName name;
        int64_t value;
    };

    auto& names = at<TArray<Pair>>(enum_object, 0x40);
    if (names.num < 0 || names.num > 4096 || (names.num && !readable(names.data, sizeof(Pair) * names.num)))
        return out;
    for (auto& p : names)
        out.emplace_back(name(p.name), p.value);
    return out;
}

UStruct* table_struct(const UObject* table) {
    return table ? at<UStruct*>(table, 0x28) : nullptr;
}

std::vector<TableRow> table_rows(const UObject* table, std::string& error) {
    std::vector<TableRow> out;
    if (!table || !alive(table)) {
        error = "the table is gone";
        return out;
    }
    auto& map = at<SparseMap>(table, 0x30);
    if (map.num < 0 || map.max < map.num || map.max > (1 << 20) || map.num_free < 0 || map.num_free > map.num ||
        map.num_bits < map.num) {
        error = "its row map does not look like a TMap";
        return out;
    }
    if (map.num && !readable(map.data, sizeof(MapElement) * map.num)) {
        error = "its rows are not readable";
        return out;
    }
    auto bits = map.secondary_bits ? map.secondary_bits : map.inline_bits;
    if (map.secondary_bits && !readable(bits, sizeof(uint32_t) * ((map.num + 31) / 32))) {
        error = "its row flags are not readable";
        return out;
    }
    for (int32_t i = 0; i < map.num; ++i) {
        if (!((bits[i / 32] >> (i % 32)) & 1))
            continue;
        auto& e = map.data[i];
        if (!e.value)
            continue;
        out.push_back({e.key, e.value});
    }
    return out;
}

std::vector<UObject*> data_tables() {
    std::vector<UObject*> out;
    static auto table_class = find_class("/Script/Engine.DataTable");
    if (!table_class)
        return out;
    for (int32_t i = 0, count = object_count(); i < count; ++i) {
        auto o = object_at(i);
        if (o && !is_default(o) && is_a(o, table_class) && alive(o))
            out.push_back(o);
    }
    return out;
}

std::vector<UObject*> find_tables(std::string_view row_struct) {
    auto out = data_tables();
    std::erase_if(out, [&](UObject* o) { return name(table_struct(o)) != row_struct; });
    return out;
}
} // namespace ue
