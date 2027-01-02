#include "ue.hpp"
#include "../cps_log.hpp"
#include <Windows.h>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>

namespace ue {
namespace {
struct ObjectItem {
    UObject* object;
    int32_t flags, cluster_root, serial, pad;
};

struct ChunkedArray {
    ObjectItem** objects;
    ObjectItem* preallocated;
    int32_t max_elements, num_elements, max_chunks, num_chunks;
};

constexpr int32_t chunk_size = 64 * 1024;
constexpr int32_t pending_kill = 1 << 29, unreachable = 1 << 28;
constexpr uint32_t begin_destroyed = 0x8000, finish_destroyed = 0x10000, class_default_object = 0x10;
using NameCtor = FName* (*)(FName*, const wchar_t*, int);
using ProcessEventFn = void (*)(UObject*, UFunction*, void*);

struct State {
    ChunkedArray* objects = nullptr;
    volatile long* master_serial = nullptr;
    uint8_t** name_blocks = nullptr;
    uint32_t* name_current_block = nullptr;
    uint32_t* name_cursor = nullptr;
    NameCtor name_ctor = nullptr;
    int process_event_index = -1;
    uintptr_t process_event = 0;
    Status status;
    Addresses addresses;
    std::shared_mutex cache_mutex;
    std::unordered_map<std::string, Weak> objects_by_path;
    std::unordered_map<std::string, FProperty*> properties;
    std::unordered_map<std::string, UFunction*> functions;
    std::unordered_map<std::string, FName> names;
} g;

ObjectItem* item(int32_t index) {
    if (!g.objects || index < 0 || index >= g.objects->num_elements)
        return nullptr;
    auto chunk = g.objects->objects[index / chunk_size];
    return chunk ? &chunk[index % chunk_size] : nullptr;
}

std::string utf8(std::wstring_view text) {
    if (text.empty())
        return {};
    int size =
        WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
    return out;
}

std::wstring wide(std::string_view text) {
    if (text.empty())
        return {};
    int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
    return out;
}

std::string key(const void* scope, std::string_view member) {
    auto index = scope ? index_of(static_cast<const UObject*>(scope)) : -1;
    return std::to_string(reinterpret_cast<uintptr_t>(scope)) + "/" + std::to_string(index) + "/" + std::string(member);
}

// Fallback when the FName constructor could not be resolved.
FName scan_name(std::string_view text) {
    if (!g.name_blocks)
        return {};
    std::string_view base = text;
    int32_t number = 0;
    if (auto under = text.rfind('_');
        under != std::string_view::npos && under + 1 < text.size() && text[under + 1] != '0') {
        bool digits = true;
        for (size_t i = under + 1; i < text.size(); ++i)
            if (text[i] < '0' || text[i] > '9') {
                digits = false;
                break;
            }
        if (digits) {
            base = text.substr(0, under);
            number = std::stoi(std::string(text.substr(under + 1))) + 1;
        }
    }
    auto wanted = wide(base);
    for (uint32_t block = 0; block <= *g.name_current_block && block < 8192; ++block) {
        auto data = g.name_blocks[block];
        if (!data)
            continue;
        uint32_t limit = block == *g.name_current_block ? *g.name_cursor : (2u << 16);
        for (uint32_t offset = 0; offset + 2 <= limit;) {
            uint16_t header = at<uint16_t>(data, offset);
            uint32_t length = header >> 6;
            bool is_wide = header & 1;
            if (!length)
                break;
            if (length == wanted.size()) {
                bool same = true;
                for (uint32_t i = 0; i < length && same; ++i) {
                    wchar_t c = is_wide ? at<wchar_t>(data, offset + 2 + 2 * i)
                                        : static_cast<wchar_t>(at<uint8_t>(data, offset + 2 + i));
                    same = towlower(c) == towlower(wanted[i]);
                }
                if (same)
                    return {static_cast<int32_t>((block << 16) | (offset / 2)), number};
            }
            offset += (2 + length * (is_wide ? 2 : 1) + 1) & ~1u;
        }
    }
    return {};
}

FName lookup_name(std::string_view text, bool add) {
    {
        std::shared_lock lock(g.cache_mutex);
        if (auto it = g.names.find(std::string(text)); it != g.names.end())
            return it->second;
    }
    FName result;
    if (g.name_ctor) {
        auto w = wide(text);
        g.name_ctor(&result, w.c_str(), add ? 1 : 0);
    } else
        result = scan_name(text);
    if (!result.none()) {
        std::unique_lock lock(g.cache_mutex);
        g.names.emplace(std::string(text), result);
    }
    return result;
}

} // namespace

Text::Text(std::string_view utf8_text) : value(wide(utf8_text)) {}

bool init(const Addresses& a, std::string& error) {
    g.addresses = a;
    if (a.objects) {
        // MasterSerialNumber is at +0xB0 in this build, not UE4SS's +0x128.
        g.objects = reinterpret_cast<ChunkedArray*>(a.objects + 0x10);
        g.master_serial = reinterpret_cast<volatile long*>(a.objects + 0xB0);
    }
    if (a.name_pool) {
        g.name_current_block = reinterpret_cast<uint32_t*>(a.name_pool + 0x8);
        g.name_cursor = reinterpret_cast<uint32_t*>(a.name_pool + 0xC);
        g.name_blocks = reinterpret_cast<uint8_t**>(a.name_pool + 0x10);
    }
    g.name_ctor = reinterpret_cast<NameCtor>(a.name_ctor);
    g.process_event = a.process_event;
    g.process_event_index = a.process_event_index;
    if (!g.objects) {
        error = "GUObjectArray was not found";
        return false;
    }
    if (!g.name_blocks) {
        error = "The FName pool was not found";
        return false;
    }
    if (!g.process_event) {
        error = "UObject::ProcessEvent was not found";
        return false;
    }
    g.status.objects = true;
    g.status.names = true;
    g.status.name_lookup = g.name_ctor != nullptr;
    return true;
}

const Addresses& addresses() {
    return g.addresses;
}

const Status& status() {
    return g.status;
}

bool verify_runtime(std::string& error) {
    auto first = object_at(0);
    if (!first) {
        error = "GUObjectArray is empty";
        return false;
    }
    if (name(FName{}) != "None") {
        error = "FName pool does not decode NAME_None";
        return false;
    }
    auto vtable = *reinterpret_cast<uintptr_t* const*>(first);
    if (g.process_event_index < 0 || vtable[g.process_event_index] != g.process_event) {
        g.process_event_index = -1;
        for (int i = 0; i < 128; ++i)
            if (vtable[i] == g.process_event) {
                g.process_event_index = i;
                g.addresses.process_event_index = i;
                break;
            }
    }
    if (g.process_event_index < 0) {
        error = "ProcessEvent is not in the UObject vtable";
        return false;
    }
    g.status.process_event = true;
    g.status.detail = std::format("{} objects; first object {}; ProcessEvent slot {}", object_count(), full_name(first),
                                  g.process_event_index);
    return true;
}

UClass* class_of(const UObject* o) {
    return o ? at<UClass*>(o, 0x10) : nullptr;
}

UObject* outer_of(const UObject* o) {
    return o ? at<UObject*>(o, 0x20) : nullptr;
}

FName name_of(const UObject* o) {
    return o ? at<FName>(o, 0x18) : FName{};
}

int32_t index_of(const UObject* o) {
    return o ? at<int32_t>(o, 0xC) : -1;
}

bool is_default(const UObject* o) {
    return o && (at<uint32_t>(o, 0x8) & class_default_object);
}

int32_t object_count() {
    return g.objects ? g.objects->num_elements : 0;
}

UObject* object_at(int32_t index) {
    auto i = item(index);
    return i ? i->object : nullptr;
}

bool alive(const UObject* o) {
    if (!o)
        return false;
    auto i = item(index_of(o));
    return i && i->object == o && !(i->flags & (pending_kill | unreachable)) &&
           !(at<uint32_t>(o, 0x8) & (begin_destroyed | finish_destroyed));
}

UObject* resolve(const FWeakObjectPtr& w) {
    auto i = item(w.index);
    return i && i->object && w.serial && i->serial == w.serial && !(i->flags & (pending_kill | unreachable)) ? i->object
                                                                                                             : nullptr;
}

FWeakObjectPtr weak_of(UObject* o) {
    Weak w(o);
    if (!w)
        return {};
    auto i = item(index_of(o));
    return {index_of(o), i->serial};
}

std::string name(FName n) {
    if (!g.name_blocks)
        return {};
    uint32_t block = static_cast<uint32_t>(n.index) >> 16, offset = static_cast<uint32_t>(n.index) & 0xFFFF;
    if (block > *g.name_current_block || block >= 8192 || !g.name_blocks[block])
        return {};
    auto entry = g.name_blocks[block] + 2 * offset;
    uint16_t header = at<uint16_t>(entry, 0);
    uint32_t length = header >> 6;
    std::string out = (header & 1) ? utf8({reinterpret_cast<const wchar_t*>(entry + 2), length})
                                   : std::string(reinterpret_cast<const char*>(entry + 2), length);
    if (n.number > 0)
        out += "_" + std::to_string(n.number - 1);
    return out;
}

std::string name(const UObject* o) {
    return o ? name(name_of(o)) : std::string{};
}

std::string path(const UObject* o) {
    if (!o)
        return "None";
    std::vector<const UObject*> chain;
    for (auto c = o; c; c = outer_of(c))
        chain.push_back(c);
    std::string out;
    for (size_t i = chain.size(); i-- > 0;) {
        if (i + 1 < chain.size()) {
            auto parent = chain[i + 1];
            auto grand = outer_of(parent);
            bool subobject = name(class_of(parent)) != "Package" && grand && name(class_of(grand)) == "Package";
            out += subobject ? ':' : '.';
        }
        out += name(chain[i]);
    }
    return out;
}

std::string full_name(const UObject* o) {
    return o ? name(class_of(o)) + " " + path(o) : "None";
}

UObject* find(std::string_view object_path) {
    std::string text(object_path);
    {
        std::shared_lock lock(g.cache_mutex);
        if (auto it = g.objects_by_path.find(text); it != g.objects_by_path.end())
            if (auto o = it->second.get())
                return o;
    }
    auto split = text.find_last_of(".:");
    auto leaf = split == std::string::npos ? text : text.substr(split + 1);
    auto wanted = lookup_name(leaf, false);
    if (wanted.none())
        return nullptr;
    for (int32_t i = 0, count = object_count(); i < count; ++i) {
        auto o = object_at(i);
        if (!o || name_of(o) != wanted || !alive(o))
            continue;
        if (path(o) == text) {
            std::unique_lock lock(g.cache_mutex);
            g.objects_by_path[text] = Weak(o);
            return o;
        }
    }
    return nullptr;
}

UClass* find_class(std::string_view object_path) {
    return reinterpret_cast<UClass*>(find(object_path));
}

UStruct* super_of(const UStruct* s) {
    return s ? at<UStruct*>(s, 0x40) : nullptr;
}

bool is_a(const UObject* o, const UClass* c) {
    if (!o || !c)
        return false;
    for (auto s = reinterpret_cast<const UStruct*>(class_of(o)); s; s = super_of(s))
        if (s == reinterpret_cast<const UStruct*>(c))
            return true;
    return false;
}

UObject* default_object(const UClass* c) {
    return c ? at<UObject*>(c, 0x118) : nullptr;
}

FName make_name(std::string_view text) {
    return lookup_name(text, true);
}

Weak::Weak(UObject* o) {
    if (!o)
        return;
    auto i = item(index_of(o));
    if (!i || i->object != o)
        return;
    if (!i->serial && g.master_serial) {
        long next = InterlockedIncrement(g.master_serial);
        InterlockedCompareExchange(reinterpret_cast<volatile long*>(&i->serial), next, 0);
    }
    object = o;
    index = index_of(o);
    serial = i->serial;
}

UObject* Weak::get() const {
    auto i = item(index);
    if (!i || !object || i->object != object || i->serial != serial || (i->flags & (pending_kill | unreachable)))
        return nullptr;
    return object;
}

namespace {
FName field_name(const FField* f) {
    return at<FName>(f, 0x28);
}

const FField* next_field(const FField* f) {
    return at<const FField*>(f, 0x20);
}

const UField* next_child(const UField* f) {
    return at<const UField*>(f, 0x28);
}

std::string field_class_name(const FProperty* p) {
    auto c = at<const void*>(p, 0x8);
    return c ? name(at<FName>(c, 0)) : std::string{};
}
} // namespace

FProperty* find_property(const UStruct* s, std::string_view member_name) {
    if (!s)
        return nullptr;
    auto cache = key(s, member_name);
    {
        std::shared_lock lock(g.cache_mutex);
        if (auto it = g.properties.find(cache); it != g.properties.end())
            return it->second;
    }
    FProperty* found = nullptr;
    for (auto c = s; c && !found; c = super_of(c))
        for (auto f = at<const FField*>(c, 0x50); f; f = next_field(f))
            if (name(field_name(f)) == member_name) {
                found = reinterpret_cast<FProperty*>(const_cast<FField*>(f));
                break;
            }
    if (found) {
        std::unique_lock lock(g.cache_mutex);
        g.properties.emplace(cache, found);
    }
    return found;
}

UFunction* find_function(const UStruct* s, std::string_view function_name) {
    if (!s)
        return nullptr;
    auto cache = key(s, function_name);
    {
        std::shared_lock lock(g.cache_mutex);
        if (auto it = g.functions.find(cache); it != g.functions.end())
            return it->second;
    }
    UFunction* found = nullptr;
    for (auto c = s; c && !found; c = super_of(c))
        for (auto f = at<const UField*>(c, 0x48); f; f = next_child(f))
            if (name(reinterpret_cast<const UObject*>(f)) == function_name) {
                found = reinterpret_cast<UFunction*>(const_cast<UField*>(f));
                break;
            }
    if (found) {
        std::unique_lock lock(g.cache_mutex);
        g.functions.emplace(cache, found);
    }
    return found;
}

int32_t property_offset(const FProperty* p) {
    return at<int32_t>(p, 0x4C);
}

int32_t property_size(const FProperty* p) {
    return at<int32_t>(p, 0x3C);
}

std::string property_type(const FProperty* p) {
    return p ? field_class_name(p) : std::string{};
}

bool bool_value(const void* container, const FProperty* p) {
    auto byte = at<uint8_t>(container, property_offset(p) + at<uint8_t>(p, 0x79));
    return (byte & at<uint8_t>(p, 0x7B)) != 0;
}

void set_bool_value(void* container, const FProperty* p, bool value) {
    auto& byte = at<uint8_t>(container, property_offset(p) + at<uint8_t>(p, 0x79));
    byte = static_cast<uint8_t>((byte & ~at<uint8_t>(p, 0x7B)) | (value ? at<uint8_t>(p, 0x7A) : 0));
}

UClass* object_property_class(const FProperty* p) {
    return p ? at<UClass*>(p, 0x78) : nullptr;
}

const FProperty* array_inner(const FProperty* p) {
    return p ? at<const FProperty*>(p, 0x78) : nullptr;
}

void* member(UObject* o, std::string_view member_name, size_t expected) {
    if (!o)
        return nullptr;
    auto p = find_property(reinterpret_cast<const UStruct*>(class_of(o)), member_name);
    if (!p)
        return nullptr;
    if (static_cast<size_t>(property_size(p)) != expected) {
        cps::log::warnf("Member {} has size {}, expected {}", member_name, property_size(p), expected);
        return nullptr;
    }
    return reinterpret_cast<uint8_t*>(o) + property_offset(p);
}

bool get_bool(UObject* o, std::string_view member_name, bool fallback) {
    auto p = o ? find_property(reinterpret_cast<const UStruct*>(class_of(o)), member_name) : nullptr;
    return p && property_type(p) == "BoolProperty" ? bool_value(o, p) : fallback;
}

bool set_bool(UObject* o, std::string_view member_name, bool value) {
    auto p = o ? find_property(reinterpret_cast<const UStruct*>(class_of(o)), member_name) : nullptr;
    if (!p || property_type(p) != "BoolProperty")
        return false;
    set_bool_value(o, p, value);
    return true;
}

UObject* get_object(UObject* o, std::string_view member_name) {
    auto p = get<UObject*>(o, member_name);
    return p ? *p : nullptr;
}

void process_event(UObject* o, UFunction* f, void* parameters) {
    auto vtable = *reinterpret_cast<ProcessEventFn* const*>(o);
    vtable[g.process_event_index](o, f, parameters);
}

void free_memory(void*) {}

Call::Call(UObject* object, std::string_view function_name) : self(object) {
    if (!self) {
        failure = "No object for " + std::string(function_name);
        return;
    }
    function = find_function(reinterpret_cast<const UStruct*>(class_of(self)), function_name);
    if (!function) {
        failure = "Function " + std::string(function_name) + " not found on " + name(class_of(self));
        return;
    }
    storage.assign(at<uint16_t>(function, 0xB6) + 16u, 0);
    buffer = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(storage.data()) + 15) & ~uintptr_t(15));
}

