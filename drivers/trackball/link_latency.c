/* SPDX-License-Identifier: MIT
 * XIAO trackball: ask the central for peripheral latency on our split link.
 *
 * The central connects every peripheral with CONFIG_ZMK_SPLIT_BLE_PREF_LATENCY
 * (0), so the Cornix right half hears LED/profile syncs at once. Only the
 * XIAO (50 mAh) asks for latency: it may then skip up to 25 of the 7.5 ms
 * connection events while the ball is still. Its own sends are not delayed
 * (queued data cancels the latency); only syncs from the central to the XIAO
 * (battery colour on the BLUETOOTH layer) can wait up to ~190 ms.
 * ZMK's central has no le_param_req callback, so Zephyr accepts the request.
 */
#include <zephyr/kernel.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(crorb_tb_link, CONFIG_ZMK_LOG_LEVEL);

#define TB_LINK_INTERVAL   6   /* 7.5 ms, same as CONFIG_ZMK_SPLIT_BLE_PREF_INT */
#define TB_LINK_LATENCY    25
#define TB_LINK_TIMEOUT    400 /* 4 s */
#define TB_LINK_DELAY_MS   3000 /* after discovery/encryption have settled */
#define TB_LINK_MAX_TRIES  5

static struct bt_conn *link;
static int tries;

static void request_latency(struct k_work *work) {
    ARG_UNUSED(work);
    if (!link || tries >= TB_LINK_MAX_TRIES) { return; }
    tries++;
    struct bt_le_conn_param param = BT_LE_CONN_PARAM_INIT(
        TB_LINK_INTERVAL, TB_LINK_INTERVAL, TB_LINK_LATENCY, TB_LINK_TIMEOUT);
    int err = bt_conn_le_param_update(link, &param);
    LOG_DBG("latency %d request (try %d): %d", TB_LINK_LATENCY, tries, err);
}
static K_WORK_DELAYABLE_DEFINE(request_work, request_latency);

static bool is_split_link(struct bt_conn *conn) {
    struct bt_conn_info info;
    return !bt_conn_get_info(conn, &info) && info.role == BT_CONN_ROLE_PERIPHERAL;
}

static void connected(struct bt_conn *conn, uint8_t err) {
    if (err || link || !is_split_link(conn)) { return; }
    link = bt_conn_ref(conn);
    tries = 0;
    k_work_reschedule(&request_work, K_MSEC(TB_LINK_DELAY_MS));
}

static void disconnected(struct bt_conn *conn, uint8_t reason) {
    ARG_UNUSED(reason);
    if (conn != link) { return; }
    k_work_cancel_delayable(&request_work);
    bt_conn_unref(link);
    link = NULL;
}

/* Retry if the link ended up without our latency (rejected or overridden). */
static void param_updated(struct bt_conn *conn, uint16_t interval, uint16_t latency,
                          uint16_t timeout) {
    ARG_UNUSED(timeout);
    if (conn != link) { return; }
    LOG_DBG("link params: interval %u latency %u", interval, latency);
    if (latency != TB_LINK_LATENCY) {
        k_work_reschedule(&request_work, K_MSEC(TB_LINK_DELAY_MS));
    }
}

BT_CONN_CB_DEFINE(crorb_tb_link_cb) = {
    .connected = connected,
    .disconnected = disconnected,
    .le_param_updated = param_updated,
};
