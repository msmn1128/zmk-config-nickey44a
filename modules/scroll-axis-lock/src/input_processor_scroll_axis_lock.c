/*
 * SPDX-License-Identifier: MIT
 *
 * One-finger scroll in both directions: keep each scroll on the axis it started
 * on, so that a vertical scroll does not drift sideways. The axis is chosen
 * again after the finger is lifted or has rested for timeout-ms.
 *
 * Use this on the unscaled movement. The driver sends X and then Y, with the
 * report sync on Y, so the other axis is set to zero and not dropped.
 */
#define DT_DRV_COMPAT zmk_input_processor_scroll_axis_lock

#include <stdlib.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#include <drivers/input_processor.h>

enum scroll_axis { AXIS_NONE, AXIS_X, AXIS_Y };

struct scroll_axis_lock_config {
    uint16_t touch_code;
    int32_t threshold;
    int32_t timeout_ms;
};

struct scroll_axis_lock_data {
    enum scroll_axis axis;
    int32_t x;
    int32_t y;
    int64_t last_ms;
};

static void reset(struct scroll_axis_lock_data *data) {
    data->axis = AXIS_NONE;
    data->x = 0;
    data->y = 0;
}

static int handle_event(const struct device *dev, struct input_event *event, uint32_t param1,
                        uint32_t param2, struct zmk_input_processor_state *state) {
    ARG_UNUSED(param1);
    ARG_UNUSED(param2);
    ARG_UNUSED(state);
    struct scroll_axis_lock_data *data = dev->data;
    const struct scroll_axis_lock_config *cfg = dev->config;

    if (event->type == INPUT_EV_KEY && event->code == cfg->touch_code) {
        reset(data);
        return ZMK_INPUT_PROC_CONTINUE;
    }
    if (event->type != INPUT_EV_REL ||
        (event->code != INPUT_REL_X && event->code != INPUT_REL_Y)) {
        return ZMK_INPUT_PROC_CONTINUE;
    }

    int64_t now = k_uptime_get();
    if (now - data->last_ms > cfg->timeout_ms) {
        reset(data);
    }
    data->last_ms = now;

    bool is_x = event->code == INPUT_REL_X;
    if (data->axis == AXIS_NONE) {
        if (is_x) {
            data->x += event->value;
        } else {
            data->y += event->value;
            /* Y ends the pair, so both axes are up to date here. */
            if (MAX(abs(data->x), abs(data->y)) >= cfg->threshold) {
                data->axis = abs(data->y) > abs(data->x) ? AXIS_Y : AXIS_X;
            }
        }
        event->value = 0;
    } else if (is_x != (data->axis == AXIS_X)) {
        event->value = 0;
    }
    return ZMK_INPUT_PROC_CONTINUE;
}

static const struct zmk_input_processor_driver_api api = {.handle_event = handle_event};

#define CREATE_INSTANCE(n)                                                                         \
    static struct scroll_axis_lock_data data_##n;                                                  \
    static const struct scroll_axis_lock_config config_##n = {                                     \
        .touch_code = DT_INST_PROP(n, touch_code),                                                 \
        .threshold = DT_INST_PROP(n, threshold),                                                   \
        .timeout_ms = DT_INST_PROP(n, timeout_ms),                                                 \
    };                                                                                             \
    DEVICE_DT_INST_DEFINE(n, NULL, NULL, &data_##n, &config_##n, POST_KERNEL,                      \
                          CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);

DT_INST_FOREACH_STATUS_OKAY(CREATE_INSTANCE)

#endif
