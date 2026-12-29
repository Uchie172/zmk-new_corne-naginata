#pragma once
#include "orbit.h"
#include "motion.h"
// Called only from the display queue. Start once, when the first logo is ready.
static void orbit_tick(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(orbit_timer, orbit_tick);
static int boot_frame(bool ready) {
    static int64_t start = -1;
    static bool done;
    if (done || !ready) return ORBIT_END;
    int64_t now = k_uptime_get();
    if (start < 0) start = now;
    int64_t elapsed = now - start;
    if (elapsed >= (SADIE_FRAMES + ORBIT_END) * ORBIT_MS) {
        done = true;
        return ORBIT_END;
    }
    k_work_reschedule_for_queue(zmk_display_work_q(), &orbit_timer,
                                K_MSEC(ORBIT_MS - elapsed % ORBIT_MS));
    return elapsed / ORBIT_MS - SADIE_FRAMES;
}
