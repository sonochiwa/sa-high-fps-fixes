#pragma once

#include "core/patch.h"

namespace hff::vehicles {

bool InstallRoofRockingFix();
bool ProcessRoofPart(const DetourPatch& patch, void* physical);

} // namespace hff::vehicles
