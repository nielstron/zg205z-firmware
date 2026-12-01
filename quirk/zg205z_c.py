"""HOBEIAN ZG-205Z/A (24 GHz MoreSense radar) with the local router firmware ZG-205Z-c.

Matches only the local firmware (manufacturer "HOBEIAN", model "ZG-205Z-c").
Occupancy cluster 0x0406: occupancy, hold time (0x0010), target distance (0x5200), motion state (0x5201),
radar settings (0x5202..0x5208, sent to the radar module), LED on motion (0x5210), radar configuration
errors (0x5211), radar restarts (0x5212), reset settings (0x5213), timing/link settings (0x5220..0x5227: heartbeat,
heartbeat failures before reset, radar poll period, moving hold, radar silence restart, radar ack timeout and
tries, OTA query period) and diagnostics (0x5230 heartbeat failures, 0x5231 uptime, 0x5232 boot count).
Illuminance cluster 0x0400 (light sensor on PB5, lux = mV like stock): measured value (ZHA's own entity) and
0x5000 interval, 0x5001 zero point, 0x5002 coefficient, 0x5003 lux, 0x5004 raw mV, 0x5005 calibrate.
Radar 0x34/0x3a are the large/small-motion minimum distances, 0x04 the radar's own hold time (stock firmware
disassembly, 2026-12-01).
All attributes are plain ZCL attributes without a manufacturer code: the firmware reports them that way.
"""

from zhaquirks.builder import QuirkBuilder
from zhaquirks.builder import EntityPlatform, EntityType, SensorDeviceClass, SensorStateClass, UnitOfLength, UnitOfTime
import zigpy.types as t
from zigpy.zcl.clusters.measurement import IlluminanceMeasurement, OccupancySensing
from zigpy.zcl.foundation import ZCLAttributeDef

from zhaquirks import CustomCluster

MANUFACTURER = "HOBEIAN"
MODEL = "ZG-205Z-c"


def _attr(attr_id, attr_type, access="rw"):
    return ZCLAttributeDef(id=attr_id, type=attr_type, access=access, is_manufacturer_specific=False)


class MotionState(t.enum8):
    none = 0
    still = 1      # radar class "small" (report byte 4 = 0x10)
    moving = 2     # "large" (0x04), held for the moving hold time
    medium = 3     # "medium" (0x08)


class Zg205Occupancy(CustomCluster, OccupancySensing):
    """Occupancy sensing with the radar attributes of the ZG-205Z-c firmware."""

    class AttributeDefs(OccupancySensing.AttributeDefs):
        target_distance = _attr(0x5200, t.uint16_t, "rp")
        motion_state = _attr(0x5201, MotionState, "rp")
        motion_range = _attr(0x5202, t.uint16_t)
        motion_sensitivity = _attr(0x5203, t.uint8_t)
        still_range = _attr(0x5204, t.uint16_t)
        still_sensitivity = _attr(0x5205, t.uint8_t)
        motion_min_range = _attr(0x5206, t.uint16_t)
        still_min_range = _attr(0x5207, t.uint16_t)
        radar_hold_time = _attr(0x5208, t.uint16_t)
        motion_led = _attr(0x5210, t.Bool)
        radar_cfg_errors = _attr(0x5211, t.uint8_t, "rp")
        radar_restarts = _attr(0x5212, t.uint16_t, "rp")
        reset_defaults = _attr(0x5213, t.uint8_t)
        heartbeat = _attr(0x5220, t.uint16_t)
        heartbeat_fail_reset = _attr(0x5221, t.uint8_t)
        radar_poll_ms = _attr(0x5222, t.uint16_t)
        moving_hold_ms = _attr(0x5223, t.uint16_t)
        radar_silence_restart = _attr(0x5224, t.uint16_t)
        radar_ack_timeout_ms = _attr(0x5225, t.uint16_t)
        radar_cmd_tries = _attr(0x5226, t.uint8_t)
        ota_interval = _attr(0x5227, t.uint16_t)
        heartbeat_failures = _attr(0x5230, t.uint8_t, "rp")
        uptime = _attr(0x5231, t.uint32_t, "rp")
        boot_count = _attr(0x5232, t.uint16_t, "rp")


