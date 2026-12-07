#include "app/app.h"
#include "core/log.h"
#include "cpu/x86_context.h"

void MinorityPacingDivisor(X86Context& ctx, uint8_t*) {
    const uint32_t cap = app::Get().fps_cap;
    const uint32_t original = ctx.eax;
    // Before TEST EAX,EAX at 0x1E559C: the original zero path skips only the
    // vblank wait and still calls Swap. Let the host pacer own this wait,
    // including no wait for unlimited. The game's elapsed-time clock is unchanged.
    if ((cap == 0 || cap >= 60) && original == 2) ctx.eax = 0;
    static uint32_t last_cap = UINT32_MAX, last_original = UINT32_MAX;
    if (cap != last_cap || original != last_original) {
        LOGR("PACING requested_cap=%u original_divisor=%u effective_divisor=%u",
             cap, original, ctx.eax);
        last_cap = cap;
        last_original = original;
    }
}
