#include "ui_task.h"

#include <stdio.h>
#include <string.h>

#include "main.h"
#include "task.h"
#include "queue.h"
#include "timers.h"
#include "ssd1306.h"
#include "ssd1306_fonts.h"
#include "i2c_bus.h"
#include "exti.h"
#include "buzzer.h"
#include "log.h"

#define REPEAT_DELAY_MS  500u     /* hold this long before auto-repeat starts */
#define REPEAT_RATE_MS   120u     /* then one step every 120 ms               */
#define SLEEP_AFTER_MS   15000u   /* screen off after 15 s without a press    */
#define SW_REFRESH_MS    100u     /* stopwatch redraw rate while running      */

/* ================= Events: everything UITask reacts to ================= */

typedef enum { EV_BUTTON, EV_TIME, EV_ALARM, EV_SLEEP, EV_BPM } UiEventType;

typedef struct {
    UiEventType type;
    union {
        uint8_t   button;    /* EV_BUTTON */
        WatchTime time;      /* EV_TIME   */
        bool      ringing;   /* EV_ALARM  */
        uint16_t  bpm;       /* EV_BPM    */
    };
} UiEvent;

static QueueHandle_t event_data_queue; //queue to transfer the data like 1.type of event(5). and the data regarding that event.
static TimerHandle_t s_sleep_timer;  //software timer

void ui_post_button_from_isr(Button b, BaseType_t *woken)
{
    if (event_data_queue == NULL) return;
    UiEvent ev = { .type = EV_BUTTON, .button = (uint8_t)b };
    xQueueSendFromISR(event_data_queue, &ev, woken);       /* full queue -> dropped, never blocks */
}

void ui_post_time(const WatchTime *t)
{
    if (event_data_queue == NULL) return;
    UiEvent ev = { .type = EV_TIME, .time = *t };
    xQueueSend(event_data_queue, &ev, 0);                  /* next tick comes in 1 s anyway */
}

void ui_post_alarm(bool ringing)
{
    if (event_data_queue == NULL) return;
    UiEvent ev = { .type = EV_ALARM, .ringing = ringing };
    xQueueSend(event_data_queue, &ev, 0);                  /* may run in the timer task: never block */
}

void ui_post_bpm(uint16_t bpm)
{
    if (event_data_queue == NULL) return;
    UiEvent ev = { .type = EV_BPM, .bpm = bpm };
    xQueueSend(event_data_queue, &ev, 0);                  /* never make SensorTask wait */
}

/* Inactivity timer expired. Runs in the timer task, which must not touch I2C,
 * so it only asks UITask to switch the display off. */
static void sleep_cb(TimerHandle_t t)
{
    (void)t;
    UiEvent ev = { .type = EV_SLEEP };
    xQueueSend(event_data_queue, &ev, 0);
}

/* ================= State ================= */

typedef enum { SCR_HOME, SCR_MENU, SCR_STOPWATCH, SCR_ALARM, SCR_SETTIME } Screen;

static const char *const MENU_ITEMS[] = { "Stopwatch", "Alarm", "Set time", "Back" };
#define MENU_COUNT      (sizeof MENU_ITEMS / sizeof MENU_ITEMS[0])
#define SETTIME_FIELDS  5u       /* HH, MM, DD, MO, YY */
#define ALARM_FIELDS    3u       /* HH, MM, ON/OFF     */

static Screen       s_screen = SCR_HOME;
static uint8_t      s_cursor;            /* on which row of menu          */
static uint8_t      s_field;             /* field being edited            */
static WatchTime    s_now;               /* latest time from TimeTask     */
static bool         s_have_time;
static WatchTime    s_edit;              /* working copy on Set time      */
static AlarmSetting s_alarm_edit;        /* working copy on Alarm         */
static bool         s_ringing;           /* alarm overlay on top of everything */
static bool         s_asleep;            /* display switched off          */
static uint16_t     s_bpm;               /* 0 = no finger / no reading    */
static Button       s_held = BTN_COUNT;  /* UP/DOWN held in an edit screen, else BTN_COUNT */
static TickType_t   s_held_since;

/* ================= Stopwatch: measured from the tick count, so it cannot drift ================= */

