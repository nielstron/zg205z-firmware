/* ZG-205Z-c: LED (PC0, active low) and button (PD3, active low). */
#include "tl_common.h"
#include "zb_api.h"
#include "zcl_include.h"
#include "bdb.h"
#include "zg205z.h"

#define LONG_PRESS_US       (5 * 1000 * 1000)   // factory reset / leave
#define DEBOUNCE_US         (30 * 1000)

static ev_timer_event_t *ledTimerEvt = NULL;
static u8  ledTimes;
static u16 ledOnMs, ledOffMs;
static bool ledOn;

void led_set(bool on)
{
    drv_gpio_write(LED_PIN, on ? LED_ON : LED_OFF);
    ledOn = on;
}

void led_init(void)
{
    led_set(FALSE);
}

static s32 led_timerCb(void *arg)
{
    if (ledOn) {
        led_set(FALSE);
        if (--ledTimes == 0) {
            ledTimerEvt = NULL;
            return -1;
        }
        return ledOffMs;
    }
    led_set(TRUE);
    return ledOnMs;
}

void led_blink(u8 times, u16 onMs, u16 offMs)
{
    if (times == 0) {
        return;
    }
    if (ledTimerEvt) {
        TL_ZB_TIMER_CANCEL(&ledTimerEvt);
    }
    ledTimes = times;
    ledOnMs = onMs;
    ledOffMs = offMs ? offMs : 1;
    led_set(TRUE);
    ledTimerEvt = TL_ZB_TIMER_SCHEDULE(led_timerCb, NULL, onMs);
}

void led_blink_stop(void)
{
    if (ledTimerEvt) {
        TL_ZB_TIMER_CANCEL(&ledTimerEvt);
    }
    led_set(FALSE);
}

/* Called from app_task(): short press = identify blink / start joining, 5 s = leave + factory new. */
void button_task(void)
{
    static u32 pressTick, changeTick;
    static bool pressed, longDone;
    bool now = drv_gpio_read(BUTTON_PIN) ? (BUTTON_PRESSED == 1) : (BUTTON_PRESSED == 0);
    if (now != pressed) {
        if (!clock_time_exceed(changeTick, DEBOUNCE_US)) {
            return;
        }
        changeTick = clock_time();
        pressed = now;
        if (pressed) {
            pressTick = clock_time();
            longDone = FALSE;
        } else if (!longDone) {
            if (zb_isDeviceJoinedNwk()) {
                led_blink(1, 300, 0);
            } else {
                led_blink(3, 100, 100);
                bdb_networkSteerStart();
            }
        }
        return;
    }
    changeTick = clock_time();
    if (pressed && !longDone && clock_time_exceed(pressTick, LONG_PRESS_US)) {
        longDone = TRUE;
        led_blink(5, 100, 100);
        zb_factoryReset();
    }
}
