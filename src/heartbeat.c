/* ZG-205Z-c: heartbeat and link supervision.
 *
 * Every g_settings.heartbeat seconds the device sends one attribute report (occupancy, distance, motion state,
 * uptime) straight to the coordinator (0x0000, endpoint 1) with APS acknowledgement, independent of bindings.
 * ZHA marks a mains device unavailable after 2 h without a frame; with bindings lost (e.g. after an NV erase and
 * rejoin ZHA does not reconfigure a known device) nothing else is sent, so this keeps the device visible.
 * The APS confirm tells whether the coordinator got it. After g_settings.hbFailReset unacknowledged heartbeats in
 * a row the chip resets: on 2026-12-01 the radio stopped delivering frames for ~3 h while the CPU (watchdog on)
 * and the radar kept running; a reset brought it back. */
#include "tl_common.h"
#include "zb_api.h"
#include "zcl_include.h"
#include "ota.h"
#include "zg205z.h"

extern ev_timer_event_t otaTimer;

static ev_timer_event_t *hbEvt = NULL;
static bool hbPending;

static void hb_fail(void)
{
    if (g_occ.hbFails < 0xff) {
        g_occ.hbFails++;
    }
    if (g_settings.hbFailReset && g_occ.hbFails >= g_settings.hbFailReset) {
        SYSTEM_RESET();
    }
}

void app_dataCnf(void *arg)
{
    apsdeDataConf_t *c = (apsdeDataConf_t *)arg;
    if (!hbPending || c->clusterId != ZCL_CLUSTER_MS_OCCUPANCY_SENSING
            || c->dstAddrMode != APS_SHORT_DSTADDR_WITHEP || c->dstAddr.addr_short != 0x0000) {
        return;
    }
    hbPending = FALSE;
    if (c->status == SUCCESS) {
        g_occ.hbFails = 0;
    } else {
        hb_fail();
    }
}

static s32 hb_timerCb(void *arg)
{
    if (!g_settings.heartbeat) {
        hbEvt = NULL;
        return -1;
    }
    if (zb_isDeviceJoinedNwk()) {
        if (hbPending) {
            hb_fail();      // the previous heartbeat never got a confirm
        }
        g_occ.uptime = ev_rtc_secondsGet();

        epInfo_t dst;
        TL_SETSTRUCTCONTENT(dst, 0);
        dst.dstAddrMode = APS_SHORT_DSTADDR_WITHEP;
        dst.dstAddr.shortAddr = 0x0000;
        dst.dstEp = 1;
        dst.profileId = HA_PROFILE_ID;
        dst.txOptions = APS_TX_OPT_ACK_TX;

        u8 buf[sizeof(zclReportCmd_t) + 4 * sizeof(zclReport_t)];
        zclReportCmd_t *r = (zclReportCmd_t *)buf;
        r->numAttr = 4;
        r->attrList[0] = (zclReport_t){ ZCL_ATTRID_OCCUPANCY, ZCL_DATA_TYPE_BITMAP8, (u8 *)&g_occ.occupancy };
        r->attrList[1] = (zclReport_t){ ATTR_DISTANCE, ZCL_DATA_TYPE_UINT16, (u8 *)&g_occ.distance };
        r->attrList[2] = (zclReport_t){ ATTR_MOTION_STATE, ZCL_DATA_TYPE_ENUM8, (u8 *)&g_occ.motionState };
        r->attrList[3] = (zclReport_t){ ATTR_UPTIME, ZCL_DATA_TYPE_UINT32, (u8 *)&g_occ.uptime };
        hbPending = zcl_sendReportAttrsCmd(APP_ENDPOINT, &dst, TRUE, ZCL_FRAME_SERVER_CLIENT_DIR,
                                           ZCL_CLUSTER_MS_OCCUPANCY_SENSING, r) == ZCL_STA_SUCCESS;
        if (!hbPending) {
            hb_fail();
        }
    }
    return g_settings.heartbeat * 1000;
}

void heartbeat_apply(void)
{
    if (hbEvt) {
        TL_ZB_TIMER_CANCEL(&hbEvt);
    }
    hbPending = FALSE;
    if (g_settings.heartbeat) {
        hbEvt = TL_ZB_TIMER_SCHEDULE(hb_timerCb, NULL, g_settings.heartbeat * 1000);
    }
}

void ota_interval_apply(void)
{
    /* The SDK uses otaTimer also for the block download and the upgrade wait: leave a running OTA alone
     * (its end calls this again via the OTA_EVT_COMPLETE handler). */
    if (zcl_attr_imageUpgradeStatus != IMAGE_UPGRADE_STATUS_NORMAL) {
        return;
    }
    if (ev_timer_exist(&otaTimer)) {
        ev_unon_timer(&otaTimer);
    }
    if (g_settings.otaInterval && zb_isDeviceJoinedNwk()) {
        ota_queryStart(g_settings.otaInterval);
    }
}
