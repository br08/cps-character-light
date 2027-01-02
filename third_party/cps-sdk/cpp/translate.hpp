#pragma once
// A C++ plugin's text in the player's language, from the Locale/<code>.json files in its bundle (SDK.md,
// "Languages"). Call cps::lang::start in cps_plugin_load; until then, and on a CPS without translate, the
// English shows.
#include <cps_api.h>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>

namespace cps::lang {
inline const cps_api* api = nullptr;
inline cps_client self = 0;

inline void start(const cps_api* host, cps_client client) {
    api = host;
    self = client;
}

// The text for an id, else english. Any thread; the text lives until the plugin unloads.
inline const char* tr(const char* id, const char* english) {
    bool available = api && api->size >= offsetof(cps_api, translate) + sizeof(api->translate) && api->translate;
    // translate hands the key itself back when no file has it.
    auto text = available ? api->translate(self, id) : id;
    return text == id ? english : text;
}

// Marks text kept and shown later (a status, a label) so the locale tools list it; translated() shows it.
constexpr const char* mark(const char* id, const char* english) {
    return (void)id, english;
}

// Kept text in the player's language: CPS finds its id by its English in the plugin's default-language file.
inline std::string translated(const std::string& english) {
    bool available = api && api->size >= offsetof(cps_api, translate) + sizeof(api->translate) && api->translate;
    return available ? std::string(api->translate(self, english.c_str())) : english;
}

// A translated std::format pattern; a translation with other placeholders falls back to the English.
template <class... Args> std::string trf(const char* id, std::string_view english, const Args&... args) {
    std::string source(english);
    std::string pattern = tr(id, source.c_str());
    try {
        return std::vformat(pattern, std::make_format_args(args...));
    } catch (const std::format_error&) {
        return std::vformat(source, std::make_format_args(args...));
    }
}
} // namespace cps::lang
