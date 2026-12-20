#pragma once

#include "core/patch.h"

namespace hff::vehicles {

bool InstallRoofRockingFix();
bool InstallParkedCarSteps();
bool ProcessCarPart(const DetourPatch& patch, void* physical);

} // namespace hff::vehicles