static bool       s_sw_running;
static TickType_t s_sw_start;            /* tick when last started            */
static uint32_t   s_sw_total_ms;         /* time banked from earlier runs     */
static TickType_t s_sw_last_draw;

static uint32_t sw_elapsed_ms(void)
{
    uint32_t ms = s_sw_total_ms;
    if (s_sw_running) {
        ms += (uint32_t)(xTaskGetTickCount() - s_sw_start) * portTICK_PERIOD_MS;
    }
    return ms;
}

static void sw_start_stop(void)
{
    TickType_t now = xTaskGetTickCount();
    if (s_sw_running) {
        s_sw_total_ms += (uint32_t)(now - s_sw_start) * portTICK_PERIOD_MS;   /* bank it */
        s_sw_running = false;
    } else {
        s_sw_start = now;
        s_sw_running = true;
    }
}

static bool sw_visible_and_running(void)
{
    return s_sw_running && s_screen == SCR_STOPWATCH && !s_ringing && !s_asleep;
}

/* ================= Editing ================= */

static uint8_t days_in_month(uint8_t month, uint8_t yy)
{
    static const uint8_t d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month == 2 && (yy % 4u) == 0u) return 29;       /* every 4th year is leap in 2000..2099 */
    return d[month - 1];
}

/* +1 / -1 with wrap-around inside [lo, hi]. */
static uint8_t step(uint8_t v, int8_t dir, uint8_t lo, uint8_t hi)
{
    if (dir > 0) return (v >= hi) ? lo : (uint8_t)(v + 1);
    return (v <= lo) ? hi : (uint8_t)(v - 1);
}

static void edit_value(int8_t dir)
{
    if (s_screen == SCR_SETTIME) {
        switch (s_field) {
        case 0: s_edit.hour  = step(s_edit.hour,  dir, 0, 23); break;
        case 1: s_edit.min   = step(s_edit.min,   dir, 0, 59); break;
        case 2: s_edit.day   = step(s_edit.day,   dir, 1, days_in_month(s_edit.month, s_edit.year)); break;
        case 3: s_edit.month = step(s_edit.month, dir, 1, 12); break;
        case 4: s_edit.year  = step(s_edit.year,  dir, 0, 99); break;
        }
        uint8_t dim = days_in_month(s_edit.month, s_edit.year);
        if (s_edit.day > dim) s_edit.day = dim;          /* e.g. 31 -> 30 when month changes */
    } else if (s_screen == SCR_ALARM) {
        switch (s_field) {
        case 0: s_alarm_edit.hour = step(s_alarm_edit.hour, dir, 0, 23); break;
        case 1: s_alarm_edit.min  = step(s_alarm_edit.min,  dir, 0, 59); break;
        case 2: s_alarm_edit.on   = !s_alarm_edit.on;                    break;
        }
    }
}

static bool is_editing(void)
{
    return s_screen == SCR_SETTIME || s_screen == SCR_ALARM;
}

/* ================= Button handling: the state machine ================= */

