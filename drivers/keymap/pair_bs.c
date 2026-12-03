/* SPDX-License-Identifier: MIT
 * Pair Backspace: right after a pair macro (&pair_paren / &pair_square /
 * &pair_brace types "()", "[]" or "{}" and then LEFT), Backspace removes both
 * brackets: the Backspace goes out as usual and a Delete follows it.
 *
 * The macros are recognised from their keycodes, so the keymap stays plain
 * &kp BACKSPACE: a closing bracket followed by LEFT within PAIR_WINDOW_MS
 * (the macros take ~40 ms; nobody types ")" then Left that fast) arms it.
 * Any other key press, Backspace with a modifier (Cmd/Ctrl/Alt+BS) or the
 * ball starting AML (cursor moved / click) disarms it.
 */
#include <zephyr/kernel.h>
#include <zephyr/devicetree.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/hid.h>
#include <dt-bindings/zmk/hid_usage.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <dt-bindings/zmk/modifiers.h>

#define PAIR_WINDOW_MS 200
#define MOUSE_LAYER    DT_PROP(DT_NODELABEL(aml_gate), layer)
#define DELETE_KEY     ZMK_HID_USAGE(HID_USAGE_KEY, HID_USAGE_KEY_KEYBOARD_DELETE_FORWARD)

static int64_t closed_at = -1; /* closing bracket press, -1 = none */
static bool armed;
static bool sending;

static void send_delete(struct k_work *work) {
    ARG_UNUSED(work);
    int64_t now = k_uptime_get();
    sending = true;
    raise_zmk_keycode_state_changed_from_encoded(DELETE_KEY, true, now);
    raise_zmk_keycode_state_changed_from_encoded(DELETE_KEY, false, now);
    sending = false;
}
static K_WORK_DEFINE(delete_work, send_delete);

static bool is_closer(const struct zmk_keycode_state_changed *ev) {
    bool shift = ev->implicit_modifiers & (MOD_LSFT | MOD_RSFT);
    return (ev->keycode == HID_USAGE_KEY_KEYBOARD_0_AND_RIGHT_PARENTHESIS && shift) ||
           ev->keycode == HID_USAGE_KEY_KEYBOARD_RIGHT_BRACKET_AND_RIGHT_BRACE;
}

static void on_keycode(const struct zmk_keycode_state_changed *ev) {
    if (sending || !ev->state || ev->usage_page != HID_USAGE_KEY) {
        return;
    }
    /* A modifier key alone changes nothing; Cmd+BS is caught below. */
    if (ev->keycode >= HID_USAGE_KEY_KEYBOARD_LEFTCONTROL &&
        ev->keycode <= HID_USAGE_KEY_KEYBOARD_RIGHT_GUI) {
        return;
    }
    int64_t now = k_uptime_get();
    if (ev->keycode == HID_USAGE_KEY_KEYBOARD_LEFTARROW && closed_at >= 0 &&
        now - closed_at <= PAIR_WINDOW_MS) {
        closed_at = -1;
        armed = true;
        return;
    }
    closed_at = is_closer(ev) ? now : -1;
    if (armed && ev->keycode == HID_USAGE_KEY_KEYBOARD_DELETE_BACKSPACE &&
        !ev->implicit_modifiers && !zmk_hid_get_explicit_mods()) {
        k_work_submit(&delete_work);
    }
    armed = false;
}

static int pair_bs_listener(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *kc = as_zmk_keycode_state_changed(eh);
    if (kc) {
        on_keycode(kc);
        return ZMK_EV_EVENT_BUBBLE;
    }
    const struct zmk_layer_state_changed *ls = as_zmk_layer_state_changed(eh);
    if (ls && ls->state && ls->layer == MOUSE_LAYER) {
        armed = false;
        closed_at = -1;
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(crorb_pair_bs, pair_bs_listener);
ZMK_SUBSCRIPTION(crorb_pair_bs, zmk_keycode_state_changed);
ZMK_SUBSCRIPTION(crorb_pair_bs, zmk_layer_state_changed);
