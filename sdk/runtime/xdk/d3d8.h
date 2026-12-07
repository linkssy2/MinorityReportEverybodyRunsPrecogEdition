#pragma once
#include <mutex>

#include "gpu/state.h"

namespace d3d {

gpu::State& State();
std::recursive_mutex& Lock();
// At a complete draw boundary, drain pending console draws before changing host state.
std::array<float, 4> SwapDrawAccent(const std::array<float, 4>& accent);
// End one complete native scene, before its HUD or the next context.
void FinishDrawOutline();
void ApplyAmbientOcclusion(const std::array<float, 16>& projection);

}  // namespace d3d