static void handle_button(Button b)
{
    //if alarm goes on and if up button is pressed then alarm+5
	//else if any other button the alarm goes off
    if (s_ringing) {
        buzzer_ring_stop();
        if (b == BTN_UP) {
            time_request_snooze();
            log_print("snooze 5 min\r\n");
        }
        s_ringing = false;
        return;
    }

    //if current screen is ___ then handle that.

    switch (s_screen) {
    case SCR_HOME:
        if (b == BTN_SELECT) { s_screen = SCR_MENU; s_cursor = 0; }
        break;

    case SCR_MENU:
        if (b == BTN_UP)   s_cursor = (uint8_t)((s_cursor + MENU_COUNT - 1) % MENU_COUNT);
        if (b == BTN_DOWN) s_cursor = (uint8_t)((s_cursor + 1) % MENU_COUNT);
        if (b == BTN_SELECT) {
            s_field = 0;
            switch (s_cursor) {
            case 0: s_screen = SCR_STOPWATCH;                                   break;
            case 1: s_screen = SCR_ALARM;   s_alarm_edit = time_get_alarm();    break;
            case 2: s_screen = SCR_SETTIME; s_edit = s_now;                     break;
            default: s_screen = SCR_HOME;                                       break;
            }
        }
        break;

    case SCR_STOPWATCH:
        if (b == BTN_UP)                      sw_start_stop();
        if (b == BTN_DOWN && !s_sw_running)   s_sw_total_ms = 0;        /* reset only when stopped */
        if (b == BTN_SELECT)                  s_screen = SCR_HOME;      /* keeps running */
        break;

    case SCR_ALARM:
    case SCR_SETTIME:
        if (b == BTN_UP || b == BTN_DOWN) {
            edit_value(b == BTN_UP ? +1 : -1);
            s_held = b;                       /* start watching for hold-to-repeat */
            s_held_since = xTaskGetTickCount();
        }
        if (b == BTN_SELECT) {
            s_field++;
            if (s_screen == SCR_SETTIME && s_field >= SETTIME_FIELDS) {
                time_request_set(&s_edit);    /* TimeTask writes the RTC */
                s_screen = SCR_HOME;
            } else if (s_screen == SCR_ALARM && s_field >= ALARM_FIELDS) {
                time_request_alarm(&s_alarm_edit);
                s_screen = SCR_HOME;
            }
        }
        break;
    }
}

/* ================= Drawing (RAM framebuffer only; I2C only in flush) ================= */

static const char *const WEEKDAY[8] = { "---", "MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN" };
static const char *const MONTH[13]  = { "---", "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                        "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };

//bell icon
static const uint8_t BELL[8] = { 0x18, 0x3C, 0x3C, 0x3C, 0x7E, 0xFF, 0x00, 0x18 };   /* 8x8 icon */

/* Top 16 rows = status bar: title left, optional tag right, line under it. */
static void draw_status(const char *title, const char *right)
{
    ssd1306_SetCursor(2, 2);
    ssd1306_WriteString((char *)title, Font_7x10, White);
    if (right != NULL) {
        ssd1306_SetCursor((uint8_t)(126 - 7 * strlen(right)), 2);
        ssd1306_WriteString((char *)right, Font_7x10, White);
    }
    ssd1306_Line(0, 15, 127, 15, White);
}

/* Big "AA:BB" in the middle band (16x26 font, x 24..103, y 19..44). */
static void draw_big_pair(uint8_t a, uint8_t b)
{
    char s[8];
    snprintf(s, sizeof s, "%02u:%02u", a, b);
    ssd1306_SetCursor(24, 19);
    ssd1306_WriteString(s, Font_16x26, White);
}

/* Small text right after the big digits (7x10 font). */
static void draw_suffix(const char *text)
{
    ssd1306_SetCursor(105, 34);
    ssd1306_WriteString((char *)text, Font_7x10, White);
}

/* Bottom line (11x18 font, y 46..63). */
static void draw_bottom(uint8_t x, const char *text)
{
    ssd1306_SetCursor(x, 46);
    ssd1306_WriteString((char *)text, Font_11x18, White);
}

/* Field highlight boxes, matching the positions above. */
static void highlight_hh(void) { ssd1306_InvertRectangle(23, 18, 56, 45); }
static void highlight_mm(void) { ssd1306_InvertRectangle(71, 18, 104, 45); }

static void draw_home(void)
{
    char s[20];
    if (s_have_time) {
        snprintf(s, sizeof s, "%s %02u %s",
                 WEEKDAY[s_now.weekday <= 7 ? s_now.weekday : 0], s_now.day,
                 MONTH[s_now.month <= 12 ? s_now.month : 0]);
    } else {
        snprintf(s, sizeof s, "--- -- ---");
    }
    draw_status(s, NULL);
    if (time_get_alarm().on) {
        ssd1306_DrawBitmap(116, 3, BELL, 8, 8, White);
    }

    draw_big_pair(s_now.hour, s_now.min);
    snprintf(s, sizeof s, ":%02u", s_now.sec);
    draw_suffix(s);

    if (s_bpm > 0) snprintf(s, sizeof s, "%3u bpm", s_bpm);
    else           snprintf(s, sizeof s, " -- bpm");
    draw_bottom(13, s);
}

