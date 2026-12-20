#include "core/config.h"

#include "core/log.h"
#include "core/module.h"
#include "resource.h"

#include <windows.h>

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

namespace hff {

namespace {

using Settings = std::map<std::string, int>;
Settings g_settings;
std::vector<std::string> g_warnings;

std::string DefaultIniText() {
    const auto resource = FindResourceW(g_module, MAKEINTRESOURCEW(IDR_DEFAULT_INI), RT_RCDATA);
    if (!resource) {
        return {};
    }
    const auto handle = LoadResource(g_module, resource);
    const auto* data = handle ? static_cast<const char*>(LockResource(handle)) : nullptr;
    return data ? std::string(data, SizeofResource(g_module, resource)) : std::string{};
}

bool ReadFileText(const std::wstring& path, std::string& data) {
    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input) {
        return false;
    }
    std::ostringstream bytes;
    bytes << input.rdbuf();
    data = bytes.str();
    return !input.bad() && input.peek() == EOF;
}

std::string SettingId(std::string name) {
    for (char& ch : name) {
        if (ch >= 'A' && ch <= 'Z') {
            ch += 'a' - 'A';
        }
    }
    return name;
}

std::string Trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r");
    return first == s.npos ? "" : s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}

// The embedded INI defines every key and its fallback value.
using Entries = std::map<std::string, std::string>;

Entries Parse(const std::string& text, const std::string& file) {
    Entries entries;
    std::istringstream input(text);
    std::string raw, section;
    while (std::getline(input, raw)) {
        if (raw.compare(0, 3, "\xef\xbb\xbf") == 0) {
            raw.erase(0, 3);
        }
        const auto code = Trim(raw.substr(0, raw.find('#')));
        if (code.empty()) {
            continue;
        }
        const auto eq = code.find('=');
        if (code.front() == '[' && code.back() == ']') {
            section = Trim(code.substr(1, code.size() - 2));
        } else if (eq != code.npos && !section.empty()) {
            const auto id = SettingId(section + "." + Trim(code.substr(0, eq)));
            if (!entries.insert_or_assign(id, Trim(code.substr(eq + 1))).second) {
                g_warnings.push_back(file + " - Duplicate setting " + id + ", using the last occurrence.");
            }
        } else {
            g_warnings.push_back(file + " - Expected [section] or key = value, found " + code);
        }
    }
    return entries;
}

bool Integer(const std::string& value, int low, int high, int& out) {
    if (value.empty() || value.find_first_not_of("0123456789") != value.npos) {
        return false;
    }
    char* end{};
    errno = 0;
    const auto parsed = std::strtol(value.c_str(), &end, 10);
    if (*end || errno == ERANGE || parsed < low || parsed > high) {
        return false;
    }
    out = static_cast<int>(parsed);
    return true;
}

void Apply(const std::string& file, const Entries& schema, const Entries& entries) {
    for (const auto& [id, preset] : schema) {
        const auto found = entries.find(id);
        const bool present = found != entries.end();
        const bool physics = id.rfind("physics.", 0) == 0;
        const bool cap = id.rfind("framerate.", 0) == 0;
        const bool duration = id.rfind("response.", 0) == 0;
        const bool strength = id.rfind("tuning.", 0) == 0;
        int& result = g_settings[id];
        const bool boolean = preset == "true" || preset == "false";
        result = boolean ? (preset == "true") :
            preset == "inherit" ? kInheritFPS : std::atoi(preset.c_str());
        if (!present) {
            continue;
        }
        auto value = SettingId(found->second);
        std::string expected;
        if (boolean) {
            if (value == "true" || value == "false") {
                result = value == "true";
                continue;
            }
            expected = "true or false";
        } else {
            if (physics && value == "inherit") {
                result = kInheritFPS;
                continue;
            }
            if ((physics || cap || duration) && value == "off") {
                result = 0;
                continue;
            }
            const int low = strength ? 0 : duration ? 10 : cap ? 20 : 30;
            const int high = strength ? 100 : duration ? 10000 : id == "physics.parachuteflight" ? 120 : 1000;
            if (strength && !value.empty() && value.back() == '%') {
                value = Trim(value.substr(0, value.size() - 1));
            }
            if (Integer(value, low, high, result)) {
                continue;
            }
            expected = std::to_string(low) + "-" + std::to_string(high) + (strength ? "%" : duration ? " ms" : " FPS");
            if (physics || cap || duration) {
                expected += physics ? ", inherit or off" : " or off";
            }
        }
        g_warnings.push_back(file + " - Invalid " + id + "='" + found->second +
                             "', expected " + expected + ", using " + preset + ".");
    }
    for (const auto& entry : entries) {
        if (!schema.count(entry.first)) {
            g_warnings.push_back(file + " - Unknown setting " + entry.first + "='" + entry.second + "'.");
        }
    }
}

