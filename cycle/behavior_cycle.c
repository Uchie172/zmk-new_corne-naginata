#define DT_DRV_COMPAT uchie_behavior_cycle
#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#include "cursor.h"
#include "tile_preview.h"

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)
struct cycle {
    const struct zmk_behavior_binding *choices;
    size_t count;
    const uint8_t *layers;
    size_t layer_count;
    size_t cursor;
    // Keep the key-up target even if NAV is released during a tap.
    const struct zmk_behavior_binding *held;
};

static int cycle_press(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    struct cycle *c = zmk_behavior_get_binding(binding->behavior_dev)->data;
    if (c->held || binding->param1 > 1) {
        return -EINVAL;
    }
    c->held = &c->choices[cycle_step(&c->cursor, c->count, binding->param1)];
    int result = zmk_behavior_invoke_binding(c->held, event, true);
#if IS_ENABLED(CONFIG_NICE_VIEW_WIDGET_STATUS)
    if (result >= 0 && c->layer_count == 1 && zmk_keymap_layer_active(c->layers[0])) {
        tile_preview_update(c->layers[0], c->cursor);
    }
#endif
    return result;
}

static int cycle_release(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    struct cycle *c = zmk_behavior_get_binding(binding->behavior_dev)->data;
    const struct zmk_behavior_binding *key = c->held;
    c->held = NULL;
    return key ? zmk_behavior_invoke_binding(key, event, false) : ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api cycle_api = {
    .binding_pressed = cycle_press,
    .binding_released = cycle_release,
};

#define CYCLE_DEFINE(n)                                                         \
    static const struct zmk_behavior_binding choices_##n[] = {                   \
        LISTIFY(DT_INST_PROP_LEN(n, bindings), ZMK_KEYMAP_EXTRACT_BINDING,      \
                (,), DT_DRV_INST(n))                                            \
    };                                                                          \
    BUILD_ASSERT(ARRAY_SIZE(choices_##n) > 0);                                   \
    static const uint8_t layers_##n[] = DT_INST_PROP(n, reset_layers);           \
    static struct cycle cycle_##n = {                                           \
        .choices = choices_##n, .count = ARRAY_SIZE(choices_##n),                \
        .layers = layers_##n, .layer_count = ARRAY_SIZE(layers_##n),             \
    };                                                                          \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, &cycle_##n, NULL, POST_KERNEL,        \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &cycle_api);

DT_INST_FOREACH_STATUS_OKAY(CYCLE_DEFINE)

#define CYCLE_REF(n) &cycle_##n,
static struct cycle *const cycles[] = {DT_INST_FOREACH_STATUS_OKAY(CYCLE_REF)};

static int cycle_layer(const zmk_event_t *eh) {
    const struct zmk_layer_state_changed *ev = as_zmk_layer_state_changed(eh);
    for (size_t i = 0; i < ARRAY_SIZE(cycles); i++) {
        struct cycle *c = cycles[i];
        for (size_t j = 0; j < c->layer_count; j++) {
            if (ev->layer == c->layers[j]) {
                c->cursor = 0;
#if IS_ENABLED(CONFIG_NICE_VIEW_WIDGET_STATUS)
                tile_preview_update(ev->layer, 0);
#endif
                break;
            }
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(cycle_nav, cycle_layer);
ZMK_SUBSCRIPTION(cycle_nav, zmk_layer_state_changed);
#endif
