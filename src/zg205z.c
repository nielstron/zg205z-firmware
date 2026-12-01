/* ZG-205Z-c: application entry (user_init / app_task). Based on Telink sampleLight (router). */
#include "tl_common.h"
#include "zb_api.h"
#include "zcl_include.h"
#include "bdb.h"
#include "ota.h"
#include "zg205z.h"

#ifdef ZCL_OTA
static ota_callBack_t app_otaCb = { app_otaProcessMsgHandler };
ota_preamble_t app_otaInfo = {
    .fileVer          = FILE_VERSION,
    .imageType        = IMAGE_TYPE,
    .manufacturerCode = MANUFACTURER_CODE_TELINK,
};
#endif

const zdo_appIndCb_t appCbLst = {
    bdb_zdoStartDevCnf,             // start device cnf
    NULL,                           // reset cnf
    NULL,                           // device announce ind
    app_leaveIndHandler,            // leave ind
    app_leaveCnfHandler,            // leave cnf
    app_nwkUpdateIndicateHandler,   // nwk update ind
    NULL,                           // permit join ind
    NULL,                           // nlme sync cnf
    NULL,                           // tc join ind
    NULL,                           // tc frame counter near limit
    app_nwkStatusIndHandler,        // nwk status ind
};

bdb_commissionSetting_t g_bdbCommissionSetting = {
    .linkKey.tcLinkKey.keyType = SS_GLOBAL_LINK_KEY,
    .linkKey.tcLinkKey.key     = (u8 *)tcLinkKeyCentralDefault,
    .linkKey.distributeLinkKey.keyType = MASTER_KEY,
    .linkKey.distributeLinkKey.key     = (u8 *)linkKeyDistributedMaster,
    .linkKey.touchLinkKey.keyType = MASTER_KEY,
    .linkKey.touchLinkKey.key     = (u8 *)touchLinkKeyMaster,
    .touchlinkEnable = 0,
};

static void app_task(void)
{
    button_task();
    radar_task();
    if (BDB_STATE_GET() == BDB_STATE_IDLE) {
        report_handler();
    }
}

static void app_sysException(void)
{
    SYSTEM_RESET();
}

void user_init(bool isRetention)
{
    (void)isRetention;
    sys_exceptHandlerRegister(app_sysException);
    led_init();

    zb_init();
    zb_zdoCbRegister((zdo_appIndCb_t *)&appCbLst);

    af_nodeDescManuCodeUpdate(MANUFACTURER_CODE_TELINK);
    zcl_init(app_zclProcessIncomingMsg);
    af_endpointRegister(APP_ENDPOINT, (af_simple_descriptor_t *)&app_simpleDesc, zcl_rx_handler, app_dataCnf);
    settings_restore();
    zcl_reportingTabInit();
    zcl_register(APP_ENDPOINT, APP_CB_CLUSTER_NUM, (zcl_specClusterInfo_t *)g_appClusterList);
#ifdef ZCL_OTA
    ota_init(OTA_TYPE_CLIENT, (af_simple_descriptor_t *)&app_simpleDesc, &app_otaInfo, &app_otaCb);
#endif

    radar_init();
    light_init();
    heartbeat_apply();
    ev_on_poll(EV_POLL_IDLE, app_task);

    /* Default reporting (used for bound clusters until the coordinator configures its own):
       occupancy immediately, distance on 25 cm change (at most every 2 s), motion state immediately. */
    u8 ch0[2] = {0, 0}, ch1[2] = {1, 0}, ch25[2] = {25, 0};
    bdb_defaultReportingCfg(APP_ENDPOINT, HA_PROFILE_ID, ZCL_CLUSTER_MS_OCCUPANCY_SENSING, ZCL_ATTRID_OCCUPANCY, 0, 600, ch0);
    bdb_defaultReportingCfg(APP_ENDPOINT, HA_PROFILE_ID, ZCL_CLUSTER_MS_OCCUPANCY_SENSING, ATTR_MOTION_STATE, 0, 600, ch1);
    bdb_defaultReportingCfg(APP_ENDPOINT, HA_PROFILE_ID, ZCL_CLUSTER_MS_OCCUPANCY_SENSING, ATTR_DISTANCE, 2, 600, ch25);

    u8 ch400[2] = {0x90, 0x01};     // 400 = log10 step of ~10 %
    bdb_defaultReportingCfg(APP_ENDPOINT, HA_PROFILE_ID, ZCL_CLUSTER_MS_ILLUMINANCE_MEASUREMENT, ZCL_ATTRID_MEASURED_VALUE, 5, 600, ch400);

    bdb_init((af_simple_descriptor_t *)&app_simpleDesc, &g_bdbCommissionSetting, &g_appBdbCb, 1);
}
