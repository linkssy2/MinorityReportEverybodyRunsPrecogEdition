#include "cpu/x86_context.h"

// Native body+140 is optional; retain the command query and melee continuation
// when the procedural skeleton controller was never created.
bool MinorityMeleeMissingProcedural(X86Context& ctx, uint8_t*) {
    return ctx.esi == 0;
}
