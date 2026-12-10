#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include <cstdlib>
#include <cstring>

// Only the unarmed ground-quad tail; native reticle updates and gun HUD stay intact.
bool MinorityShoulderHideFootMarker(X86Context&, uint8_t*) {
    if (!pc::ShoulderCameraEnabled()) return false;
    static const bool trace = [] { const char* v=diag::Environment("MR_CAMERA_TRACE"); return v&&!std::strcmp(v,"1"); }();
    static unsigned rows = 0;
    if (trace && rows < 3) { ++rows; LOGR("CAMERA event=manual_lock_foot_marker suppressed=1"); }
    return true;
}