static void draw_menu(void)
{
    draw_status("MENU", NULL);
    for (uint8_t i = 0; i < MENU_COUNT; i++) {
        uint8_t y = (uint8_t)(18 + i * 11);
        ssd1306_SetCursor(6, y);
        ssd1306_WriteString((char *)MENU_ITEMS[i], Font_7x10, White);
        if (i == s_cursor) {
            ssd1306_InvertRectangle(0, (uint8_t)(y - 1), 127, (uint8_t)(y + 9));
        }
    }
}

static void draw_stopwatch(void)
{
    char s[8];
    uint32_t ms = sw_elapsed_ms();
    if (ms > 5999990u) ms = 5999990u;         /* display limit 99:59.99 */

    draw_status("STOPWATCH", s_sw_running ? "RUN" : NULL);
    draw_big_pair((uint8_t)(ms / 60000u), (uint8_t)((ms / 1000u) % 60u));
    snprintf(s, sizeof s, ".%02lu", (unsigned long)((ms / 10u) % 100u));
    draw_suffix(s);

    ssd1306_SetCursor(2, 52);
    ssd1306_WriteString("UP:run  DN:reset", Font_7x10, White);
    s_sw_last_draw = xTaskGetTickCount();
}

static void draw_settime(void)
{
    char s[12];
    draw_status("SET TIME", "24H");
    draw_big_pair(s_edit.hour, s_edit.min);
    snprintf(s, sizeof s, "%02u/%02u/%02u", s_edit.day, s_edit.month, s_edit.year);
    draw_bottom(20, s);                       /* DD at x 20, MO at x 53, YY at x 86 */

    switch (s_field) {
    case 0: highlight_hh();                               break;
    case 1: highlight_mm();                               break;
    case 2: ssd1306_InvertRectangle(19, 46, 42, 63);     break;
    case 3: ssd1306_InvertRectangle(52, 46, 75, 63);     break;
    case 4: ssd1306_InvertRectangle(85, 46, 108, 63);    break;
    }
}

static void draw_alarm(void)
{
    const char *state = s_alarm_edit.on ? "ON" : "OFF";
    draw_status("ALARM", NULL);
    draw_big_pair(s_alarm_edit.hour, s_alarm_edit.min);
    draw_bottom(24, state);

    switch (s_field) {
    case 0: highlight_hh(); break;
    case 1: highlight_mm(); break;
    case 2: ssd1306_InvertRectangle(23, 46, (uint8_t)(24 + 11 * strlen(state)), 63); break;
    }
}

static void draw_ringing(void)
{
    draw_status("ALARM", NULL);
    draw_big_pair(s_now.hour, s_now.min);
    ssd1306_SetCursor(1, 52);
    ssd1306_WriteString("UP:snooze SEL:stop", Font_7x10, White);
    ssd1306_InvertRectangle(0, 0, 127, 63);   /* whole screen inverted = impossible to miss */
}

static void redraw(void)
{
    if (s_asleep) {
        return;                               /* display is off: no drawing, no I2C */
    }

    ssd1306_Fill(Black);

    if (s_ringing) {
        draw_ringing();
    } else {
        switch (s_screen) {
        case SCR_HOME:      draw_home();      break;
        case SCR_MENU:      draw_menu();      break;
        case SCR_STOPWATCH: draw_stopwatch(); break;
        case SCR_ALARM:     draw_alarm();     break;
        case SCR_SETTIME:   draw_settime();   break;
        }
    }

    i2c_bus_lock();                            /* the only I2C traffic: ~25 ms */
    ssd1306_UpdateScreen();					// new screen shown
    i2c_bus_check();                           /* bus fault -> recover, retry on next redraw */
    i2c_bus_unlock();
}

/* ================= Screen sleep ================= */

static void display_power(bool on)
{
    i2c_bus_lock();
    ssd1306_SetDisplayOn(on ? 1 : 0);          /* 0xAF / 0xAE: panel on/off, RAM kept */
    i2c_bus_unlock();
}

static void wake(void)
{
    s_asleep = false;
    display_power(true);
    redraw();                                  /* content may have changed while off */
}

/* ================= The task ================= */

