#pragma once
/* ZG-205Z-c: configurable firmware for the HOBEIAN ZG-205Z/A 24 GHz presence sensor (Zigbee router). */

#define APP_ENDPOINT                    0x01

/* Occupancy cluster (0x0406), custom attributes */
#define ATTR_DISTANCE                   0x5200  // u16 cm, target distance (0 = no target)
#define ATTR_MOTION_STATE               0x5201  // enum8: 0 none, 1 still, 2 moving
#define ATTR_MOTION_RANGE               0x5202  // u16 cm, radar cmd d2
#define ATTR_MOTION_SENS                0x5203  // u8 1..10, radar cmd 35 (radar value = 10 - x)
#define ATTR_STILL_RANGE                0x5204  // u16 cm, radar cmd 39 (HA: "small motion" distance)
#define ATTR_STILL_SENS                 0x5205  // u8 1..10, radar cmd 3b
#define ATTR_MOTION_MIN                 0x5206  // u16 cm?, radar cmd 34 (stock 0)
#define ATTR_STILL_MIN                  0x5207  // u16 cm?, radar cmd 3a (stock 0)
#define ATTR_RADAR_P04                  0x5208  // u16, radar cmd 04 (stock 10, meaning unknown)
#define ATTR_LED_MOTION                 0x5210  // bool, LED flash on motion
#define ATTR_RADAR_CFG_ERRORS           0x5211  // u8, commands without ack in the last configuration
#define ATTR_RADAR_RESTARTS             0x5212  // u16, radar re-configurations after silence
#define ATTR_RESET_DEFAULTS             0x5213  // u8, write 1: settings back to defaults

typedef struct {
    u8  zclVersion, appVersion, stackVersion, hwVersion;
    u8  manuName[ZCL_BASIC_MAX_LENGTH];
    u8  modelId[ZCL_BASIC_MAX_LENGTH];
    u8  swBuildId[ZCL_BASIC_MAX_LENGTH];
    u8  powerSource;
    u8  deviceEnable;
} zcl_basicAttr_t;

typedef struct {
    u16 identifyTime;
} zcl_identifyAttr_t;

/* Settings stored in NV (also the attribute storage). Keep the layout stable: it is versioned. */
typedef struct _attribute_packed_ {
    u8  version;
    u16 fading;         // 0x0010 occupied -> unoccupied delay, s
    u16 motionRange;
    u8  motionSens;
    u16 stillRange;
    u8  stillSens;
    u16 motionMin;
    u16 stillMin;
    u16 p04;
    u8  ledMotion;
} app_settings_t;

typedef struct {
    u8  occupancy;
    u8  sensorType;
    u8  sensorTypeBitmap;
    u16 distance;
    u8  motionState;
    u8  cfgErrors;
    u16 restarts;
    u8  resetCmd;
} app_occState_t;

enum { MOTION_NONE = 0, MOTION_STILL = 1, MOTION_MOVING = 2 };

extern zcl_basicAttr_t g_zcl_basicAttrs;
extern zcl_identifyAttr_t g_zcl_identifyAttrs;
extern app_settings_t g_settings;
extern app_occState_t g_occ;

extern const af_simple_descriptor_t app_simpleDesc;
extern const zcl_specClusterInfo_t g_appClusterList[];
extern u8 APP_CB_CLUSTER_NUM;
extern bdb_appCb_t g_appBdbCb;
extern bdb_commissionSetting_t g_bdbCommissionSetting;

/* app_ep.c */
void settings_defaults(void);
void settings_restore(void);
void settings_save(void);

/* app_zcl.c */
void app_zclProcessIncomingMsg(zclIncoming_t *pInHdlrMsg);
status_t app_basicCb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload);
status_t app_identifyCb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload);
void app_identify(u16 seconds);

/* app_zb.c */
void app_otaProcessMsgHandler(u8 evt, u8 status);
void app_leaveCnfHandler(nlme_leave_cnf_t *pLeaveCnf);
void app_leaveIndHandler(nlme_leave_ind_t *pLeaveInd);
bool app_nwkUpdateIndicateHandler(nwkCmd_nwkUpdate_t *pNwkUpdate);
void app_nwkStatusIndHandler(zdo_nwk_status_ind_t *pNwkStatusInd);

/* app_ui.c */
void led_init(void);
void led_set(bool on);
void led_blink(u8 times, u16 onMs, u16 offMs);
void led_blink_stop(void);
void button_task(void);

/* radar.c */
void radar_init(void);
void radar_task(void);
void radar_apply_setting(u16 attrId);   // send one changed setting to the radar
void radar_configure(void);             // send all settings
