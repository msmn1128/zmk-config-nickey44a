/*
 * SPDX-License-Identifier: MIT
 *
 * One-finger scroll must not turn into a drag. The TPS43 driver presses the
 * left button when the finger rests for hold-time, and releases it when the
 * finger is lifted. While a scroll layer is active, that press is dropped.
 *
 * A tap uses the same button, but the driver sends its press and release
 * together. So the press is held back until the release shows which one it was.
 *
 * Use this in the base input-processors, not in a layer override: it must also
 * see the release when the layer changed in between.
 */
#define DT_DRV_COMPAT zmk_input_processor_scroll_layer_hold

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#include <drivers/input_processor.h>
#include <zmk/endpoints.h>
#include <zmk/hid.h>
#include <zmk/keymap.h>

struct scroll_layer_hold_config {
    uint16_t button_code;
    uint8_t button;
    const int32_t *layers;
    size_t layers_len;
    int32_t tap_ms;
};

struct scroll_layer_hold_data {
    bool held_back;
    int64_t pressed_ms;
};

static bool scroll_layer_active(const struct scroll_layer_hold_config *cfg) {
    for (size_t i = 0; i < cfg->layers_len; i++) {
        if (zmk_keymap_layer_active(cfg->layers[i])) {
            return true;
        }
    }
    return false;
}

static int handle_event(const struct device *dev, struct input_event *event, uint32_t param1,
                        uint32_t param2, struct zmk_input_processor_state *state) {
    ARG_UNUSED(param1);
    ARG_UNUSED(param2);
    ARG_UNUSED(state);
    struct scroll_layer_hold_data *data = dev->data;
    const struct scroll_layer_hold_config *cfg = dev->config;

    if (event->type != INPUT_EV_KEY || event->code != cfg->button_code) {
        return ZMK_INPUT_PROC_CONTINUE;
    }

    if (event->value != 0) {
        data->held_back = scroll_layer_active(cfg);
        data->pressed_ms = k_uptime_get();
        return data->held_back ? ZMK_INPUT_PROC_STOP : ZMK_INPUT_PROC_CONTINUE;
    }

    if (!data->held_back) {
        /* The press went through, so the release must too. */
        return ZMK_INPUT_PROC_CONTINUE;
    }
    data->held_back = false;

    if (k_uptime_get() - data->pressed_ms > cfg->tap_ms) {
        return ZMK_INPUT_PROC_STOP;
    }

    /* A tap: send the press now. The listener sends the release after this. */
    zmk_hid_mouse_button_press(cfg->button);
    zmk_endpoints_send_mouse_report();
    return ZMK_INPUT_PROC_CONTINUE;
}

static const struct zmk_input_processor_driver_api api = {.handle_event = handle_event};

#define CHECK_LAYER(node_id, prop, idx)                                                            \
    BUILD_ASSERT(DT_PROP_BY_IDX(node_id, prop, idx) >= 0 &&                                        \
                     DT_PROP_BY_IDX(node_id, prop, idx) < ZMK_KEYMAP_LAYERS_LEN,                   \
                 "invalid layer");

#define CREATE_INSTANCE(n)                                                                         \
    DT_INST_FOREACH_PROP_ELEM(n, layers, CHECK_LAYER)                                              \
    BUILD_ASSERT(DT_INST_PROP(n, button) >= 0 &&                                                   \
                     DT_INST_PROP(n, button) < ZMK_HID_MOUSE_NUM_BUTTONS,                          \
                 "invalid button");                                                                \
    static struct scroll_layer_hold_data data_##n;                                                 \
    static const int32_t layers_##n[] = DT_INST_PROP(n, layers);                                   \
    static const struct scroll_layer_hold_config config_##n = {                                    \
        .button_code = DT_INST_PROP(n, button_code),                                               \
        .button = DT_INST_PROP(n, button),                                                         \
        .layers = layers_##n,                                                                      \
        .layers_len = ARRAY_SIZE(layers_##n),                                                      \
        .tap_ms = DT_INST_PROP(n, tap_ms),                                                         \
    };                                                                                             \
    DEVICE_DT_INST_DEFINE(n, NULL, NULL, &data_##n, &config_##n, POST_KERNEL,                      \
                          CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);

DT_INST_FOREACH_STATUS_OKAY(CREATE_INSTANCE)

#endif
