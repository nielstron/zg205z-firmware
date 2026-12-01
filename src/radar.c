/* ZG-205Z-c: MoreSense radar module on UART PD7/PA0, 115200 8N1 (protocol: zg205z-radar/PROTOCOL.md).
 *
 * Frames (both directions): DIR CMD LEN payload[LEN] SUM16-LE, DIR 0x58 = to radar, 0x59 = from radar.
 * The main chip polls with 58 30 (no payload) every 300 ms; the radar answers with a 20-byte report:
 *   [3] 1 = target, 0 = none   [4] 0x04 moving, 0x10 not moving   [5..6] distance mm (88 mm bins)
 * Settings are acked with 59 CMD 01 00. After a setting the stock firmware sends d1 00, d1 01 (restart). */
#include "tl_common.h"
#include "zb_api.h"
#include "zcl_include.h"
#include "zg205z.h"

#define TICK_MS             50
#define BOOT_DELAY_MS       1000
/* Poll period, ack timeout, tries, silence restart and the moving hold time are settings (g_settings, 0x5222..0x5226). */

/* ---------- UART: DMA receive into rxDma, copied to a ring buffer in the IRQ callback ---------- */
#define RX_DMA_LEN  64
#define RING_LEN    256
__attribute__((aligned(4))) static u8 rxDma[RX_DMA_LEN];
static u8 ring[RING_LEN];
static volatile u16 ringHead, ringTail;

static void radar_uartRxCb(void)
{
    u32 n;
    memcpy(&n, rxDma, 4);   // DMA writes the received length into the first 4 bytes
    if (n > RX_DMA_LEN - 4) {
        n = RX_DMA_LEN - 4;
    }
    for (u32 i = 0; i < n; i++) {
        u16 next = (ringHead + 1) % RING_LEN;
        if (next == ringTail) {
            break;  // overflow: drop
        }
        ring[ringHead] = rxDma[4 + i];
        ringHead = next;
    }
    memset(rxDma, 0, 4);
}

static void radar_send(u8 cmd, u8 len, u16 val)
{
    u8 f[8];
    f[0] = 0x58; f[1] = cmd; f[2] = len;
    if (len >= 1) f[3] = val & 0xff;
    if (len >= 2) f[4] = val >> 8;
    u16 sum = 0;
    for (u8 i = 0; i < 3 + len; i++) {
        sum += f[i];
    }
    f[3 + len] = sum & 0xff;
    f[4 + len] = sum >> 8;
    drv_uart_tx_start(f, 5 + len);
}

/* ---------- command queue ---------- */
typedef struct { u8 cmd, len; u16 val; } radar_cmd_t;
#define QLEN 16
static radar_cmd_t q[QLEN];
static u8 qHead, qCount;
static u8 tries;
static u32 sentTick;
static bool waitAck;
static u8 cfgErrors;
static bool cfgRunning;
/* Long spans are timed in seconds (ev_rtc_secondsGet): clock_time() wraps every 268 s on the 8258, and
 * clock_time_exceed(ref, us) overflows above 268 s. */
static u32 lastReportSec;

static void q_push(u8 cmd, u8 len, u16 val)
{
    if (qCount < QLEN) {
        q[(qHead + qCount) % QLEN] = (radar_cmd_t){ cmd, len, val };
        qCount++;
    }
}

static void q_pop(void)
{
    qHead = (qHead + 1) % QLEN;
    qCount--;
    waitAck = FALSE;
    tries = 0;
    if (qCount == 0) {
        lastReportSec = ev_rtc_secondsGet();    // the time spent configuring is no silence
    }
    if (qCount == 0 && cfgRunning) {
        cfgRunning = FALSE;
        g_occ.cfgErrors = cfgErrors;
    }
}

