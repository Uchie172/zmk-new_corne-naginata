#include "notice.h"
#include <zmk/rgb_underglow.h>

// Observe the absolute commands sent by the split RGB behavior after conversion.
// The original functions still perform the update and return their own status.
#define RGB_NOTICE(fn, type, kind)                                          \
    int __real_zmk_rgb_underglow_##fn(type arg);                            \
    int __wrap_zmk_rgb_underglow_##fn(type arg) {                           \
        int rc = __real_zmk_rgb_underglow_##fn(arg);                        \
        if (rc == 0) show_notice(kind);                                     \
        return rc;                                                         \
    }

RGB_NOTICE(select_effect, int, NOTICE_RGB)
RGB_NOTICE(set_hsb, struct zmk_led_hsb, NOTICE_RGB)
RGB_NOTICE(change_spd, int, arg > 0 ? NOTICE_FASTER : NOTICE_SLOWER)

int __real_zmk_rgb_underglow_on(void);
int __wrap_zmk_rgb_underglow_on(void) {
    int rc = __real_zmk_rgb_underglow_on();
    if (rc == 0) show_notice(NOTICE_RGB);
    return rc;
}
int __real_zmk_rgb_underglow_off(void);
int __wrap_zmk_rgb_underglow_off(void) {
    int rc = __real_zmk_rgb_underglow_off();
    if (rc == 0) show_notice(NOTICE_RGB);
    return rc;
}
