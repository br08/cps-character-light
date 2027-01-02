// cps::log for a plugin: messages go to CPS through api->log, with the plugin as their source.
#include "cps_log.hpp"
#include <Windows.h>
#include <eh.h>
#include <stdexcept>

namespace cps::log {
namespace {
const cps_api* log_api = nullptr;
cps_client log_client = 0;

std::string module_offset(const void* address) {
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            static_cast<LPCWSTR>(address), &module))
        return std::format("{}", address);
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(module, path, MAX_PATH);
    std::wstring name(path);
    name = name.substr(name.find_last_of(L"\\/") + 1);
    char narrow[MAX_PATH]{};
    WideCharToMultiByte(CP_UTF8, 0, name.c_str(), -1, narrow, MAX_PATH, nullptr, nullptr);
    return std::format("{}+{:#x}", narrow, reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(module));
}

void translator(unsigned code, EXCEPTION_POINTERS* info) {
    auto record = info ? info->ExceptionRecord : nullptr;
    std::string detail = record ? module_offset(record->ExceptionAddress) : "unknown address";
    if (record && code == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        detail += std::format(" ({} {:#x})", record->ExceptionInformation[0] == 1 ? "writing" : "reading",
                              record->ExceptionInformation[1]);
    throw std::runtime_error(std::format("structured exception {:#x} at {}", code, detail));
}
} // namespace

void translate_structured_exceptions() {
    _set_se_translator(translator);
}

void bind(const cps_api* api, cps_client self) {
    log_api = api;
    log_client = self;
}

void write(std::string_view level, std::string_view message) {
    int index = level == "warn"    ? CPS_LOG_WARNING
                : level == "error" ? CPS_LOG_ERROR
                : level == "debug" ? CPS_LOG_DEBUG
                                   : CPS_LOG_INFO;
    if (log_api)
        log_api->log(log_client, index, std::string(message).c_str());
}
} // namespace cps::log