static void push_setting(u16 attrId)
{
    switch (attrId) {
    case ATTR_MOTION_MIN:   q_push(0x34, 2, g_settings.motionMin); break;
    case ATTR_MOTION_SENS:  q_push(0x35, 1, 10 - g_settings.motionSens); break;
    case ATTR_MOTION_RANGE: q_push(0xd2, 2, g_settings.motionRange); break;
    case ATTR_STILL_RANGE:  q_push(0x39, 2, g_settings.stillRange); break;
    case ATTR_STILL_MIN:    q_push(0x3a, 2, g_settings.stillMin); break;
    case ATTR_STILL_SENS:   q_push(0x3b, 1, 10 - g_settings.stillSens); break;
    case ATTR_RADAR_P04:    q_push(0x04, 2, g_settings.p04); break;
    default: break;
    }
}

static void push_restart(void)
{
    q_push(0xd1, 1, 0);
    q_push(0xd1, 1, 1);
}

void radar_configure(void)
{
    static const u16 ids[] = { ATTR_MOTION_MIN, ATTR_MOTION_SENS, ATTR_MOTION_RANGE,
                               ATTR_STILL_RANGE, ATTR_STILL_MIN, ATTR_STILL_SENS, ATTR_RADAR_P04 };
    qCount = 0;
    waitAck = FALSE;
    tries = 0;
    cfgErrors = 0;
    cfgRunning = TRUE;
    for (u8 i = 0; i < ARRAY_SIZE(ids); i++) {
        push_setting(ids[i]);
    }
    push_restart();
}

void radar_apply_setting(u16 attrId)
{
    u8 before = qCount;
    push_setting(attrId);
    if (qCount != before) {
        push_restart();
    }
}

/* ---------- presence logic ---------- */
static u32 lastPresentSec, lastMovingTick, lastMovingSec;
static bool everMoving;     // large motion within the moving hold time

static void radar_report(const u8 *f)
{
    bool present = f[3] == 1;
    bool moving = present && f[4] == 0x04;     // byte 4: 0x04 large, 0x08 medium, 0x10 small motion
    bool medium = present && f[4] == 0x08;
    u32 now = clock_time();
    u32 nowSec = ev_rtc_secondsGet();
    lastReportSec = nowSec;

    g_occ.distance = present ? (f[5] | (f[6] << 8)) / 10 : 0;

    if (present) {
        lastPresentSec = nowSec;
        g_occ.occupancy = 1;
    } else if (g_occ.occupancy && (g_settings.fading == 0 || nowSec - lastPresentSec > g_settings.fading)) {
        // whole seconds: '>' never clears early (at most 1 s late)
        g_occ.occupancy = 0;
    }

    if (moving) {
        lastMovingTick = now;
        lastMovingSec = nowSec;
        everMoving = TRUE;
    } else if (everMoving && (clock_time_exceed(lastMovingTick, (u32)g_settings.movingHoldMs * 1000)
                              || nowSec - lastMovingSec > 100)) {  // (tick difference wraps after 268 s)
        everMoving = FALSE;
    }
    u8 st = MOTION_NONE;
    if (everMoving) {
        st = MOTION_MOVING;
    } else if (medium) {
        st = MOTION_MEDIUM;
    } else if (present) {
        st = MOTION_STILL;
    }
    if (st == MOTION_MOVING && g_occ.motionState != MOTION_MOVING && g_settings.ledMotion) {
        led_blink(1, 80, 0);
    }
    g_occ.motionState = st;
}

/* ---------- frame parser ---------- */
static u8 fb[48];
static u8 fn;

static void radar_frame(const u8 *f, u8 len)
{
    u8 cmd = f[1];
    if (cmd == 0x30 && len == 20) {
        radar_report(f);
    } else if (waitAck && qCount && cmd == q[qHead].cmd && len == 1) {
        if (f[3] != 0) {
            cfgErrors++;
        }
        q_pop();
    }
}

