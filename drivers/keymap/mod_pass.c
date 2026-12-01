/* SPDX-License-Identifier: MIT
 * Mod pass: a behavior for the MOUSE layer's character keys. Pressed alone it
 * does nothing; pressed while Cmd/Ctrl/Alt (the `mods` mask) is held it is
 * transparent, so the key below sends its shortcut (Cmd+C, Ctrl+V, ...).
 * Shift + a key (no Cmd/Ctrl/Alt, the `end-mods` mask) is typing: the key
 * below is sent and AML ends, back to MAC/WIN.
 * The press decision is remembered per position so the release matches it.
 */
#define DT_DRV_COMPAT custom_behavior_mod_pass

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/hid.h>

#define MOD_PASS_MAX_POSITIONS 128

struct mod_pass_config {
    uint8_t mods;
    uint8_t end_mods;
};

/* Provided by aml_gate.c; no-op if the gate is not built. */
__weak void cornix_aml_end(void) {}

static ATOMIC_DEFINE(mod_pass_passed, MOD_PASS_MAX_POSITIONS);

static int mod_pass_pressed(struct zmk_behavior_binding *binding,
                            struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct mod_pass_config *cfg = dev->config;
    zmk_mod_flags_t mods = zmk_hid_get_explicit_mods();
    bool pass = (mods & cfg->mods) != 0;
    if (!pass && (mods & cfg->end_mods)) {
        pass = true;
        cornix_aml_end();
    }
    if (event.position < MOD_PASS_MAX_POSITIONS) {
        atomic_set_bit_to(mod_pass_passed, event.position, pass);
    }
    return pass ? ZMK_BEHAVIOR_TRANSPARENT : ZMK_BEHAVIOR_OPAQUE;
}

static int mod_pass_released(struct zmk_behavior_binding *binding,
                             struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    if (event.position < MOD_PASS_MAX_POSITIONS &&
        atomic_test_and_clear_bit(mod_pass_passed, event.position)) {
        return ZMK_BEHAVIOR_TRANSPARENT;
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api mod_pass_api = {
    .binding_pressed = mod_pass_pressed,
    .binding_released = mod_pass_released,
};

#define MOD_PASS_INST(n)                                                                         \
    static const struct mod_pass_config mod_pass_config_##n = {                                \
        .mods = DT_INST_PROP(n, mods),                                                           \
        .end_mods = DT_INST_PROP_OR(n, end_mods, 0),                                             \
    };                                                                                           \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, &mod_pass_config_##n, POST_KERNEL,              \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &mod_pass_api);

DT_INST_FOREACH_STATUS_OKAY(MOD_PASS_INST)