class Zg205Illuminance(CustomCluster, IlluminanceMeasurement):
    """Illuminance with the light sensor settings of the ZG-205Z-c firmware."""

    class AttributeDefs(IlluminanceMeasurement.AttributeDefs):
        light_interval = _attr(0x5000, t.uint16_t)
        light_zero = _attr(0x5001, t.uint16_t)
        light_coefficient = _attr(0x5002, t.uint16_t)
        light_lux = _attr(0x5003, t.uint16_t, "rp")
        light_raw = _attr(0x5004, t.uint16_t, "rp")
        light_calibrate = _attr(0x5005, t.uint16_t)


OCC = Zg205Occupancy.AttributeDefs
LUX = Zg205Illuminance.AttributeDefs
LUX_ID = Zg205Illuminance.cluster_id
OCC_ID = Zg205Occupancy.cluster_id

# 0x0010 gets its own "Occupancy hold time" entity below; 0x0011 is not implemented.
DEFAULT_OCCUPANCY_ENTITIES_HIDDEN = (
    "PIROccupiedToUnoccupiedDelayConfigurationEntity",
    "PIRUnoccupiedToOccupiedDelayConfigurationEntity",
)

(
    QuirkBuilder(MANUFACTURER, MODEL)
    .replaces(Zg205Occupancy)
    .adds(Zg205Illuminance)     # firmware 1.0 had no 0x0400: added here, so no re-pairing is needed
    .prevent_default_entity_creation(
        endpoint_id=1, cluster_id=OccupancySensing.cluster_id,
        function=lambda entity: type(entity).__name__ in DEFAULT_OCCUPANCY_ENTITIES_HIDDEN,
    )
    # --- states
    .sensor(OCC.target_distance.name, OCC_ID, unit=UnitOfLength.CENTIMETERS, device_class=SensorDeviceClass.DISTANCE,
            state_class=SensorStateClass.MEASUREMENT, translation_key="target_distance", fallback_name="Target distance")
    .enum(OCC.motion_state.name, MotionState, OCC_ID, entity_platform=EntityPlatform.SENSOR,
          entity_type=EntityType.STANDARD, translation_key="motion_state", fallback_name="Motion state")
    .sensor(OCC.radar_cfg_errors.name, OCC_ID, entity_type=EntityType.DIAGNOSTIC,
            state_class=SensorStateClass.MEASUREMENT, translation_key="radar_cfg_errors",
            fallback_name="Radar config errors")
    .sensor(OCC.radar_restarts.name, OCC_ID, entity_type=EntityType.DIAGNOSTIC,
            state_class=SensorStateClass.TOTAL_INCREASING, translation_key="radar_restarts",
            fallback_name="Radar restarts")
    .sensor(OCC.heartbeat_failures.name, OCC_ID, entity_type=EntityType.DIAGNOSTIC,
            state_class=SensorStateClass.MEASUREMENT, translation_key="heartbeat_failures",
            fallback_name="Heartbeat failures")
    .sensor(OCC.uptime.name, OCC_ID, entity_type=EntityType.DIAGNOSTIC, unit=UnitOfTime.SECONDS,
            device_class=SensorDeviceClass.DURATION, state_class=SensorStateClass.TOTAL_INCREASING,
            translation_key="uptime", fallback_name="Uptime")
    .sensor(OCC.boot_count.name, OCC_ID, entity_type=EntityType.DIAGNOSTIC,
            state_class=SensorStateClass.TOTAL_INCREASING, translation_key="boot_count", fallback_name="Boot count")
    # --- settings
    .number(OCC.pir_o_to_u_delay.name, OCC_ID, min_value=1, max_value=3600, step=1, unit=UnitOfTime.SECONDS,
            mode="box", translation_key="occupancy_hold", fallback_name="Occupancy hold time")
    .number(OCC.motion_range.name, OCC_ID, min_value=0, max_value=1000, step=10, unit=UnitOfLength.CENTIMETERS,
            mode="box", translation_key="motion_range", fallback_name="Motion detection range")
    .number(OCC.motion_sensitivity.name, OCC_ID, min_value=1, max_value=10, step=1,
            translation_key="motion_sensitivity", fallback_name="Motion sensitivity")
    .number(OCC.still_range.name, OCC_ID, min_value=0, max_value=1000, step=10, unit=UnitOfLength.CENTIMETERS,
            mode="box", translation_key="still_range", fallback_name="Small motion detection range")
    .number(OCC.still_sensitivity.name, OCC_ID, min_value=1, max_value=10, step=1,
            translation_key="still_sensitivity", fallback_name="Small motion sensitivity")
    .number(OCC.motion_min_range.name, OCC_ID, min_value=0, max_value=1000, step=1, mode="box",
            unit=UnitOfLength.CENTIMETERS, entity_type=EntityType.CONFIG, translation_key="motion_min_range",
            fallback_name="Motion minimum range")
    .number(OCC.still_min_range.name, OCC_ID, min_value=0, max_value=1000, step=1, mode="box",
            unit=UnitOfLength.CENTIMETERS, entity_type=EntityType.CONFIG, translation_key="still_min_range",
            fallback_name="Small motion minimum range")
    .number(OCC.radar_hold_time.name, OCC_ID, min_value=0, max_value=28800, step=1, unit=UnitOfTime.SECONDS,
            mode="box", entity_type=EntityType.CONFIG, translation_key="radar_hold_time",
            fallback_name="Radar hold time")
    # --- light sensor
    .sensor(LUX.light_raw.name, LUX_ID, unit="mV", entity_type=EntityType.DIAGNOSTIC,
            state_class=SensorStateClass.MEASUREMENT, translation_key="light_raw", fallback_name="Light raw value")
    .number(LUX.light_interval.name, LUX_ID, min_value=0, max_value=3600, step=1, unit=UnitOfTime.SECONDS,
            mode="box", entity_type=EntityType.CONFIG, translation_key="light_interval",
            fallback_name="Light measurement interval")
    .number(LUX.light_zero.name, LUX_ID, min_value=0, max_value=3000, step=1, unit="mV", mode="box",
            entity_type=EntityType.CONFIG, translation_key="light_zero", fallback_name="Light zero point")
    .number(LUX.light_coefficient.name, LUX_ID, min_value=1, max_value=65000, step=1, mode="box",
            entity_type=EntityType.CONFIG, translation_key="light_coefficient", fallback_name="Light coefficient")
    .number(LUX.light_calibrate.name, LUX_ID, min_value=0, max_value=65000, step=1, unit="lx", mode="box",
            entity_type=EntityType.CONFIG, translation_key="light_calibrate", fallback_name="Calibrate light to lux")
    .number(OCC.heartbeat.name, OCC_ID, min_value=0, max_value=7000, step=1, unit=UnitOfTime.SECONDS, mode="box",
            entity_type=EntityType.CONFIG, translation_key="heartbeat", fallback_name="Heartbeat interval")
    .number(OCC.heartbeat_fail_reset.name, OCC_ID, min_value=0, max_value=255, step=1, mode="box",
            entity_type=EntityType.CONFIG, translation_key="heartbeat_fail_reset",
            fallback_name="Reset after failed heartbeats")
    .number(OCC.radar_poll_ms.name, OCC_ID, min_value=100, max_value=5000, step=50, unit=UnitOfTime.MILLISECONDS,
            mode="box", entity_type=EntityType.CONFIG, translation_key="radar_poll_ms", fallback_name="Radar poll period")
    .number(OCC.moving_hold_ms.name, OCC_ID, min_value=0, max_value=60000, step=100, unit=UnitOfTime.MILLISECONDS,
            mode="box", entity_type=EntityType.CONFIG, translation_key="moving_hold_ms", fallback_name="Moving hold time")
    .number(OCC.radar_silence_restart.name, OCC_ID, min_value=0, max_value=3600, step=1, unit=UnitOfTime.SECONDS,
            mode="box", entity_type=EntityType.CONFIG, translation_key="radar_silence_restart",
            fallback_name="Radar restart after silence")
    .number(OCC.radar_ack_timeout_ms.name, OCC_ID, min_value=50, max_value=5000, step=50,
            unit=UnitOfTime.MILLISECONDS, mode="box", entity_type=EntityType.CONFIG,
            translation_key="radar_ack_timeout_ms", fallback_name="Radar ack timeout")
    .number(OCC.radar_cmd_tries.name, OCC_ID, min_value=1, max_value=10, step=1, mode="box",
            entity_type=EntityType.CONFIG, translation_key="radar_cmd_tries", fallback_name="Radar command tries")
    .number(OCC.ota_interval.name, OCC_ID, min_value=0, max_value=65000, step=1, unit=UnitOfTime.SECONDS, mode="box",
            entity_type=EntityType.CONFIG, translation_key="ota_interval", fallback_name="OTA query interval")
    .switch(OCC.motion_led.name, OCC_ID, translation_key="motion_led", fallback_name="Motion LED")
    .switch(OCC.reset_defaults.name, OCC_ID, on_value=1, off_value=0,
            translation_key="reset_defaults", fallback_name="Reset settings to default")
    .add_to_registry()
)
