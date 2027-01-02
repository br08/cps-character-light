#pragma once
// Logging for the C++ helpers in sdk/cpp. A plugin links plugin_log.cpp and calls bind(); CPS has its own.
#include <cps_api.h>
#include <format>
#include <string>
#include <string_view>

namespace cps::log {
// plugin_log.cpp: messages go to api->log with the plugin as their source.
void bind(const cps_api* api, cps_client self);
// "info", "warn", "error" or "debug".
void write(std::string_view level, std::string_view message);

inline void info(std::string_view message) {
    write("info", message);
}

inline void warn(std::string_view message) {
    write("warn", message);
}

inline void error(std::string_view message) {
    write("error", message);
}

template <class... A> void infof(std::format_string<A...> f, A&&... a) {
    info(std::format(f, std::forward<A>(a)...));
}

template <class... A> void warnf(std::format_string<A...> f, A&&... a) {
    warn(std::format(f, std::forward<A>(a)...));
}

template <class... A> void errorf(std::format_string<A...> f, A&&... a) {
    error(std::format(f, std::forward<A>(a)...));
}

// Rethrows SEH faults on this thread as std::runtime_error with module and offset; needs /EHa.
void translate_structured_exceptions();
} // namespace cps::log
