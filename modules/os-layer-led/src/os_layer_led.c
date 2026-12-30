/*
 * SPDX-License-Identifier: MIT
 *
 * Show the OS layer (0 Android, 1 Mac, 2 Windows) on the LED for a short time
 * when it changes. Held layers (3 to 5) keep the constant color that
 * zmk-rgbled-widget shows, so layers 1 and 2 are set to black in the .conf.
 *
 * This uses internals of zmk-rgbled-widget (led_msgq, struct blink_item and
 * led_layer_color). Check them again when changing its revision in west.yml.
 */

#include <zephyr/kernel.h>

#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>

BUILD_ASSERT(CONFIG_RGBLED_WIDGET_LAYER_0_COLOR == 0 && CONFIG_RGBLED_WIDGET_LAYER_1_COLOR == 0 &&
                 CONFIG_RGBLED_WIDGET_LAYER_2_COLOR == 0,
             "OS layers must have no constant color");

#define SHOW_MS 2000
/* &to turns layers off and on one by one: wait until it is done. */
#define SETTLE_MS 30

/* Same layout as in zmk-rgbled-widget src/widget.c. duration_ms = 0 sets a constant color. */
struct blink_item {
    uint8_t color;
    uint16_t duration_ms;
    uint16_t sleep_ms;
};
extern struct k_msgq led_msgq;
extern uint8_t led_layer_color;

/* Android white, Mac red, Windows green */
static const uint8_t os_colors[] = {7, 1, 2};
static uint8_t shown_os;

static void put_color(uint8_t color) {
    struct blink_item item = {.color = color};
    k_msgq_put(&led_msgq, &item, K_NO_WAIT);
}

static void led_restore_cb(struct k_work *work) { put_color(led_layer_color); }
static K_WORK_DELAYABLE_DEFINE(led_restore_work, led_restore_cb);

static void os_check_cb(struct k_work *work) {
    uint8_t os = zmk_keymap_layer_active(2) ? 2 : zmk_keymap_layer_active(1) ? 1 : 0;

    if (os == shown_os) {
        return;
    }
    shown_os = os;
    put_color(os_colors[os]);
    k_work_reschedule(&led_restore_work, K_MSEC(SHOW_MS));
}
static K_WORK_DELAYABLE_DEFINE(os_check_work, os_check_cb);

static int os_layer_led_listener(const zmk_event_t *eh) {
    k_work_reschedule(&os_check_work, K_MSEC(SETTLE_MS));
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(os_layer_led, os_layer_led_listener);
ZMK_SUBSCRIPTION(os_layer_led, zmk_layer_state_changed);
