#pragma once
#include <cstdint>
#include <cstring>

namespace pc_save_text {
// Original supported XBE .data string; patch only the loaded copy, before localization.
inline constexpr uint32_t address = 0x2bd638;
inline constexpr char original[] = "Autoloading Minority Report saved game data. Please don't turn off your Xbox console.";
inline constexpr char replacement[] = "Autoloading Minority Report saved game data. Please don't turn off your PC.";
static_assert(sizeof(replacement) <= sizeof(original));
inline bool Apply(uint8_t* base) {
    if (std::memcmp(base + address, original, sizeof(original))) return false;
    std::memset(base + address, 0, sizeof(original));
    std::memcpy(base + address, replacement, sizeof(replacement));
    return true;
}
}
