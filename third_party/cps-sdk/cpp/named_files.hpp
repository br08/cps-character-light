#pragma once
// Named configs kept one per file, <folder>/<name>.json; callers serialise access.
#include <json.hpp>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace named {
using Json = nlohmann::json;
namespace fs = std::filesystem;

inline fs::path utf8(const std::string& text) {
    return fs::path(std::u8string(text.begin(), text.end()));
}

inline std::string text(const fs::path& path) {
    auto u = path.u8string();
    return std::string(u.begin(), u.end());
}

inline std::string lower(std::string s) {
    for (auto& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// "Profile 2" before "Profile 10"; letters ignore case.
inline bool natural_less(const std::string& a, const std::string& b) {
    auto digit = [](char c) {
        return c >= '0' && c <= '9';
    };
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (digit(a[i]) && digit(b[j])) {
            size_t ei = i, ej = j;
            while (ei < a.size() && digit(a[ei]))
                ++ei;
            while (ej < b.size() && digit(b[ej]))
                ++ej;
            auto x = a.substr(i, ei - i), y = b.substr(j, ej - j);
            x.erase(0, std::min(x.find_first_not_of('0'), x.size()));
            y.erase(0, std::min(y.find_first_not_of('0'), y.size()));
            if (x.size() != y.size())
                return x.size() < y.size();
            if (x != y)
                return x < y;
            i = ei;
            j = ej;
            continue;
        }
        auto x = std::tolower(static_cast<unsigned char>(a[i])), y = std::tolower(static_cast<unsigned char>(b[j]));
        if (x != y)
            return x < y;
        ++i;
        ++j;
    }
    if (a.size() - i != b.size() - j)
        return a.size() - i < b.size() - j;
    return a < b;
}

// A valid Windows file name for a config name (no reserved characters, trailing dots or device names).
inline std::string file_stem(const std::string& name) {
    std::string s;
    for (char c : name)
        s += static_cast<unsigned char>(c) < 32 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos
                 ? '_'
                 : c;
    s.erase(0, std::min(s.find_first_not_of(' '), s.size()));
    // Room for " (2).json" within MAX_PATH-friendly lengths; never cut a UTF-8 sequence.
    if (s.size() > 120) {
        size_t cut = 120;
        while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80)
            --cut;
        s.resize(cut);
    }
    while (!s.empty() && (s.back() == '.' || s.back() == ' '))
        s.pop_back();
    if (s.empty())
        return "Unnamed";
    auto base = s.substr(0, s.find('.'));
    while (!base.empty() && base.back() == ' ')
        base.pop_back();
    base = lower(base);
    bool device =
        base == "con" || base == "prn" || base == "aux" || base == "nul" ||
        (base.size() == 4 && (base.starts_with("com") || base.starts_with("lpt")) && base[3] >= '1' && base[3] <= '9');
    return device ? s + "_" : s;
}

struct Entry {
    std::string name;
    Json data; // the file's object, without "name"
    fs::path file;
};

class Folder {
public:
    Folder() = default;

    explicit Folder(fs::path dir) : folder(std::move(dir)) {}

    const fs::path& dir() const {
        return folder;
    }

    // Sorted by name, naturally.
    const std::vector<Entry>& entries() const {
        return list;
    }

    const Entry* find(const std::string& name) const {
        for (auto& e : list)
            if (e.name == name)
                return &e;
        return nullptr;
    }

