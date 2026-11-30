/* ZG-205Z-c: endpoint, clusters, attribute tables, settings in NV. */
#include "tl_common.h"
#include "zcl_include.h"
#include "zb_api.h"
#include "bdb.h"
#include "zg205z.h"

#define NV_ITEM_APP_SETTINGS    NV_ITEM_ZCL_LEVEL   // unused by this device (no level cluster)
#define SETTINGS_VERSION        1

const u16 app_inClusterList[] = {
    ZCL_CLUSTER_GEN_BASIC,
    ZCL_CLUSTER_GEN_IDENTIFY,
#ifdef ZCL_GROUP
    ZCL_CLUSTER_GEN_GROUPS,
#endif
    ZCL_CLUSTER_MS_OCCUPANCY_SENSING,
};

const u16 app_outClusterList[] = {
#ifdef ZCL_OTA
    ZCL_CLUSTER_OTA,
#endif
};

const af_simple_descriptor_t app_simpleDesc = {
    HA_PROFILE_ID,
    HA_DEV_OCCUPANCY_SENSOR,
    APP_ENDPOINT,
    1,      // device version
    0,      // reserved
    sizeof(app_inClusterList) / sizeof(app_inClusterList[0]),
    sizeof(app_outClusterList) / sizeof(app_outClusterList[0]),
    (u16 *)app_inClusterList,
    (u16 *)app_outClusterList,
};

zcl_basicAttr_t g_zcl_basicAttrs = {
    .zclVersion   = 0x03,
    .appVersion   = APP_RELEASE,
    .stackVersion = 0x02,
    .hwVersion    = 0x00,
    .manuName     = ZCL_BASIC_MFG_NAME,
    .modelId      = ZCL_BASIC_MODEL_ID,
    .swBuildId    = ZCL_BASIC_SW_BUILD_ID,
    .powerSource  = POWER_SOURCE_MAINS_1_PHASE,
    .deviceEnable = TRUE,
};

const zclAttrInfo_t basic_attrTbl[] = {
    { ZCL_ATTRID_BASIC_ZCL_VER,           ZCL_DATA_TYPE_UINT8,    ACCESS_CONTROL_READ, (u8 *)&g_zcl_basicAttrs.zclVersion },
    { ZCL_ATTRID_BASIC_APP_VER,           ZCL_DATA_TYPE_UINT8,    ACCESS_CONTROL_READ, (u8 *)&g_zcl_basicAttrs.appVersion },
    { ZCL_ATTRID_BASIC_STACK_VER,         ZCL_DATA_TYPE_UINT8,    ACCESS_CONTROL_READ, (u8 *)&g_zcl_basicAttrs.stackVersion },
    { ZCL_ATTRID_BASIC_HW_VER,            ZCL_DATA_TYPE_UINT8,    ACCESS_CONTROL_READ, (u8 *)&g_zcl_basicAttrs.hwVersion },
    { ZCL_ATTRID_BASIC_MFR_NAME,          ZCL_DATA_TYPE_CHAR_STR, ACCESS_CONTROL_READ, (u8 *)g_zcl_basicAttrs.manuName },
    { ZCL_ATTRID_BASIC_MODEL_ID,          ZCL_DATA_TYPE_CHAR_STR, ACCESS_CONTROL_READ, (u8 *)g_zcl_basicAttrs.modelId },
    { ZCL_ATTRID_BASIC_POWER_SOURCE,      ZCL_DATA_TYPE_ENUM8,    ACCESS_CONTROL_READ, (u8 *)&g_zcl_basicAttrs.powerSource },
    { ZCL_ATTRID_BASIC_DEV_ENABLED,       ZCL_DATA_TYPE_BOOLEAN,  ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE, (u8 *)&g_zcl_basicAttrs.deviceEnable },
    { ZCL_ATTRID_BASIC_SW_BUILD_ID,       ZCL_DATA_TYPE_CHAR_STR, ACCESS_CONTROL_READ, (u8 *)g_zcl_basicAttrs.swBuildId },
    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION, ZCL_DATA_TYPE_UINT16,   ACCESS_CONTROL_READ, (u8 *)&zcl_attr_global_clusterRevision },
};

zcl_identifyAttr_t g_zcl_identifyAttrs = { .identifyTime = 0 };

const zclAttrInfo_t identify_attrTbl[] = {
    { ZCL_ATTRID_IDENTIFY_TIME,           ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE, (u8 *)&g_zcl_identifyAttrs.identifyTime },
    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ, (u8 *)&zcl_attr_global_clusterRevision },
};

#ifdef ZCL_GROUP
static u8 g_groupNameSupport = 0;
const zclAttrInfo_t group_attrTbl[] = {
    { ZCL_ATTRID_GROUP_NAME_SUPPORT,      ZCL_DATA_TYPE_BITMAP8, ACCESS_CONTROL_READ, (u8 *)&g_groupNameSupport },
    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION, ZCL_DATA_TYPE_UINT16,  ACCESS_CONTROL_READ, (u8 *)&zcl_attr_global_clusterRevision },
};
#endif

app_settings_t g_settings;
app_occState_t g_occ = {
    .sensorType       = 0x01,   // "ultrasonic" is the closest standard type to radar
    .sensorTypeBitmap = 0x02,
};