Call::Call(UObject* object, UFunction* f) : self(object), function(f) {
    if (!self || !function) {
        failure = "Invalid call";
        return;
    }
    storage.assign(at<uint16_t>(function, 0xB6) + 16u, 0);
    buffer = reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(storage.data()) + 15) & ~uintptr_t(15));
}

void* Call::param(std::string_view param_name, size_t size) {
    if (!function)
        return nullptr;
    auto p = find_property(reinterpret_cast<const UStruct*>(function), param_name);
    if (!p) {
        if (failure.empty())
            failure =
                "Parameter " + std::string(param_name) + " not found on " + name(reinterpret_cast<UObject*>(function));
        return nullptr;
    }
    if (static_cast<size_t>(property_size(p)) != size) {
        if (failure.empty())
            failure = "Parameter " + std::string(param_name) + " of " + name(reinterpret_cast<UObject*>(function)) +
                      " has size " + std::to_string(property_size(p));
        return nullptr;
    }
    return buffer + property_offset(p);
}

Call& Call::arg(std::string_view param_name, bool value) {
    auto p = function ? find_property(reinterpret_cast<const UStruct*>(function), param_name) : nullptr;
    if (p && property_type(p) == "BoolProperty")
        set_bool_value(buffer, p, value);
    else if (failure.empty())
        failure = "Boolean parameter " + std::string(param_name) + " not found";
    return *this;
}

std::vector<uint8_t> Call::out_bytes(std::string_view param_name) {
    auto p = function ? find_property(reinterpret_cast<const UStruct*>(function), param_name) : nullptr;
    if (!p)
        return {};
    auto begin = buffer + property_offset(p);
    return {begin, begin + property_size(p)};
}

bool Call::out_bool(std::string_view param_name) {
    auto p = function ? find_property(reinterpret_cast<const UStruct*>(function), param_name) : nullptr;
    return p && property_type(p) == "BoolProperty" && bool_value(buffer, p);
}

bool Call::run() {
    if (!valid()) {
        cps::log::warnf("Call skipped: {}", failure);
        return false;
    }
    process_event(self, function, buffer);
    return true;
}

UObject* call_object(UObject* self, std::string_view function) {
    Call c(self, function);
    return c.run() ? c.ret<UObject*>() : nullptr;
}

bool call_bool(UObject* self, std::string_view function) {
    Call c(self, function);
    return c.run() && c.out_bool("ReturnValue");
}
} // namespace ue