    // Reads every *.json; returns one line for each file it skipped.
    std::vector<std::string> load() {
        list.clear();
        std::vector<std::string> skipped;
        std::error_code ec;
        if (!fs::is_directory(folder, ec))
            return skipped;
        std::vector<fs::path> files;
        for (auto& e : fs::directory_iterator(folder, ec))
            if (e.is_regular_file(ec) && lower(text(e.path().extension())) == ".json")
                files.push_back(e.path());
        std::sort(files.begin(), files.end());
        for (auto& file : files) {
            auto label = text(file.filename());
            Json j;
            try {
                std::ifstream in(file, std::ios::binary);
                std::stringstream bytes;
                bytes << in.rdbuf();
                j = Json::parse(bytes.str());
            } catch (const std::exception& e) {
                skipped.push_back("Skipped " + label + ": " + e.what());
                continue;
            }
            if (!j.is_object()) {
                skipped.push_back("Skipped " + label + ": not a JSON object");
                continue;
            }
            Entry e{text(file.stem()), j, file};
            if (auto n = j.find("name"); n != j.end() && n->is_string() && !n->get<std::string>().empty())
                e.name = n->get<std::string>();
            e.data.erase("name");
            if (auto same = find(e.name)) {
                skipped.push_back("Skipped " + label + ": " + text(same->file.filename()) + " has the same name");
                continue;
            }
            list.push_back(std::move(e));
        }
        sort();
        return skipped;
    }

    // Creates or replaces name's file.
    bool save(const std::string& name, const Json& data, std::string& error) {
        if (name.empty()) {
            error = "Name it first.";
            return false;
        }
        auto existing = find(name);
        auto file = existing ? existing->file : free_file(file_stem(name));
        if (!write(file, name, data, error))
            return false;
        if (auto e = const_cast<Entry*>(find(name))) {
            e->data = without_name(data);
        } else {
            list.push_back({name, without_name(data), file});
            sort();
        }
        return true;
    }

    bool rename(const std::string& from, const std::string& to, std::string& error) {
        auto e = const_cast<Entry*>(find(from));
        if (!e) {
            error = "There is no " + from + ".";
            return false;
        }
        if (to.empty()) {
            error = "Type the new name first.";
            return false;
        }
        if (to == from)
            return true;
        if (find(to)) {
            error = to + " already exists.";
            return false;
        }
        auto target = folder / utf8(file_stem(to) + ".json");
        std::error_code ec;
        // A change of case only: same file on Windows.
        bool same_file = lower(text(target)) == lower(text(e->file));
        if (same_file) {
            fs::rename(e->file, target, ec);
            if (ec) {
                error = "Could not rename " + text(e->file.filename()) + ": " + ec.message();
                return false;
            }
        } else {
            target = free_file(file_stem(to));
        }
        if (!write(target, to, e->data, error))
            return false;
        if (!same_file)
            fs::remove(e->file, ec);
        e->name = to;
        e->file = target;
        sort();
        return true;
    }

    bool remove(const std::string& name, std::string& error) {
        auto e = find(name);
        if (!e) {
            error = "There is no " + name + ".";
            return false;
        }
        std::error_code ec;
        fs::remove(e->file, ec);
        if (ec) {
            error = "Could not delete " + text(e->file.filename()) + ": " + ec.message();
            return false;
        }
        std::erase_if(list, [&](auto& x) { return x.name == name; });
        return true;
    }

private:
    fs::path folder;
    std::vector<Entry> list;

    void sort() {
        std::sort(list.begin(), list.end(), [](auto& a, auto& b) { return natural_less(a.name, b.name); });
    }

    static Json without_name(Json data) {
        if (!data.is_object())
            data = Json::object();
        data.erase("name");
        return data;
    }

    // <stem>.json, or <stem> (2).json and up when another config already has that file.
    fs::path free_file(const std::string& stem) const {
        std::error_code ec;
        auto file = folder / utf8(stem + ".json");
        for (int n = 2; fs::exists(file, ec); ++n)
            file = folder / utf8(stem + " (" + std::to_string(n) + ").json");
        return file;
    }

    // The display name goes inside only when the file name could not hold it.
    bool write(const fs::path& file, const std::string& name, const Json& data, std::string& error) const {
        auto j = without_name(data);
        if (text(file.stem()) != name)
            j["name"] = name;
        std::error_code ec;
        fs::create_directories(folder, ec);
        auto temporary = file;
        temporary += ".tmp";
        {
            std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
            out << j.dump(2) << '\n';
            if (!out) {
                error = "Could not write " + text(file.filename());
                return false;
            }
        }
        fs::rename(temporary, file, ec);
        if (ec) {
            fs::remove(temporary, ec);
            error = "Could not write " + text(file.filename());
            return false;
        }
        return true;
    }
};
} // namespace named
