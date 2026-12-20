#pragma once

#include "core/patch.h"

namespace hff {

bool EnsurePhysicalStepHooks(PatchSet& patches);
void RunPhysicalStep(const DetourPatch& patch, void* physical, bool tick);

} // namespace hff
