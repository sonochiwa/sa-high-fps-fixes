#pragma once

namespace hff::handling {

bool InstallCarSteeringFix();
bool InstallBikeSteeringFix();
bool InstallPlaneSteeringFix();
// Damage correction retains its original reference if steering is disabled.
float PlaneSteeringStep();
// The share of the gap to the stick a plane's control surfaces close this
// frame, with or without this fix.
float PlaneSteerShare();

} // namespace hff::handling
