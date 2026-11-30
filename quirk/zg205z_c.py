"""HOBEIAN ZG-205Z/A (24 GHz MoreSense radar) with the local router firmware ZG-205Z-c.

Matches only the local firmware (manufacturer "HOBEIAN", model "ZG-205Z-c").
Occupancy cluster 0x0406: occupancy, hold time (0x0010), target distance (0x5200), motion state (0x5201),
radar settings (0x5202..0x5208, sent to the radar module), LED on motion (0x5210), radar configuration
errors (0x5211), radar restarts (0x5212), reset settings (0x5213).
All attributes are plain ZCL attributes without a manufacturer code: the firmware reports them that way.
"""

from zhaquirks.builder import QuirkBuilder
from zhaquirks.builder import EntityType, SensorDeviceClass, SensorStateClass, UnitOfLength, UnitOfTime
import zigpy.types as t
from zigpy.zcl.clusters.measurement import OccupancySensing
from zigpy.zcl.foundation import ZCLAttributeDef

from zhaquirks import CustomCluster

MANUFACTURER = "HOBEIAN"
MODEL = "ZG-205Z-c"


def _attr(attr_id, attr_type, access="rw"):
    return ZCLAttributeDef(id=attr_id, type=attr_type, access=access, is_manufacturer_specific=False)


class MotionState(t.enum8):
    none = 0
    still = 1
    moving = 2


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
        radar_param_04 = _attr(0x5208, t.uint16_t)
        motion_led = _attr(0x5210, t.Bool)
        radar_cfg_errors = _attr(0x5211, t.uint8_t, "rp")
        radar_restarts = _attr(0x5212, t.uint16_t, "rp")
        reset_defaults = _attr(0x5213, t.uint8_t)


OCC = Zg205Occupancy.AttributeDefs
OCC_ID = Zg205Occupancy.cluster_id

# 0x0010 gets its own "Occupancy hold time" entity below; 0x0011 is not implemented.
DEFAULT_OCCUPANCY_ENTITIES_HIDDEN = (
    "PIROccupiedToUnoccupiedDelayConfigurationEntity",
    "PIRUnoccupiedToOccupiedDelayConfigurationEntity",
)

(
    QuirkBuilder(MANUFACTURER, MODEL)
    .replaces(Zg205Occupancy)
    .prevent_default_entity_creation(
        endpoint_id=1, cluster_id=OccupancySensing.cluster_id,
        function=lambda entity: type(entity).__name__ in DEFAULT_OCCUPANCY_ENTITIES_HIDDEN,
    )
    # --- states
    .sensor(OCC.target_distance.name, OCC_ID, unit=UnitOfLength.CENTIMETERS, device_class=SensorDeviceClass.DISTANCE,
            state_class=SensorStateClass.MEASUREMENT, translation_key="target_distance", fallback_name="Target distance")
    .enum(OCC.motion_state.name, MotionState, OCC_ID, entity_type=EntityType.STANDARD,
          translation_key="motion_state", fallback_name="Motion state")
    .sensor(OCC.radar_cfg_errors.name, OCC_ID, entity_type=EntityType.DIAGNOSTIC,
            state_class=SensorStateClass.MEASUREMENT, translation_key="radar_cfg_errors",
            fallback_name="Radar config errors")
    .sensor(OCC.radar_restarts.name, OCC_ID, entity_type=EntityType.DIAGNOSTIC,
            state_class=SensorStateClass.TOTAL_INCREASING, translation_key="radar_restarts",
            fallback_name="Radar restarts")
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
            entity_type=EntityType.CONFIG, translation_key="motion_min_range", fallback_name="Radar parameter 34")
    .number(OCC.still_min_range.name, OCC_ID, min_value=0, max_value=1000, step=1, mode="box",
            entity_type=EntityType.CONFIG, translation_key="still_min_range", fallback_name="Radar parameter 3A")
    .number(OCC.radar_param_04.name, OCC_ID, min_value=0, max_value=65535, step=1, mode="box",
            entity_type=EntityType.CONFIG, translation_key="radar_param_04", fallback_name="Radar parameter 04")
    .switch(OCC.motion_led.name, OCC_ID, translation_key="motion_led", fallback_name="Motion LED")
    .switch(OCC.reset_defaults.name, OCC_ID, on_value=1, off_value=0,
            translation_key="reset_defaults", fallback_name="Reset settings to default")
    .add_to_registry()
)
