#define DT_DRV_COMPAT uchie_behavior_cycle
#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#include "cursor.h"

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)
BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(DT_DRV_COMPAT) == 1);
#define NODE DT_DRV_INST(0)
static const struct zmk_behavior_binding choices[] = {
    LISTIFY(DT_PROP_LEN(NODE, bindings), ZMK_KEYMAP_EXTRACT_BINDING, (,), NODE)
};
BUILD_ASSERT(ARRAY_SIZE(choices) > 0);
static const uint8_t reset_layers[] = DT_PROP(NODE, reset_layers);
static size_t cursor;
// NAV may be released before the queued encoder key-up.
static const struct zmk_behavior_binding *held;

static int cycle_press(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    if (held || binding->param1 > 1) {
        return -EINVAL;
    }
    held = &choices[cycle_step(&cursor, ARRAY_SIZE(choices), binding->param1)];
    return zmk_behavior_invoke_binding(held, event, true);
}

static int cycle_release(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    const struct zmk_behavior_binding *key = held;
    held = NULL;
    return key ? zmk_behavior_invoke_binding(key, event, false) : ZMK_BEHAVIOR_OPAQUE;
}

static int cycle_layer(const zmk_event_t *eh) {
    const struct zmk_layer_state_changed *ev = as_zmk_layer_state_changed(eh);
    for (size_t i = 0; i < ARRAY_SIZE(reset_layers); i++) {
        if (ev->layer == reset_layers[i]) {
            cursor = 0;
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(cycle_nav, cycle_layer);
ZMK_SUBSCRIPTION(cycle_nav, zmk_layer_state_changed);

static const struct behavior_driver_api cycle_api = {
    .binding_pressed = cycle_press,
    .binding_released = cycle_release,
};
BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &cycle_api);
#endif
