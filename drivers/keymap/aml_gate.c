/* SPDX-License-Identifier: MIT
 * AML gate: only arm the auto-mouse layer (ZMK's temp-layer processor) once the
 * ball has really moved, so micro-vibration (a finger brushing the ball while
 * typing on the keys next to it) does not switch to the MOUSE layer.
 * The cursor itself is not affected: every event continues down the chain.
 *
 * Suspend: while one of suspend-layers (NUMFN, BLUETOOTH, PAN, GESTURE) is
 * active, AML is switched off so that layer's keys work, and it comes back
 * when the last of them is released.
 * Ending AML: sending one of cancel-keycodes (LANG1/LANG2) ends AML, and also
 * drops a suspension so it does not come back. This is keyed on the keycode,
 * not the key position, so holding LANG2's key for PAN does not end AML.
 * So does typing on a type-cancel layer (NUMFN): pressing any key there other
 * than the type-cancel-ignore positions (the layer key itself) ends AML.
 */
#define DT_DRV_COMPAT custom_input_processor_aml_gate

#include <stdlib.h>
#include <zephyr/kernel.h>
#include <zephyr/input/input.h>
#include <drivers/input_processor.h>
#include <zmk/keymap.h>
#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <zephyr/sys/atomic.h>

struct aml_gate_config {
    const struct device *temp_layer;
    uint8_t layer;
    uint32_t timeout_ms;
    uint16_t threshold;
    uint16_t window_ms;
    const uint8_t *suspend_layers;
    size_t num_suspend_layers;
    const uint32_t *cancel_keycodes;
    size_t num_cancel_keycodes;
    const uint8_t *type_cancel_layers;
    size_t num_type_cancel_layers;
    const uint16_t *type_cancel_ignore;
    size_t num_type_cancel_ignore;
};

static atomic_t aml_suspended;

static bool suspend_layer_active(const struct aml_gate_config *cfg) {
    for (size_t i = 0; i < cfg->num_suspend_layers; i++) {
        if (zmk_keymap_layer_active(cfg->suspend_layers[i])) {
            return true;
        }
    }
    return false;
}

struct aml_gate_data {
    int32_t travel;
    int64_t window_start;
};

static int aml_gate_handle(const struct device *dev, struct input_event *event,
                           uint32_t param1, uint32_t param2,
                           struct zmk_input_processor_state *state) {
    ARG_UNUSED(param1); ARG_UNUSED(param2);
    const struct aml_gate_config *cfg = dev->config;
    struct aml_gate_data *data = dev->data;

    if (event->type != INPUT_EV_REL ||
        (event->code != INPUT_REL_X && event->code != INPUT_REL_Y)) {
        return ZMK_INPUT_PROC_CONTINUE;
    }
    /* Another layer is held (or AML is suspended for it): leave AML alone. */
    if (atomic_get(&aml_suspended) || suspend_layer_active(cfg)) {
        data->travel = 0;
        return ZMK_INPUT_PROC_CONTINUE;
    }
    /* Already in AML: keep feeding the temp layer so it behaves as before. */
    if (zmk_keymap_layer_active(cfg->layer)) {
        data->travel = 0;
        zmk_input_processor_handle_event(cfg->temp_layer, event, cfg->layer, cfg->timeout_ms, state);
        return ZMK_INPUT_PROC_CONTINUE;
    }
    int64_t now = k_uptime_get();
    if (now - data->window_start > cfg->window_ms) {
        data->window_start = now;
        data->travel = 0;
    }
    data->travel += abs(event->value);
    if (data->travel >= cfg->threshold) {
        data->travel = 0;
        zmk_input_processor_handle_event(cfg->temp_layer, event, cfg->layer, cfg->timeout_ms, state);
    }
    return ZMK_INPUT_PROC_CONTINUE;
}

static const struct zmk_input_processor_driver_api aml_gate_api = {
    .handle_event = aml_gate_handle,
};