#define RW      (ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE)
#define RR      (ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE)
#define RWR     (ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE | ACCESS_CONTROL_REPORTABLE)

const zclAttrInfo_t occupancy_attrTbl[] = {
    { ZCL_ATTRID_OCCUPANCY,               ZCL_DATA_TYPE_BITMAP8, RR,  (u8 *)&g_occ.occupancy },
    { ZCL_ATTRID_OCCUPANCY_SENSOR_TYPE,   ZCL_DATA_TYPE_ENUM8,   ACCESS_CONTROL_READ, (u8 *)&g_occ.sensorType },
    { 0x0002,                             ZCL_DATA_TYPE_BITMAP8, ACCESS_CONTROL_READ, (u8 *)&g_occ.sensorTypeBitmap },
    { ZCL_ATTRID_PIR_OCCU2UNOCCU_DELAY,   ZCL_DATA_TYPE_UINT16,  RWR, (u8 *)&g_settings.fading },
    { ATTR_DISTANCE,                      ZCL_DATA_TYPE_UINT16,  RR,  (u8 *)&g_occ.distance },
    { ATTR_MOTION_STATE,                  ZCL_DATA_TYPE_ENUM8,   RR,  (u8 *)&g_occ.motionState },
    { ATTR_MOTION_RANGE,                  ZCL_DATA_TYPE_UINT16,  RWR, (u8 *)&g_settings.motionRange },
    { ATTR_MOTION_SENS,                   ZCL_DATA_TYPE_UINT8,   RWR, (u8 *)&g_settings.motionSens },
    { ATTR_STILL_RANGE,                   ZCL_DATA_TYPE_UINT16,  RWR, (u8 *)&g_settings.stillRange },
    { ATTR_STILL_SENS,                    ZCL_DATA_TYPE_UINT8,   RWR, (u8 *)&g_settings.stillSens },
    { ATTR_MOTION_MIN,                    ZCL_DATA_TYPE_UINT16,  RWR, (u8 *)&g_settings.motionMin },
    { ATTR_STILL_MIN,                     ZCL_DATA_TYPE_UINT16,  RWR, (u8 *)&g_settings.stillMin },
    { ATTR_RADAR_P04,                     ZCL_DATA_TYPE_UINT16,  RWR, (u8 *)&g_settings.p04 },
    { ATTR_LED_MOTION,                    ZCL_DATA_TYPE_BOOLEAN, RWR, (u8 *)&g_settings.ledMotion },
    { ATTR_RADAR_CFG_ERRORS,              ZCL_DATA_TYPE_UINT8,   RR,  (u8 *)&g_occ.cfgErrors },
    { ATTR_RADAR_RESTARTS,                ZCL_DATA_TYPE_UINT16,  RR,  (u8 *)&g_occ.restarts },
    { ATTR_RESET_DEFAULTS,                ZCL_DATA_TYPE_UINT8,   RW,  (u8 *)&g_occ.resetCmd },
    { ZCL_ATTRID_GLOBAL_CLUSTER_REVISION, ZCL_DATA_TYPE_UINT16,  ACCESS_CONTROL_READ, (u8 *)&zcl_attr_global_clusterRevision },
};

const zcl_specClusterInfo_t g_appClusterList[] = {
    { ZCL_CLUSTER_GEN_BASIC,    MANUFACTURER_CODE_NONE, ARRAY_SIZE(basic_attrTbl),    basic_attrTbl,    zcl_basic_register,    app_basicCb },
    { ZCL_CLUSTER_GEN_IDENTIFY, MANUFACTURER_CODE_NONE, ARRAY_SIZE(identify_attrTbl), identify_attrTbl, zcl_identify_register, app_identifyCb },
#ifdef ZCL_GROUP
    { ZCL_CLUSTER_GEN_GROUPS,   MANUFACTURER_CODE_NONE, ARRAY_SIZE(group_attrTbl),    group_attrTbl,    zcl_group_register,    NULL },
#endif
    { ZCL_CLUSTER_MS_OCCUPANCY_SENSING, MANUFACTURER_CODE_NONE, ARRAY_SIZE(occupancy_attrTbl), occupancy_attrTbl, zcl_occupancySensing_register, NULL },
};
u8 APP_CB_CLUSTER_NUM = ARRAY_SIZE(g_appClusterList);

/* Defaults = what the stock firmware sends to the radar with its factory settings. */
void settings_defaults(void)
{
    g_settings.version     = SETTINGS_VERSION;
    g_settings.fading      = 30;
    g_settings.motionRange = 600;
    g_settings.motionSens  = 3;
    g_settings.stillRange  = 450;
    g_settings.stillSens   = 5;
    g_settings.motionMin   = 0;
    g_settings.stillMin    = 0;
    g_settings.p04         = 10;
    g_settings.ledMotion   = 0;
}

void settings_restore(void)
{
    app_settings_t s;
    if (nv_flashReadNew(1, NV_MODULE_ZCL, NV_ITEM_APP_SETTINGS, sizeof(s), (u8 *)&s) == NV_SUCC
            && s.version == SETTINGS_VERSION) {
        g_settings = s;
    } else {
        settings_defaults();
    }
}

void settings_save(void)
{
    nv_flashWriteNew(1, NV_MODULE_ZCL, NV_ITEM_APP_SETTINGS, sizeof(g_settings), (u8 *)&g_settings);
}
