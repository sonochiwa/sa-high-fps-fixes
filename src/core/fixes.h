#pragma once

#include <cstddef>

namespace hff {

struct FixSpec {
    const char* section;
    const char* key;
    const char* name;
    bool (*installer)();
    bool defaultOn{true};
};

// Installs the fix when its key is on and counts the result.
void InstallFix(const char* section, const char* key, const char* name,
                bool (*installer)(), bool defaultOn = true);

template <size_t Count>
void InstallFixes(const FixSpec (&fixes)[Count]) {
    for (const auto& fix : fixes) {
        InstallFix(fix.section, fix.key, fix.name, fix.installer,
                   fix.defaultOn);
    }
}

// Counts fixes installed outside InstallFix.
void CountInstall(bool installed);
void CountDisabled(size_t fixes, const char* message);
enum class Outcome { installed, failed, delegated, partial };
void CountPending();
void CompletePending(Outcome outcome);
void CountDelegated();
void CountPartial();
void LogInstallSummary();
// Publish the callback table only after installation completes.
void MarkFixesInstalled();
bool FixesInstalled();

} // namespace hff
