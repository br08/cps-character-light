#pragma once
// UE 4.26 data the game keeps in memory: UEnum names, FStrings and UDataTable rows. Game thread only.
#include "ue.hpp"
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ue {
std::string string_of(const FString&);

// A UEnum's (name, value) pairs, names as declared, e.g. "ESBItemCategory_Can"; empty if o is no enum.
std::vector<std::pair<std::string, int64_t>> enum_entries(const UObject* enum_object);

struct TableRow {
    FName name;
    uint8_t* data = nullptr;
};

UStruct* table_struct(const UObject* table);
// The rows of a UDataTable; empty with a reason when its row map does not look like one.
std::vector<TableRow> table_rows(const UObject* table, std::string& error);
// Every loaded data table; one pass over GUObjectArray.
std::vector<UObject*> data_tables();
// Loaded data tables whose row struct has this name, e.g. "SBItemTableProperty".
std::vector<UObject*> find_tables(std::string_view row_struct);

// A row field by name; nullptr if missing or of another size.
template <class T> const T* row_field(const UStruct* row_struct, const TableRow& row, std::string_view field) {
    auto p = find_property(row_struct, field);
    if (!p || static_cast<size_t>(property_size(p)) != sizeof(T))
        return nullptr;
    return reinterpret_cast<const T*>(row.data + property_offset(p));
}
} // namespace ue
