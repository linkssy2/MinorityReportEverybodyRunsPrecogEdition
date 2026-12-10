#pragma once
#include <cstdlib>

namespace diag {
#ifdef XBE_QUIET_RELEASE
inline constexpr bool Enabled = false;
#else
inline constexpr bool Enabled = true;
#endif
inline const char* Environment(const char* name) {
#ifdef XBE_QUIET_RELEASE
    return nullptr;
#else
    return std::getenv(name);
#endif
}
}
