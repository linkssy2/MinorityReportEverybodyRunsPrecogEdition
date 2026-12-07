#pragma once
#include <cstdint>

// Read-only HUD projection of an existing owned magazine. Native total stays authoritative.
bool MinorityWeaponAmmoDisplay(uint8_t* base, uint32_t weapon, uint32_t component,
                              int native_capacity, int& loaded, int& reserve);
// Remove only contextual native X contributions; preserve the independent PC grab action.
bool MinorityPcReloadX(uint8_t* base, uint32_t input);
