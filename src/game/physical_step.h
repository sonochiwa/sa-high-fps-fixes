#pragma once

#include "core/patch.h"

namespace hff {

bool EnsurePhysicalStepHooks(PatchSet& patches);
void RunPhysicalStep(void* process, void* physical, bool tick);
inline void RunPhysicalStep(const DetourPatch& patch, void* physical, bool tick) {
    RunPhysicalStep(patch.gateway, physical, tick);
}

} // namespace hff
