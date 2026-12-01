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
#define ATTR_MOTION_MIN                 0x5206  // u16 cm, large-motion minimum distance, radar cmd 34 (stock 0)
#define ATTR_STILL_MIN                  0x5207  // u16 cm, small-motion minimum distance, radar cmd 3a (stock 0)
#define ATTR_RADAR_P04                  0x5208  // u16 s, radar's own target hold time, radar cmd 04 (stock: its
                                                //   fading time, default 10)
#define ATTR_LED_MOTION                 0x5210  // bool, LED flash on motion
#define ATTR_RADAR_CFG_ERRORS           0x5211  // u8, commands without ack in the last configuration
#define ATTR_RADAR_RESTARTS             0x5212  // u16, radar re-configurations after silence
#define ATTR_RESET_DEFAULTS             0x5213  // u8, write 1: settings back to defaults
/* Timing / link settings (stored in NV) */
#define ATTR_HEARTBEAT                  0x5220  // u16 s, report straight to the coordinator (0 = off), default 300
#define ATTR_HB_FAIL_RESET              0x5221  // u8, unacknowledged heartbeats in a row before a soft reset (0 = never)
#define ATTR_POLL_MS                    0x5222  // u16 ms, radar poll period (multiple of 50), default 300
#define ATTR_MOVING_HOLD_MS             0x5223  // u16 ms, "moving" kept this long after the last moving frame
#define ATTR_SILENCE_RESTART            0x5224  // u16 s, radar reconfigured after this long without a report (0 = never)
#define ATTR_ACK_TIMEOUT_MS             0x5225  // u16 ms, wait for a radar command ack
#define ATTR_CMD_TRIES                  0x5226  // u8, tries per radar command
#define ATTR_OTA_INTERVAL               0x5227  // u16 s, OTA image query period (0 = off), default 300
#define ATTR_SETTINGS_FIRST             ATTR_MOTION_RANGE
#define ATTR_SETTINGS_LAST              ATTR_OTA_INTERVAL
#define ATTR_LIGHT_INTERVAL             0x5000  // u16 s, light measurement period (0 = off), default 5   } on the
#define ATTR_LIGHT_ZERO                 0x5001  // u16 mV, readings below count as 0 lx, default 20 } illuminance
#define ATTR_LIGHT_COEF                 0x5002  // u16, lux = mV * coef / 1000, default 1000        } cluster
#define ATTR_LIGHT_LUX                  0x5003  // u16 lx, linear value (read only)
#define ATTR_LIGHT_RAW                  0x5004  // u16 mV, PB5 voltage (read only)
#define ATTR_LIGHT_CALIBRATE            0x5005  // u16 lx, write the true illuminance to set the coefficient
/* Diagnostics */
#define ATTR_HB_FAILS                   0x5230  // u8, unacknowledged heartbeats in a row
#define ATTR_UPTIME                     0x5231  // u32 s since boot
#define ATTR_BOOT_COUNT                 0x5232  // u16, boots since the counter was created (NV)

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
    /* version 2 */
    u16 heartbeat;
    u8  hbFailReset;
    u16 pollMs;
    u16 movingHoldMs;
    u16 silenceRestart;
    u16 ackTimeoutMs;
    u8  cmdTries;
    u16 otaInterval;
    u16 lightInterval;
    u16 lightZero;
    u16 lightCoef;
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
    u8  hbFails;
    u32 uptime;
    u16 bootCount;
} app_occState_t;

typedef struct {
    u16 measuredValue;  // ZCL: 10000 * log10(lux) + 1
    u16 minValue, maxValue;
    u16 lux;
    u16 raw;
    u16 calibrate;
} app_light_t;

/* Report byte 4 of the radar = motion class (stock DP101: large / medium / small). "Moving" is held for the
   moving hold time after the last large-motion frame. */
enum { MOTION_NONE = 0, MOTION_STILL = 1, MOTION_MOVING = 2, MOTION_MEDIUM = 3 };

extern zcl_basicAttr_t g_zcl_basicAttrs;
extern zcl_identifyAttr_t g_zcl_identifyAttrs;
extern app_settings_t g_settings;
extern app_occState_t g_occ;
extern app_light_t g_light;

extern const af_simple_descriptor_t app_simpleDesc;
extern const zcl_specClusterInfo_t g_appClusterList[];
extern u8 APP_CB_CLUSTER_NUM;
extern bdb_appCb_t g_appBdbCb;
extern bdb_commissionSetting_t g_bdbCommissionSetting;

/* app_ep.c */
void settings_defaults(void);
void settings_restore(void);
void settings_save(void);
void settings_clamp(void);

/* app_zcl.c */
void app_zclProcessIncomingMsg(zclIncoming_t *pInHdlrMsg);
status_t app_basicCb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload);
status_t app_identifyCb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload);
void app_identify(u16 seconds);

/* light.c */
void light_init(void);
void light_apply(void);                 // (re)start measuring with g_settings.lightInterval
void light_calibrate(u16 refLux);

/* heartbeat.c */
void heartbeat_apply(void);             // (re)start the heartbeat timer with g_settings.heartbeat
void ota_interval_apply(void);          // (re)start the OTA query timer with g_settings.otaInterval
void app_dataCnf(void *arg);            // APS data confirm for the endpoint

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
