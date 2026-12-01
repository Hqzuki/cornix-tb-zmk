/* SPDX-License-Identifier: MIT
 * MB pass: a mouse button for the MOUSE layer that steps aside for the key
 * below while the host is Windows (win-layer active) and Win (pass-mods) is
 * held, so Win+L (lock) etc. work in AML. Win+click has no use on Windows;
 * on Mac, Cmd+click stays a click. Otherwise it is the wrapped &mkp button.
 */
#define DT_DRV_COMPAT custom_behavior_mb_pass

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/hid.h>
#include <zmk/keymap.h>

#define MB_PASS_MAX_POSITIONS 128

struct mb_pass_config {
    const char *mkp;
    int8_t win_layer;
    uint8_t pass_mods;
};

static ATOMIC_DEFINE(mb_pass_passed, MB_PASS_MAX_POSITIONS);

static int mb_pass_invoke(struct zmk_behavior_binding *binding,
                          struct zmk_behavior_binding_event event, bool pressed) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct mb_pass_config *cfg = dev->config;
    struct zmk_behavior_binding inner = {.behavior_dev = cfg->mkp, .param1 = binding->param1};
    return zmk_behavior_invoke_binding(&inner, event, pressed);
}

static int mb_pass_pressed(struct zmk_behavior_binding *binding,
                           struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct mb_pass_config *cfg = dev->config;
    bool pass = cfg->win_layer >= 0 && zmk_keymap_layer_active(cfg->win_layer) &&
                (zmk_hid_get_explicit_mods() & cfg->pass_mods);
    if (event.position < MB_PASS_MAX_POSITIONS) {
        atomic_set_bit_to(mb_pass_passed, event.position, pass);
    }
    if (pass) {
        return ZMK_BEHAVIOR_TRANSPARENT;
    }
    mb_pass_invoke(binding, event, true);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int mb_pass_released(struct zmk_behavior_binding *binding,
                            struct zmk_behavior_binding_event event) {
    if (event.position < MB_PASS_MAX_POSITIONS &&
        atomic_test_and_clear_bit(mb_pass_passed, event.position)) {
        return ZMK_BEHAVIOR_TRANSPARENT;
    }
    mb_pass_invoke(binding, event, false);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api mb_pass_api = {
    .binding_pressed = mb_pass_pressed,
    .binding_released = mb_pass_released,
};

#define MB_PASS_INST(n)                                                                          \
    static const struct mb_pass_config mb_pass_config_##n = {                                    \
        .mkp = DEVICE_DT_NAME(DT_INST_PHANDLE(n, mkp)),                                          \
        .win_layer = DT_INST_PROP_OR(n, win_layer, -1),                                          \
        .pass_mods = DT_INST_PROP(n, pass_mods),                                                 \
    };                                                                                           \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, &mb_pass_config_##n, POST_KERNEL,               \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &mb_pass_api);

DT_INST_FOREACH_STATUS_OKAY(MB_PASS_INST)
