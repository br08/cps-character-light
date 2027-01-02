#pragma once
// Minimal UE 4.26 runtime for plugins; start it with ue::init(api->engine(), error).
#include <cps_api.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ue {
struct UObject;
struct UClass;
struct UStruct;
struct UFunction;
struct UField;
struct FField;
struct FProperty;

struct FName {
    int32_t index = 0, number = 0;
    bool operator==(const FName&) const = default;

    bool none() const {
        return index == 0 && number == 0;
    }
};

template <class T> struct TArray {
    T* data = nullptr;
    int32_t num = 0, max = 0;

    T* begin() const {
        return data;
    }

    T* end() const {
        return data + num;
    }
};

struct FString {
    const wchar_t* data = nullptr;
    int32_t num = 0, max = 0;
};

struct FVector {
    float x = 0, y = 0, z = 0;
};

struct FRotator {
    float pitch = 0, yaw = 0, roll = 0;
};

struct FQuat {
    float x = 0, y = 0, z = 0, w = 1;
};

struct alignas(16) FTransform {
    FQuat rotation;
    FVector translation;
    float pad0 = 0;
    FVector scale{1, 1, 1};
    float pad1 = 0;
};

struct FLinearColor {
    float r = 0, g = 0, b = 0, a = 1;
};

struct FWeakObjectPtr {
    int32_t index = -1, serial = 0;
};

struct FMaterialParameterInfo {
    FName name;
    uint8_t association = 0;
    int32_t index = -1;
};

static_assert(sizeof(FTransform) == 48 && sizeof(FMaterialParameterInfo) == 16);

// Keeps a UTF-16 buffer alive for an FString parameter.
class Text {
    std::wstring value;

public:
    explicit Text(std::string_view utf8);

    FString view() const {
        return {value.c_str(), static_cast<int32_t>(value.size() + 1), static_cast<int32_t>(value.size() + 1)};
    }
};

template <class T> T& at(const void* base, ptrdiff_t offset) {
    return *reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(base) + offset);
}

struct Status {
    bool objects = false, names = false, process_event = false, name_lookup = false;
    std::string detail;
};

// The runtime entry points. CPS finds them by signature; plugins get them from api->engine().
struct Addresses {
    uintptr_t objects = 0, name_pool = 0, name_ctor = 0, process_event = 0;
    int process_event_index = -1;
};

bool init(const Addresses&, std::string& error);

// A plugin's start, with api->engine(); false with a reason in the preview or before CPS found the engine.
inline bool init(const cps_engine* engine, std::string& error) {
    if (!engine || engine->size < offsetof(cps_engine, process_event_index) + sizeof(int32_t)) {
        error = "CPS has not found the game engine";
        return false;
    }
    return init(Addresses{engine->objects, engine->name_pool, engine->name_init, engine->process_event,
                          engine->process_event_index},
                error);
}

const Addresses& addresses();
// Needs the engine to have created its first objects.
bool verify_runtime(std::string& error);
const Status& status();

UClass* class_of(const UObject*);
UObject* outer_of(const UObject*);
FName name_of(const UObject*);
int32_t index_of(const UObject*);
bool is_default(const UObject*);
int32_t object_count();
UObject* object_at(int32_t index);
bool alive(const UObject*);
UObject* resolve(const FWeakObjectPtr&);
FWeakObjectPtr weak_of(UObject*);
std::string name(FName);
std::string name(const UObject*);

inline std::string name(const UClass* c) {
    return name(reinterpret_cast<const UObject*>(c));
}

inline std::string name(const UStruct* s) {
    return name(reinterpret_cast<const UObject*>(s));
}

inline std::string name(const UFunction* f) {
    return name(reinterpret_cast<const UObject*>(f));
}

std::string path(const UObject*);
std::string full_name(const UObject*);
UObject* find(std::string_view object_path);
UClass* find_class(std::string_view object_path);
bool is_a(const UObject*, const UClass*);
UStruct* super_of(const UStruct*);
UObject* default_object(const UClass*);
FName make_name(std::string_view text);

// Validated against GUObjectArray serial numbers.
class Weak {
    UObject* object = nullptr;
    int32_t index = -1, serial = 0;

public:
    Weak() = default;
    Weak(UObject*);
    UObject* get() const;

    explicit operator bool() const {
        return get() != nullptr;
    }

    bool operator==(const Weak& o) const {
        return index == o.index && serial == o.serial && object == o.object;
    }

    void reset() {
        *this = Weak{};
    }
};

FProperty* find_property(const UStruct*, std::string_view name);
UFunction* find_function(const UStruct*, std::string_view name);
int32_t property_offset(const FProperty*);
int32_t property_size(const FProperty*);
std::string property_type(const FProperty*);
bool bool_value(const void* container, const FProperty*);
void set_bool_value(void* container, const FProperty*, bool);
UClass* object_property_class(const FProperty*);
const FProperty* array_inner(const FProperty*);

// nullptr if the member is missing or has another size.
void* member(UObject*, std::string_view name, size_t expected_size);

template <class T> T* get(UObject* object, std::string_view name) {
    return static_cast<T*>(member(object, name, sizeof(T)));
}

bool get_bool(UObject*, std::string_view name, bool fallback = false);
bool set_bool(UObject*, std::string_view name, bool value);
UObject* get_object(UObject*, std::string_view name);

void process_event(UObject*, UFunction*, void* parameters);
void free_memory(void*);

class Call {
    UObject* self = nullptr;
    UFunction* function = nullptr;
    std::vector<uint8_t> storage;
    uint8_t* buffer = nullptr;
    std::string failure;
    void* param(std::string_view name, size_t size);

public:
    Call(UObject* self, std::string_view function_name);
    Call(UObject* self, UFunction*);

    bool valid() const {
        return function && failure.empty();
    }

    const std::string& error() const {
        return failure;
    }

    template <class T> Call& arg(std::string_view name, const T& value) {
        if (auto p = param(name, sizeof(T)))
            std::memcpy(p, &value, sizeof(T));
        return *this;
    }

    Call& arg(std::string_view name, bool value);

    Call& arg(std::string_view name, UObject* value) {
        return arg<UObject*>(name, value);
    }

    // For opaque structs (soft paths and pointers) copied between calls.
    Call& arg_bytes(std::string_view name, const std::vector<uint8_t>& value) {
        if (auto p = param(name, value.size()))
            std::memcpy(p, value.data(), value.size());
        return *this;
    }

    std::vector<uint8_t> out_bytes(std::string_view name);
    bool run();

    template <class T> T out(std::string_view name) {
        T value{};
        if (auto p = param(name, sizeof(T)))
            std::memcpy(&value, p, sizeof(T));
        return value;
    }

    bool out_bool(std::string_view name);

    template <class T> T ret() {
        return out<T>("ReturnValue");
    }
};

UObject* call_object(UObject* self, std::string_view function);
bool call_bool(UObject* self, std::string_view function);
} // namespace ue
