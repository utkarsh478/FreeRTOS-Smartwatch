#include "sensor_task.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "main.h"

#include "task.h"
#include "max30100.h"
#include "ui_task.h"
#include "log.h"

//IR value

#define FINGER_MIN       20000u
#define FINGER_MAX		 37000u

#define SAMPLE_MS        10u      /* 100 samples/s */
#define MIN_BEAT_MS      300u     /* faster than 200 BPM = noise   */
#define MAX_BEAT_MS      1500u    /* slower than 40 BPM = missed beat, don't use it */
#define NO_BEAT_MS       3000u    /* no beat for 3 s -> show "--" (2 s was one missed beat at 60 BPM) */
#define READ_PERIOD_MS   50u      /* read the FIFO every 50 ms = 5 samples; it holds 16 (160 ms) */
#define SETTLE_MS        2000u    /* finger just placed: let the DC filter catch up, no beat detection */
#define INIT_TRIES       5u       /* sensor start-up attempts, 1 s apart */

#define IV_COUNT         5u       /* BPM = median of the last 5 beat intervals */
#define IV_MIN_SHOW      3u       /* first reading after 3 intervals (4 beats) */

/* 1 = print the filtered signal every sample ("lp,threshold") for a serial plotter.
 * Use it to see how big the pulse really is. Set back to 0 for normal use. */
#define PLOT_SIGNAL      0

static TaskHandle_t s_task;


/* ---------- Beat detection: one call per sample (100 Hz) ---------- */

static uint32_t s_n;              /* sample counter: 1 count = 10 ms */
static uint32_t s_last_beat;
static uint32_t s_finger_since;   /* sample count when the finger was placed */
static bool     s_finger, s_above, s_shown, s_have_beat;
static float    s_dc, s_mean, s_lp, s_env;
static uint16_t s_iv[IV_COUNT];   /* last beat intervals, ms (ring buffer) */
static uint8_t  s_iv_i, s_iv_n;

static void report(uint16_t bpm)
{
    s_shown = (bpm != 0);
    ui_post_bpm(bpm);
    char line[32];
    snprintf(line, sizeof(line), "bpm %u\r\n", bpm);
    log_print(line);
}

/* Median of the stored intervals. One missed beat (double interval) or one
 * extra beat (half interval) cannot move it, unlike the old average. */
static uint16_t median_interval(void)
{
    uint16_t t[IV_COUNT];
    for (uint8_t i = 0; i < s_iv_n; i++) {           /* insertion sort, max 5 items */
        uint16_t v = s_iv[i];
        int8_t j = (int8_t)i - 1;
        while (j >= 0 && t[j] > v) { t[j + 1] = t[j]; j--; }
        t[j + 1] = v;
    }
    return t[s_iv_n / 2u];
}

static void process_sample(uint32_t ir)
{
    s_n++;

    //Finger check

    if ((ir < FINGER_MIN) || (ir > FINGER_MAX)) {
        if (s_finger) {
            s_finger = false;
            report(0);            // no print
        }
        return;
    }

    //finger placed
    if (!s_finger) {
        s_finger = true;
        s_dc = (float)ir;  s_mean = 0;  s_lp = 0;  s_env = 0;
        s_above = false;   s_have_beat = false;
        s_iv_n = 0;        s_iv_i = 0;
        s_last_beat = s_n; s_finger_since = s_n;
    }

    // 1) Remove the DC level: using EMA new sample = 4%
    //slow moving


    s_dc += 0.04f * ((float)ir - s_dc);

    //* 2) Invert: more blood = less light, so each beat becomes a bump.
    float ac = s_dc - (float)ir;

    //remove offset
    s_mean += 0.04f * (ac - s_mean);
    ac -= s_mean;

    //3) Smooth: low-pass, corner ~4.6 Hz (above 200 BPM = 3.3 Hz).
    //EMA fast moving, new sample = 25%
    s_lp += 0.25f * (ac - s_lp);


    // 4) Settle: the jump when the finger lands is thousands of counts, the
    //	only filter updates ,wait for 2sec for ac value to settle

    if ((s_n - s_finger_since) * SAMPLE_MS < SETTLE_MS) {
        s_env = 0;
        s_last_beat = s_n;
        return;
    }

    //5) check for the peak and not dip
    // if last peak is less the current peak rise env by 10 %
    //else fall env 0.5%
    // adaptive thressholding  30 %of the peak

    float a = (s_lp > 0) ? s_lp : -s_lp;
    if (a > s_env) s_env += 0.1f * (a - s_env);
    else           s_env *= 0.995f;
    float h = 0.3f * s_env;

    /* 6) A beat = the signal rising through +h (hysteresis: must fall below -h first). */
    if (!s_above && s_lp > h) {
        s_above = true;
        uint32_t dt = (s_n - s_last_beat) * SAMPLE_MS;
        if (!s_have_beat) {                        /* first beat after settle: start timing */
            s_have_beat = true;
            s_last_beat = s_n;
        } else if (dt >= MIN_BEAT_MS) {
            s_last_beat = s_n;
            if (dt <= MAX_BEAT_MS) {
                s_iv[s_iv_i] = (uint16_t)dt;
                s_iv_i = (uint8_t)((s_iv_i + 1u) % IV_COUNT);
                if (s_iv_n < IV_COUNT) s_iv_n++;
                if (s_iv_n >= IV_MIN_SHOW) {
                    uint16_t m = median_interval();
                    report((uint16_t)((60000u + m / 2u) / m));
                    /* rounded */
                }
            }
        }
    } else if (s_above && s_lp < -h) {
        s_above = false;
    }

    /* 7) Finger on but no beat for 3 s (bad contact, movement): back to "--". */
    if (s_shown && (s_n - s_last_beat) * SAMPLE_MS > NO_BEAT_MS) {
        report(0);
    }
}

/* ---------- The task ---------- */

static void sensor_task(void *arg)
{
    (void)arg;
    static uint32_t ir[MAX30100_FIFO_DEPTH];
    char line[64];


    uint32_t attempt = 1;
    while (!max30100_init()) {
        if (attempt >= INIT_TRIES) {
            snprintf(line, sizeof(line), "MAX30100 not found after %lu tries: check wiring / address 0x57\r\n",
                     (unsigned long)attempt);
            log_print(line);

            for (;;) vTaskDelay(portMAX_DELAY);    /* park this task; the rest keeps running */
        }
        attempt++;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    log_print("MAX30100 ok\r\n");

    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        /* Periodic task: wake exactly every 50 ms, read ~5 samples.
         * Deadline: the FIFO holds 16 samples = 160 ms, so there is ~110 ms of slack. */
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(READ_PERIOD_MS));

        uint8_t lost;
        uint8_t n = max30100_read_ir(ir, MAX30100_FIFO_DEPTH, &lost);
        if (lost) {
            snprintf(line, sizeof(line), "lost %u samples\r\n", lost);
            log_print(line);   /* proof of a missed deadline */
        }

        for (uint8_t i = 0; i < n; i++) {
            process_sample(ir[i]);
        }

        // used for finding free space in task space

        UBaseType_t freeW2 = uxTaskGetStackHighWaterMark(NULL);
        char line[40];
        snprintf(line, sizeof line, "sensor stack used %lu/512 free %lu\r\n",
                 (unsigned long)(256 - freeW2), (unsigned long)freeW2);
        log_print(line);

    }
}

void sensor_task_start(void)
{
    BaseType_t ok = xTaskCreate(sensor_task, "Sensor", 206, NULL, tskIDLE_PRIORITY + 3, &s_task);
    configASSERT(ok == pdPASS);
}