#define AML_GATE_INST(n)                                                                         \
    static const uint8_t aml_gate_suspend_layers_##n[] = DT_INST_PROP_OR(n, suspend_layers, {}); \
    static const uint32_t aml_gate_cancel_keycodes_##n[] =                                        \
        DT_INST_PROP_OR(n, cancel_keycodes, {});                                                  \
    static const uint8_t aml_gate_type_cancel_layers_##n[] =                                      \
        DT_INST_PROP_OR(n, type_cancel_layers, {});                                               \
    static const uint16_t aml_gate_type_cancel_ignore_##n[] =                                     \
        DT_INST_PROP_OR(n, type_cancel_ignore, {});                                               \
    static const struct aml_gate_config aml_gate_config_##n = {                                  \
        .temp_layer = DEVICE_DT_GET(DT_INST_PHANDLE(n, processor)),                               \
        .layer = DT_INST_PROP(n, layer),                                                          \
        .timeout_ms = DT_INST_PROP(n, timeout_ms),                                                \
        .threshold = DT_INST_PROP(n, threshold),                                                  \
        .window_ms = DT_INST_PROP(n, window_ms),                                                  \
        .suspend_layers = aml_gate_suspend_layers_##n,                                            \
        .num_suspend_layers = DT_INST_PROP_LEN_OR(n, suspend_layers, 0),                          \
        .cancel_keycodes = aml_gate_cancel_keycodes_##n,                                          \
        .num_cancel_keycodes = DT_INST_PROP_LEN_OR(n, cancel_keycodes, 0),                        \
        .type_cancel_layers = aml_gate_type_cancel_layers_##n,                                    \
        .num_type_cancel_layers = DT_INST_PROP_LEN_OR(n, type_cancel_layers, 0),                  \
        .type_cancel_ignore = aml_gate_type_cancel_ignore_##n,                                    \
        .num_type_cancel_ignore = DT_INST_PROP_LEN_OR(n, type_cancel_ignore, 0),                  \
    };                                                                                           \
    static struct aml_gate_data aml_gate_data_##n;                                               \
    DEVICE_DT_INST_DEFINE(n, NULL, NULL, &aml_gate_data_##n, &aml_gate_config_##n, POST_KERNEL,  \
                          CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &aml_gate_api);

DT_INST_FOREACH_STATUS_OKAY(AML_GATE_INST)

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)
/* Suspend/resume handling for the (single) AML gate instance. */
#define AML_GATE_DEV DEVICE_DT_INST_GET(0)

static void aml_resume(const struct aml_gate_config *cfg) {
    /* Synchronous, so a LANG keycode that follows right away (tap of a
     * layer-tap) finds AML already back and can end it. The temp-layer
     * processor re-syncs its own state on the next ball motion. */
    zmk_keymap_layer_activate(cfg->layer, false);
}

static void aml_end(const struct aml_gate_config *cfg) {
    atomic_set(&aml_suspended, 0);
    if (zmk_keymap_layer_active(cfg->layer)) {
        /* The temp-layer processor sees the layer change and clears its state. */
        zmk_keymap_layer_deactivate(cfg->layer, false);
    }
}

static bool u16_in(const uint16_t *list, size_t n, uint32_t v) {
    for (size_t i = 0; i < n; i++) {
        if (list[i] == v) {
            return true;
        }
    }
    return false;
}

static bool u8_layer_active(const uint8_t *layers, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (zmk_keymap_layer_active(layers[i])) {
            return true;
        }
    }
    return false;
}

/* Called by &mod_pass when Shift + a character key is typed in AML. */
void cornix_aml_end(void) { aml_end(AML_GATE_DEV->config); }

static int aml_gate_listener(const zmk_event_t *eh) {
    const struct aml_gate_config *cfg = AML_GATE_DEV->config;

    const struct zmk_position_state_changed *pos = as_zmk_position_state_changed(eh);
    if (pos != NULL) {
        if (pos->state && atomic_get(&aml_suspended) &&
            u8_layer_active(cfg->type_cancel_layers, cfg->num_type_cancel_layers) &&
            !u16_in(cfg->type_cancel_ignore, cfg->num_type_cancel_ignore, pos->position)) {
            atomic_set(&aml_suspended, 0);
        }
        return ZMK_EV_EVENT_BUBBLE;
    }

    const struct zmk_keycode_state_changed *kc = as_zmk_keycode_state_changed(eh);
    if (kc != NULL) {
        if (kc->state) {
            for (size_t i = 0; i < cfg->num_cancel_keycodes; i++) {
                uint32_t u = cfg->cancel_keycodes[i];
                if (ZMK_HID_USAGE_PAGE(u) == kc->usage_page &&
                    ZMK_HID_USAGE_ID(u) == kc->keycode) {
                    aml_end(cfg);
                    break;
                }
            }
        }
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (as_zmk_layer_state_changed(eh) == NULL) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    bool other = suspend_layer_active(cfg);
    if (other && zmk_keymap_layer_active(cfg->layer)) {
        atomic_set(&aml_suspended, 1);
        zmk_keymap_layer_deactivate(cfg->layer, false);
    } else if (!other && atomic_cas(&aml_suspended, 1, 0)) {
        aml_resume(cfg);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(aml_gate, aml_gate_listener);
ZMK_SUBSCRIPTION(aml_gate, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(aml_gate, zmk_position_state_changed);
ZMK_SUBSCRIPTION(aml_gate, zmk_keycode_state_changed);
#endif
