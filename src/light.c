/* ZG-205Z-c: light sensor on PB5 (TLSR8258 ADC, base mode: 1.2 V reference, 1/8 prescaler, 14 bit).
 *
 * Like the stock firmware (disassembly of 0x10013001, checked against 10 days of its reports in HA): the sensor is
 * always powered, the PB5 voltage in mV *is* the lux value, readings below 20 mV count as 0, sampled every 5 s.
 * Here additionally lux = (mV - 0) * coefficient / 1000 with a configurable zero point, and a calibration entry.
 * Reported in the standard Illuminance Measurement cluster: MeasuredValue = 10000 * log10(lux) + 1 (0 = dark). */
#include "tl_common.h"
#include "zb_api.h"
#include "zcl_include.h"
#include "zg205z.h"

static ev_timer_event_t *lightEvt = NULL;

/* 10000 * log10(x) + 1 for x >= 1 (soft-float; error < 1 unit). ln(m) for m in [1,2) via 2*atanh((m-1)/(m+1)). */
static u16 lux_to_zcl(u32 lux)
{
    if (lux == 0) {
        return 0;
    }
    int e = 0;
    while ((lux >> e) >= 2) {
        e++;
    }
    float m = (float)lux / (float)(1u << e);     // 1 <= m < 2
    float z = (m - 1.0f) / (m + 1.0f), z2 = z * z;
    float ln_m = 2.0f * z * (1.0f + z2 * (1.0f / 3 + z2 * (1.0f / 5 + z2 * (1.0f / 7 + z2 / 9))));
    float log10x = (ln_m + (float)e * 0.69314718f) * 0.43429448f;
    u32 v = (u32)(10000.0f * log10x + 1.5f);   // +1 per ZCL, +0.5 to round
    return v > 0xfffe ? 0xfffe : v;
}

static void light_measure(void)
{
    u16 mv = drv_get_adc_data();
    g_light.raw = mv;
    u32 lux = mv < g_settings.lightZero ? 0 : (u32)mv * g_settings.lightCoef / 1000;
    g_light.lux = lux > 0xffff ? 0xffff : lux;
    g_light.measuredValue = lux_to_zcl(lux);
}

static s32 light_timerCb(void *arg)
{
    if (!g_settings.lightInterval) {
        lightEvt = NULL;
        return -1;
    }
    light_measure();
    return g_settings.lightInterval * 1000;
}

void light_apply(void)
{
    if (lightEvt) {
        TL_ZB_TIMER_CANCEL(&lightEvt);
    }
    if (g_settings.lightInterval) {
        lightEvt = TL_ZB_TIMER_SCHEDULE(light_timerCb, NULL, 2000);   // first reading 2 s after boot, like stock
    }
}

/* Calibration: the true illuminance (lux) entered while the sensor sees the same steady light.
   coefficient = reference * 1000 / mV. Refused below the zero point. */
void light_calibrate(u16 refLux)
{
    light_measure();
    if (refLux && g_light.raw >= g_settings.lightZero && g_light.raw) {
        u32 k = (u32)refLux * 1000 / g_light.raw;
        g_settings.lightCoef = k < 1 ? 1 : (k > 65000 ? 65000 : k);
        settings_save();
        light_measure();
    }
}

void light_init(void)
{
    drv_adc_init();
    drv_adc_mode_pin_set(DRV_ADC_BASE_MODE, LIGHT_ADC_PIN);
    drv_adc_enable(TRUE);
    light_apply();
}
