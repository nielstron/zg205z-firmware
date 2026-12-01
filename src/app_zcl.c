/* ZG-205Z-c: ZCL message handling (writes of settings, identify). */
#include "tl_common.h"
#include "zb_api.h"
#include "zcl_include.h"
#include "bdb.h"
#include "zg205z.h"

static ev_timer_event_t *identifyTimerEvt = NULL;

static bool is_setting(u16 id)
{
    return id == ZCL_ATTRID_PIR_OCCU2UNOCCU_DELAY || (id >= ATTR_MOTION_RANGE && id <= ATTR_LED_MOTION)
        || (id >= ATTR_HEARTBEAT && id <= ATTR_SETTINGS_LAST);
}

static void app_zclWriteReqCmd(u16 clusterId, zclWriteCmd_t *pWriteReqCmd)
{
    zclWriteRec_t *attr = pWriteReqCmd->attrList;
    if (clusterId == ZCL_CLUSTER_GEN_IDENTIFY) {
        for (u8 i = 0; i < pWriteReqCmd->numAttr; i++) {
            if (attr[i].attrID == ZCL_ATTRID_IDENTIFY_TIME) {
                app_identify(g_zcl_identifyAttrs.identifyTime);
            }
        }
        return;
    }
    if (clusterId == ZCL_CLUSTER_MS_ILLUMINANCE_MEASUREMENT) {
        for (u8 i = 0; i < pWriteReqCmd->numAttr; i++) {
            u16 id = attr[i].attrID;
            if (id == ATTR_LIGHT_CALIBRATE) {
                light_calibrate(g_light.calibrate);
                g_light.calibrate = 0;
            } else if (id >= ATTR_LIGHT_INTERVAL && id <= ATTR_LIGHT_COEF) {
                settings_clamp();
                settings_save();
                if (id == ATTR_LIGHT_INTERVAL) {
                    light_apply();
                }
            }
        }
        return;
    }
    if (clusterId != ZCL_CLUSTER_MS_OCCUPANCY_SENSING) {
        return;
    }
    bool save = FALSE;
    for (u8 i = 0; i < pWriteReqCmd->numAttr; i++) {
        u16 id = attr[i].attrID;
        if (id == ATTR_RESET_DEFAULTS) {
            if (g_occ.resetCmd) {
                g_occ.resetCmd = 0;
                settings_defaults();
                save = TRUE;
                radar_configure();
                heartbeat_apply();
                ota_interval_apply();
                light_apply();
            }
        } else if (is_setting(id)) {
            settings_clamp();
            save = TRUE;
            if (id == ATTR_HEARTBEAT || id == ATTR_HB_FAIL_RESET) {
                heartbeat_apply();
            } else if (id == ATTR_OTA_INTERVAL) {
                ota_interval_apply();
            } else {
                radar_apply_setting(id);    // only radar commands are sent; timing settings take effect at once
            }
        }
    }
    if (save) {
        settings_save();
    }
}

void app_zclProcessIncomingMsg(zclIncoming_t *pInHdlrMsg)
{
    switch (pInHdlrMsg->hdr.cmd) {
    case ZCL_CMD_WRITE:
    case ZCL_CMD_WRITE_NO_RSP:
        app_zclWriteReqCmd(pInHdlrMsg->msg->indInfo.cluster_id, pInHdlrMsg->attrCmd);
        break;
    default:
        break;
    }
}

status_t app_basicCb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload)
{
    if (cmdId == ZCL_CMD_BASIC_RESET_FAC_DEFAULT) {
        settings_defaults();
        settings_save();
        radar_configure();
        heartbeat_apply();
        ota_interval_apply();
        light_apply();
        return ZCL_STA_SUCCESS;
    }
    return ZCL_STA_UNSUP_CLUSTER_COMMAND;
}

static s32 app_identifyTimerCb(void *arg)
{
    if (g_zcl_identifyAttrs.identifyTime == 0) {
        led_blink_stop();
        identifyTimerEvt = NULL;
        return -1;
    }
    g_zcl_identifyAttrs.identifyTime--;
    return 0;
}

void app_identify(u16 seconds)
{
    g_zcl_identifyAttrs.identifyTime = seconds;
    if (seconds == 0) {
        if (identifyTimerEvt) {
            TL_ZB_TIMER_CANCEL(&identifyTimerEvt);
        }
        led_blink_stop();
    } else if (!identifyTimerEvt) {
        led_blink(seconds, 500, 500);
        identifyTimerEvt = TL_ZB_TIMER_SCHEDULE(app_identifyTimerCb, NULL, 1000);
    }
}

status_t app_identifyCb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload)
{
    if (pAddrInfo->dstEp == APP_ENDPOINT && pAddrInfo->dirCluster == ZCL_FRAME_CLIENT_SERVER_DIR) {
        if (cmdId == ZCL_CMD_IDENTIFY) {
            app_identify(((zcl_identifyCmd_t *)cmdPayload)->identifyTime);
        } else if (cmdId == ZCL_CMD_TRIGGER_EFFECT) {
            zcl_triggerEffect_t *e = cmdPayload;
            if (e->effectId == IDENTIFY_EFFECT_STOP_EFFECT) {
                led_blink_stop();
            } else {
                led_blink(2, 250, 250);
            }
        }
    }
    return ZCL_STA_SUCCESS;
}
