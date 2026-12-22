#include "core/fixes.h"

#include "core/config.h"
#include "core/log.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

namespace hff {

namespace {

struct InstallSummary {
    size_t installed{};
    size_t failed{};
    size_t disabled{};
    size_t pending{};
    size_t delegated{};
    size_t partial{};
};

InstallSummary g_installSummary{};
std::atomic<bool> g_fixesInstalled{};

void LogDisabled(const char* name, const char* reason) {
    std::string message(name);
    message += reason;
    Log(message.c_str());
}

} // namespace

void InstallFix(const char* section, const char* key, const char* name,
                bool (*installer)(), bool defaultOn) {
    if (ReadSetting(section, key, defaultOn)) {
        const auto pending = g_installSummary.pending;
        const auto partial = g_installSummary.partial;
        const auto delegated = g_installSummary.delegated;
        const bool ok = installer();
        if (pending == g_installSummary.pending && partial == g_installSummary.partial
            && delegated == g_installSummary.delegated) {
            CountInstall(ok);
        }
        return;
    }
    ++g_installSummary.disabled;
    LogDisabled(name, " disabled by configuration.");
}

void CountInstall(bool installed) {
    if (installed) {
        ++g_installSummary.installed;
    } else {
        ++g_installSummary.failed;
    }
}

void CountDisabled(size_t fixes, const char* message) {
    g_installSummary.disabled += fixes;
    Log(message);
}

void CountPending() { ++g_installSummary.pending; }
void CountDelegated() { ++g_installSummary.delegated; }
void CountPartial() { ++g_installSummary.partial; }

void CompletePending(Outcome outcome) {
    if (g_installSummary.pending) { --g_installSummary.pending; }
    switch (outcome) {
    case Outcome::installed: CountInstall(true); break;
    case Outcome::failed: CountInstall(false); break;
    case Outcome::delegated: CountDelegated(); break;
    case Outcome::partial: CountPartial(); break;
    }
    if (FixesInstalled()) { LogInstallSummary(); }
}

void LogInstallSummary() {
    char summary[224];
    const auto& s = g_installSummary;
    std::snprintf(summary, sizeof(summary),
                  "Installation summary: %zu installed, %zu failed, %zu disabled by configuration, "
                  "%zu pending, %zu delegated, %zu partial.",
                  s.installed, s.failed, s.disabled, s.pending, s.delegated, s.partial);
    Log(summary);
}

void MarkFixesInstalled() {
    g_fixesInstalled.store(true, std::memory_order_release);
}

bool FixesInstalled() {
    return g_fixesInstalled.load(std::memory_order_acquire);
}

} // namespace hff
