/* ZG-205Z-c: BDB / ZDO callbacks (join, rejoin, leave, OTA). Based on Telink sampleLight. */
#include "tl_common.h"
#include "zb_api.h"
#include "zcl_include.h"
#include "bdb.h"
#include "ota.h"
#include "zg205z.h"

static void app_bdbInitCb(u8 status, u8 joinedNetwork);
static void app_bdbCommissioningCb(u8 status, void *arg);

bdb_appCb_t g_appBdbCb = { app_bdbInitCb, app_bdbCommissioningCb, NULL, NULL };

static ev_timer_event_t *steerTimerEvt = NULL;
static ev_timer_event_t *rejoinBackoffTimerEvt = NULL;

static s32 app_steerStart(void *arg)
{
    bdb_networkSteerStart();
    steerTimerEvt = NULL;
    return -1;
}

static void app_steerLater(u16 minMs, u16 spanMs)
{
    u16 jitter = minMs + zb_random() % spanMs;
    if (steerTimerEvt) {
        TL_ZB_TIMER_CANCEL(&steerTimerEvt);
    }
    steerTimerEvt = TL_ZB_TIMER_SCHEDULE(app_steerStart, NULL, jitter);
}

static s32 app_rejoinBackoff(void *arg)
{
    static bool rejoinMode = REJOIN_SECURITY;
    if (zb_isDeviceFactoryNew()) {
        rejoinBackoffTimerEvt = NULL;
        return -1;
    }
    zb_rejoinSecModeSet(rejoinMode);
    zb_rejoinReq(zb_apsChannelMaskGet(), g_bdbAttrs.scanDuration);
    rejoinMode = !rejoinMode;
    return 0;
}

static void app_bdbInitCb(u8 status, u8 joinedNetwork)
{
    if (status != BDB_INIT_STATUS_SUCCESS) {
        return;
    }
    if (joinedNetwork) {
#ifdef ZCL_OTA
        ota_interval_apply();
#endif
    } else {
        app_steerLater(1, 0x0fff);
        led_blink(3, 100, 100);
    }
}

static void app_bdbCommissioningCb(u8 status, void *arg)
{
    switch (status) {
    case BDB_COMMISSION_STA_SUCCESS:
        led_blink(2, 200, 200);
        if (steerTimerEvt) {
            TL_ZB_TIMER_CANCEL(&steerTimerEvt);
        }
        if (rejoinBackoffTimerEvt) {
            TL_ZB_TIMER_CANCEL(&rejoinBackoffTimerEvt);
        }
#ifdef ZCL_OTA
        ota_interval_apply();
#endif
        break;
    case BDB_COMMISSION_STA_NO_NETWORK:
    case BDB_COMMISSION_STA_TCLK_EX_FAILURE:
    case BDB_COMMISSION_STA_TARGET_FAILURE:
        app_steerLater(5000, 5000);
        break;
    case BDB_COMMISSION_STA_REJOIN_FAILURE:
        if (!rejoinBackoffTimerEvt) {
            rejoinBackoffTimerEvt = TL_ZB_TIMER_SCHEDULE(app_rejoinBackoff, NULL, 60 * 1000);
        }
        break;
    default:
        break;
    }
}

#ifdef ZCL_OTA
static void ota_reapply(void *arg)
{
    ota_interval_apply();
}

void app_otaProcessMsgHandler(u8 evt, u8 status)
{
    if (evt == OTA_EVT_COMPLETE) {
        if (status == ZCL_STA_SUCCESS) {
            ota_mcuReboot();
        } else {
            /* Not directly: this can run inside otaTimer's own callback (IEEE address wait given up), which
             * would cancel the query timer re-armed here when it returns. */
            TL_SCHEDULE_TASK(ota_reapply, NULL);
        }
    }
}
#endif

static s32 app_softReset(void *arg)
{
    SYSTEM_RESET();
    return -1;
}

void app_leaveCnfHandler(nlme_leave_cnf_t *pLeaveCnf)
{
    if (pLeaveCnf->status == SUCCESS) {
        led_blink(3, 200, 200);
        TL_ZB_TIMER_SCHEDULE(app_softReset, NULL, 2 * 1000);
    }
}

void app_leaveIndHandler(nlme_leave_ind_t *pLeaveInd)
{
}

bool app_nwkUpdateIndicateHandler(nwkCmd_nwkUpdate_t *pNwkUpdate)
{
    return FALSE;
}

void app_nwkStatusIndHandler(zdo_nwk_status_ind_t *pNwkStatusInd)
{
    if (pNwkStatusInd->status == NWK_COMMAND_STATUS_BAD_FRAME_COUNTER) {
        tl_zb_normal_neighbor_entry_t *nbe = nwk_neTblGetByShortAddr(pNwkStatusInd->shortAddr);
        if (nbe && nbe->frameCounterFailCnt >= 10 && nbe->receivedFrameCnt < nbe->incomingFrameCnt) {
            nbe->incomingFrameCnt = 0;
        }
    } else if (pNwkStatusInd->status == NWK_COMMAND_STATUS_BAD_KEY_SEQUENCE_NUMBER) {
        zb_rejoinSecModeSet(REJOIN_INSECURITY);
        zb_rejoinReq(zb_apsChannelMaskGet(), g_bdbAttrs.scanDuration);
    }
}
