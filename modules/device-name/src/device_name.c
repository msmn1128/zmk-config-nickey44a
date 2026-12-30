/*
 * SPDX-License-Identifier: MIT
 *
 * Zephyr saves the Bluetooth name at the first start and uses the saved name
 * from then on. Without this file, the name of the first firmware stays after
 * flashing a firmware with another CONFIG_ZMK_KEYBOARD_NAME.
 */

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

/*
 * Runs after all settings, with the saved name, have been loaded, and before
 * ZMK starts advertising. bt_set_name() writes to flash only if the name differs.
 */
static int device_name_commit(void) {
    int err = bt_set_name(CONFIG_BT_DEVICE_NAME);

    if (err) {
        LOG_WRN("Failed to set the Bluetooth name (err %d)", err);
    }
    return 0;
}
SETTINGS_STATIC_HANDLER_DEFINE(device_name, "device_name", NULL, NULL, device_name_commit, NULL);
