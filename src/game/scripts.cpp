#include "game/scripts.h"

#include "game/addresses.h"

#include <windows.h>
#include <array>
#include <cstring>

namespace hff {

bool ScriptNameMatches(const char* name, const char* expected) {
    std::array<char, kRunningScriptNameSize + 1> buffer{};
    std::memcpy(buffer.data(), name, kRunningScriptNameSize);
    return _stricmp(buffer.data(), expected) == 0;
}

uintptr_t FirstRunningScript() {
    const auto queueHead = *reinterpret_cast<const uintptr_t*>(kScriptQueueOperand);
    return queueHead ? *reinterpret_cast<const uintptr_t*>(queueHead) : 0;
}

namespace {
// No pointers survive the callback phase. Keep the first script with each
// name, matching the original linked-list search. Bound malformed lists.
constexpr size_t kMaxScripts = 4096;
struct Entry {
    uintptr_t script;
    uintptr_t next;
};
std::array<Entry, kMaxScripts> g_scripts{};
std::array<uintptr_t, 256> g_heads{};
size_t g_count{};
bool g_snapshot{};

uint8_t NameHash(const char* name) {
    uint8_t hash = 0;
    for (size_t i = 0; i < kRunningScriptNameSize && name[i]; ++i) {
        hash = static_cast<uint8_t>(hash * 33 + (name[i] | 32));
    }
    return hash;
}

const char* Name(uintptr_t script) {
    return reinterpret_cast<const char*>(script + kRunningScriptNameOffset);
}
} // namespace

void BeginScriptSnapshot() {
    g_count = 0;
    g_snapshot = true;
    g_heads.fill(0);
    __try {
        for (auto script = FirstRunningScript(); script && g_count < kMaxScripts;
             script = *reinterpret_cast<const uintptr_t*>(script)) {
            g_scripts[g_count++] = {script, 0};
        }
        for (size_t i = g_count; i; --i) {
            auto& item = g_scripts[i - 1];
            auto& head = g_heads[NameHash(Name(item.script))];
            item.next = head;
            head = i;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_count = 0;
        g_heads.fill(0);
    }
}

void EndScriptSnapshot() {
    g_snapshot = false;
    g_count = 0;
}

void VisitRunningScripts(ScriptVisitor visitor, void* context) {
    for (size_t i = 0; i < g_count; ++i) {
        visitor(g_scripts[i].script, context);
    }
}

uintptr_t FindRunningScript(const char* name) {
    if (g_snapshot) {
        for (auto i = g_heads[NameHash(name)]; i; i = g_scripts[i - 1].next) {
            const auto script = g_scripts[i - 1].script;
            if (ScriptNameMatches(Name(script), name)) { return script; }
        }
        return 0;
    }
    // Radio checks also run outside the callback phase.
    size_t remaining = kMaxScripts;
    for (auto script = FirstRunningScript(); script && remaining--;
         script = *reinterpret_cast<const uintptr_t*>(script)) {
        if (ScriptNameMatches(Name(script), name)) { return script; }
    }
    return 0;
}

} // namespace hff
