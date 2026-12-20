#pragma once

#include <string>

namespace hff {

// Physics values: 0 skips installation, -1 inherits targetFPS, positive values override it.
constexpr int kInheritFPS = -1;

// Create a missing INI. Read existing files without rewriting them.
void PrepareConfig(const std::wstring& path, const std::wstring& logPath);
bool ReadSetting(const char* section, const char* key, bool defaultValue);
int ReadNumber(const char* section, const char* key, int defaultValue);
int ReadStrength(const char* key);
// Logs unknown keys and every warning collected while reading.
void ReportConfigWarnings();

} // namespace hff