static void handle_event(const UiEvent *ev)
{
    static const char *const NAMES[BTN_COUNT] = { "UP", "DOWN", "SELECT" };

    switch (ev->type) {
    case EV_BUTTON:
        if (ev->button >= BTN_COUNT) return;
        xTimerReset(s_sleep_timer, 0);         /* any press restarts the 15 s countdown */
        if (s_asleep) {
            wake();                            /* first press only wakes the screen */
            return;
        }
        char line[24];
        snprintf(line, sizeof line, "button %s\r\n", NAMES[ev->button]);
        log_print(line);
        handle_button((Button)ev->button);
        redraw();
        break;

    case EV_TIME:
        s_now = ev->time;
        s_have_time = true;
        if (s_ringing || s_screen == SCR_HOME) {
            redraw();                          /* no-op while asleep */
        }
        break;

    case EV_ALARM:
        s_ringing = ev->ringing;
        if (s_ringing && s_asleep) {
            wake();                            /* an alarm must be visible */
        } else {
            redraw();
        }
        if (!s_ringing) {
            xTimerReset(s_sleep_timer, 0);     /* sleep 15 s after it stops by itself */
        }
        break;

    case EV_BPM:
        if (ev->bpm != s_bpm) {
            s_bpm = ev->bpm;
            if (s_screen == SCR_HOME && !s_ringing) redraw();   /* no-op while asleep */
        }
        break;

    case EV_SLEEP:
        if (!s_ringing && !s_asleep) {         /* never blank a ringing alarm */
            s_asleep = true;
            display_power(false);
        }
        break;
    }
}

/* How long to block on the queue before the loop needs to run again. */
static TickType_t next_wait(void)
{
    if (s_held != BTN_COUNT)       return pdMS_TO_TICKS(REPEAT_RATE_MS);
    if (sw_visible_and_running())  return pdMS_TO_TICKS(SW_REFRESH_MS);
    return portMAX_DELAY;                       /* nothing time-driven: sleep until an event */
}

static void ui_task(void *arg)
{
    (void)arg;

    i2c_bus_lock();
    ssd1306_Init();    // address of oled  0x78 i have made the changes in @ssd1306_conf.h
    i2c_bus_unlock();

    redraw();
    xTimerStart(s_sleep_timer, 0);

    for (;;) {
        UiEvent event;
        if (xQueueReceive(event_data_queue, &event, next_wait()) == pdTRUE) {
            handle_event(&event);
        }

        /* Hold-to-repeat on edit screens. */
        if (s_held != BTN_COUNT) {
            if (!button_is_down(s_held) || !is_editing() || s_ringing || s_asleep) {
                s_held = BTN_COUNT;            /* released: stop repeating */
            } else if (xTaskGetTickCount() - s_held_since >= pdMS_TO_TICKS(REPEAT_DELAY_MS)) {
                edit_value(s_held == BTN_UP ? +1 : -1);
                redraw();
            }
        }

        /* Running stopwatch on screen: refresh every 100 ms. */
        if (sw_visible_and_running() &&
            xTaskGetTickCount() - s_sw_last_draw >= pdMS_TO_TICKS(SW_REFRESH_MS)) {
            redraw();
        }


        // used for finding free space in task space

        UBaseType_t freeW = uxTaskGetStackHighWaterMark(NULL);
        char line[40];
        snprintf(line, sizeof line, "ui stack used %lu/768 free %lu\r\n",
                 (unsigned long)(256 - freeW), (unsigned long)freeW);
        log_print(line);

    }
}

//init ui task, create ui task , queue
void ui_task_start(void)
{
	//i still have to test max size of queue
    event_data_queue = xQueueCreate(8, sizeof(UiEvent));
    vTraceSetQueueName(event_data_queue, "UiQueue");
    configASSERT(event_data_queue != NULL);

    //for making the screen of
    s_sleep_timer = xTimerCreate("sleep", pdMS_TO_TICKS(SLEEP_AFTER_MS), pdFALSE, NULL, sleep_cb);
    configASSERT(s_sleep_timer != NULL);

    BaseType_t ok = xTaskCreate(ui_task, "UI", 206, NULL, tskIDLE_PRIORITY + 1, NULL);
    configASSERT(ok == pdPASS);
}
