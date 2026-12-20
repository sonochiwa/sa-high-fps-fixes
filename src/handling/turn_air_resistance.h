#pragma once

namespace hff::handling {

bool InstallTurnAirResistanceFix();
bool InstallAirborneRotationFix();
bool InstallAircraftTurnResistanceFix();
// The boat handling fix's share of the `0.99`: boats shed their turn at the
// configured boat rate.
bool InstallBoatTurnResistance();

} // namespace hff::handling