// Publish the complete template only if the destination is still absent.
bool CreateDefaultIni(const std::wstring& path, const std::string& text) {
    const auto temp = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written{};
    const bool ok = WriteFile(file, text.data(), static_cast<DWORD>(text.size()),
                              &written, nullptr) && written == text.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (ok && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_WRITE_THROUGH)) {
        return true;
    }
    DeleteFileW(temp.c_str());
    return false;
}

void LoadIni(const std::wstring& path) {
    const auto defaults = DefaultIniText();
    if (path.empty()) {
        g_warnings.push_back("Cannot determine INI path.");
        Apply("HighFpsFixes.ini", Parse(defaults, "defaults"), {});
        return;
    }
    const auto name = path.substr(path.find_last_of(L"\\/") + 1);
    const int size = WideCharToMultiByte(CP_UTF8, 0, name.data(), static_cast<int>(name.size()),
                                         nullptr, 0, nullptr, nullptr);
    std::string file(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, name.data(), static_cast<int>(name.size()),
                        file.data(), size, nullptr, nullptr);
    const auto schema = Parse(defaults, file);
    std::string text;
    const bool missing = GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES
        && GetLastError() == ERROR_FILE_NOT_FOUND;
    if (missing && !defaults.empty()) {
        if (CreateDefaultIni(path, defaults)) {
            text = defaults;
        } else if (!ReadFileText(path, text)) {
            g_warnings.push_back(file + " - Could not create INI, using the supplied preset.");
            text = defaults;
        }
    } else if (!missing && (!ReadFileText(path, text) || text.find('\0') != text.npos)) {
        g_warnings.push_back(file + " - Cannot read INI, using built-in defaults.");
        text.clear();
    }
    if (text.find("# High FPS Fixes v1.") != text.npos) {
        g_warnings.push_back(file + " - Outdated INI. Install the supplied 2.0 files.");
    }
    Apply(file, schema, Parse(text, file));
}

} // namespace

void PrepareConfig(const std::wstring& path, const std::wstring& logPath) {
    g_settings.clear();
    g_warnings.clear();
    LoadIni(path);
    if (ReadSetting("general", "log", false)) {
        OpenLog(logPath);
    }
}

int ReadNumber(const char* section, const char* key, int defaultValue) {
    const auto id = SettingId(std::string(section) + "." + key);
    const auto found = g_settings.find(id);
    if (found == g_settings.end()) {
        Log(("Setting absent from embedded defaults - " + id).c_str());
        return defaultValue;
    }
    return found->second;
}

bool ReadSetting(const char* section, const char* key, bool defaultValue) {
    return ReadNumber(section, key, defaultValue) != 0;
}

int ReadStrength(const char* key) {
    return ReadNumber("tuning", key, 100);
}

void ReportConfigWarnings() {
    for (const auto& warning : g_warnings) {
        Log(warning.c_str());
    }
}

} // namespace hff