static void radar_parse(void)
{
    while (ringTail != ringHead) {
        u8 c = ring[ringTail];
        ringTail = (ringTail + 1) % RING_LEN;
        if (fn == 0 && c != 0x59) {
            continue;   // boot log text and noise
        }
        fb[fn++] = c;
        while (fn >= 3) {
            u8 len = fb[2];
            if (len > sizeof(fb) - 5) {
                goto resync;
            }
            if (fn < len + 5) {
                break;
            }
            u16 sum = 0;
            for (u8 i = 0; i < len + 3; i++) {
                sum += fb[i];
            }
            if (sum == (fb[len + 3] | (fb[len + 4] << 8))) {
                radar_frame(fb, len);
                fn = 0;
                break;
            }
resync:     /* drop the first byte and look for the next 0x59 in what is buffered */
            {
                u8 k = 1;
                while (k < fn && fb[k] != 0x59) k++;
                memmove(fb, fb + k, fn - k);
                fn -= k;
            }
        }
    }
}

/* ---------- scheduler ---------- */
static s32 radar_start(void *arg);
static s32 radar_powerOn(void *arg);
static s32 radar_tick(void *arg)
{
    static u16 pollMs;
    if (qCount) {
        if (waitAck && clock_time_exceed(sentTick, (u32)g_settings.ackTimeoutMs * 1000)) {
            waitAck = FALSE;
            if (++tries >= g_settings.cmdTries) {
                cfgErrors++;
                q_pop();
            }
        }
        if (qCount && !waitAck) {
            radar_send(q[qHead].cmd, q[qHead].len, q[qHead].val);
            sentTick = clock_time();
            waitAck = TRUE;
        }
        return 0;
    }
    /* No reports (radar silent or restarting): let occupancy and motion expire anyway. */
    u32 nowSec = ev_rtc_secondsGet();
    if (nowSec - lastReportSec > 2 && (g_occ.occupancy || g_occ.motionState != MOTION_NONE)
        && (g_settings.fading == 0 || nowSec - lastPresentSec > g_settings.fading)) {
        g_occ.occupancy = 0;
        g_occ.motionState = MOTION_NONE;
        g_occ.distance = 0;
        everMoving = FALSE;
    }
    pollMs += TICK_MS;
    if (pollMs >= g_settings.pollMs) {
        pollMs = 0;
        radar_send(0x30, 0, 0);
    }
    if (g_settings.silenceRestart && nowSec - lastReportSec >= g_settings.silenceRestart) {
        /* like stock: radar power off for 1 s (PB6), then configure it again after its boot time */
        g_occ.restarts++;
        gpio_write(RADAR_POWER_PIN, 0);
        TL_ZB_TIMER_SCHEDULE(radar_powerOn, NULL, 1000);
        return -1;  // radar_start() schedules this tick again
    }
    return 0;
}

static s32 radar_powerOn(void *arg)
{
    gpio_write(RADAR_POWER_PIN, 1);
    TL_ZB_TIMER_SCHEDULE(radar_start, NULL, BOOT_DELAY_MS);
    return -1;
}

static s32 radar_start(void *arg)
{
    radar_configure();
    lastReportSec = ev_rtc_secondsGet();
    TL_ZB_TIMER_SCHEDULE(radar_tick, NULL, TICK_MS);
    return -1;
}

void radar_init(void)
{
    drv_uart_pin_set(RADAR_UART_TX, RADAR_UART_RX);
    drv_uart_init(RADAR_BAUD, rxDma, RX_DMA_LEN, radar_uartRxCb);
    TL_ZB_TIMER_SCHEDULE(radar_start, NULL, BOOT_DELAY_MS);
}

void radar_task(void)
{
    g_occ.uptime = ev_rtc_secondsGet();     // readable at any time (also sent with every heartbeat)
    /* The 8258 UART stops receiving after an RX error (framing: the radar's boot output, noise) until the error flag
       is cleared; Telink's zbhci does the same in its UART task. Without this, RX was dead from boot. */
    drv_uart_exceptionProcess();
    radar_parse();
}
