#include "time_task.h"

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"
#include "ui_task.h"
#include "buzzer.h"
#include "log.h"

extern RTC_HandleTypeDef hrtc;                 /* created by CubeMX in main.c */

#define SNOOZE_MS   (5u * 60u * 1000u)

/* ---------- TimeTask inbox: interrupts and UITask both post here ---------- */

typedef enum { TM_TICK, TM_ALARM, TM_SET_TIME, TM_SET_ALARM } TimeMsgType;

typedef struct {
    TimeMsgType  type;
    WatchTime    time;       /* TM_SET_TIME  */
    AlarmSetting alarm;      /* TM_SET_ALARM */
} TimeMsg;

static QueueHandle_t s_inbox;
static TimerHandle_t s_snooze;

static void post_from_isr(TimeMsgType type)
{
    TimeMsg m = { .type = type };
    BaseType_t woken = pdFALSE;
    xQueueSendFromISR(s_inbox, &m, &woken);
    portYIELD_FROM_ISR(woken);
}

/* RTC wake-up timer: fires once per second (configured below). */
void HAL_RTCEx_WakeUpTimerEventCallback(RTC_HandleTypeDef *h)
{
    (void)h;
    post_from_isr(TM_TICK);
}

/* RTC Alarm A: fires when HH:MM:00 matches. */
void HAL_RTC_AlarmAEventCallback(RTC_HandleTypeDef *h)
{
    (void)h;
    post_from_isr(TM_ALARM);
}

/* Snooze expired: treat it exactly like the real alarm. Runs in the timer task. */
static void snooze_cb(TimerHandle_t t)
{
    (void)t;
    TimeMsg m = { .type = TM_ALARM };
    xQueueSend(s_inbox, &m, 0);
}

void time_request_set(const WatchTime *t)
{
    TimeMsg m = { .type = TM_SET_TIME, .time = *t };
    xQueueSend(s_inbox, &m, portMAX_DELAY);
}

void time_request_alarm(const AlarmSetting *a)
{
    TimeMsg m = { .type = TM_SET_ALARM, .alarm = *a };
    xQueueSend(s_inbox, &m, portMAX_DELAY);
}

void time_request_snooze(void)
{
    xTimerStart(s_snooze, 0);
}

/* ---------- Alarm setting kept in backup register 1 (survives reset) ---------- */

/*bit 16      bits 15..8   bits 7..0
  on    |     hour     |   min
*/

//get data back from the backup register
AlarmSetting time_get_alarm(void)
{
    uint32_t v = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR1);   //DR1 is for alarm
    AlarmSetting a = {
        .on   = (v >> 16) & 1u,					//
        .hour = (uint8_t)((v >> 8) % 24u),
        .min  = (uint8_t)(v % 60u),
    };
    return a;
}

//saves to the backup register
static void save_alarm(const AlarmSetting *a)
{
    HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1,
                        ((uint32_t)a->on << 16) | ((uint32_t)a->hour << 8) | a->min);
}

/* ---------- RTC access (only ever called from TimeTask) ---------- */

/* Day of week for 2000..2099. Sakamoto's method; returns 1 = Monday ... 7 = Sunday. */
static uint8_t weekday_of(uint8_t day, uint8_t month, uint8_t yy)
{
    static const uint8_t t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    unsigned y = 2000u + yy;
    if (month < 3) y -= 1u;
    unsigned d = (y + y / 4 - y / 100 + y / 400 + t[month - 1] + day) % 7u;   /* 0 = Sunday */
    return (uint8_t)(d == 0 ? 7 : d);
}

static void read_rtc(WatchTime *w)
{
    RTC_TimeTypeDef t;
    RTC_DateTypeDef d;
    HAL_RTC_GetTime(&hrtc, &t, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, &d, RTC_FORMAT_BIN);   /* MUST follow GetTime: unlocks the shadow registers */

    w->hour = t.Hours;  w->min = t.Minutes;  w->sec = t.Seconds;
    w->day  = d.Date;   w->month = d.Month;  w->year = d.Year;  w->weekday = d.WeekDay;
}

static void write_rtc(const WatchTime *w)
{
    RTC_TimeTypeDef t = {0};
    RTC_DateTypeDef d = {0};

    t.Hours = w->hour;  t.Minutes = w->min;  t.Seconds = 0;
    t.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
    t.StoreOperation = RTC_STOREOPERATION_RESET;

    d.Date = w->day;  d.Month = w->month;  d.Year = w->year;
    d.WeekDay = weekday_of(w->day, w->month, w->year);   /* the RTC cannot work this out */

    HAL_RTC_SetTime(&hrtc, &t, RTC_FORMAT_BIN);
    HAL_RTC_SetDate(&hrtc, &d, RTC_FORMAT_BIN);
    HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, TIME_SET_MAGIC);   //DR0 for date and time
}

static void apply_alarm(const AlarmSetting *a)
{
    HAL_RTC_DeactivateAlarm(&hrtc, RTC_ALARM_A);
    if (a->on) {
        RTC_AlarmTypeDef al = {0};
        al.AlarmTime.Hours   = a->hour;
        al.AlarmTime.Minutes = a->min;
        al.AlarmTime.Seconds = 0;
        al.AlarmMask          = RTC_ALARMMASK_DATEWEEKDAY;     /* ignore the date: every day */
        al.AlarmSubSecondMask = RTC_ALARMSUBSECONDMASK_ALL;
        al.AlarmDateWeekDaySel = RTC_ALARMDATEWEEKDAYSEL_DATE;
        al.AlarmDateWeekDay   = 1;
        al.Alarm              = RTC_ALARM_A;
        HAL_RTC_SetAlarm_IT(&hrtc, &al, RTC_FORMAT_BIN);
    }
}

/* ---------- The task ---------- */

static void time_task(void *arg)
{
    (void)arg;
    WatchTime now;

    /* 1 Hz interrupt straight from the RTC's 1 Hz clock (ck_spre).
     * Set here, not only in CubeMX, because MX_RTC_Init() returns early once the time is set. */
    HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, 0, RTC_WAKEUPCLOCK_CK_SPRE_16BITS);

    /* overriding CubeMX's default alarm*/
    AlarmSetting al = time_get_alarm();
    apply_alarm(&al); //set alarm

    read_rtc(&now);	// current value of rtc read
    ui_post_time(&now);		//send the current value to ui_task

    char line[64];
    snprintf(line, sizeof line,
                        "RTC %02u:%02u:%02u  %02u/%02u/20%02u  alarm %s %02u:%02u\r\n",
                        (unsigned)now.hour, (unsigned)now.min, (unsigned)now.sec,
                        (unsigned)now.day,  (unsigned)now.month, (unsigned)now.year,
                        al.on ? "ON" : "OFF",
                        (unsigned)al.hour, (unsigned)al.min);

    log_print(line);

    for (;;) {
        TimeMsg m;
        xQueueReceive(s_inbox, &m, portMAX_DELAY);

        switch (m.type) {
        //read and write it on OLED
        case TM_TICK:
            read_rtc(&now);
            ui_post_time(&now);
            break;
        //Alarm goes on put it on OLED
        case TM_ALARM:
            log_print("ALARM\r\n");
            buzzer_ring_start();
            ui_post_alarm(true);
            break;
        //Write it to the rtc(new_time) and put it on OLED
        case TM_SET_TIME:
            write_rtc(&m.time);
            read_rtc(&now);
            ui_post_time(&now);

            snprintf(line, sizeof(line),"time set %02u:%02u %02u/%02u/%02u\r\n",
                    now.hour, now.min, now.day, now.month, now.year);
            log_print(line);
            break;

        //Set the alarm
        case TM_SET_ALARM:
            save_alarm(&m.alarm); //save in DR1
            apply_alarm(&m.alarm);

            snprintf(line, sizeof(line),"alarm %s %02u:%02u\r\n",
                       m.alarm.on ? "ON" : "OFF", m.alarm.hour, m.alarm.min);
            log_print(line);

            break;

        }

// used for finding free space in task space

        UBaseType_t freeW1 = uxTaskGetStackHighWaterMark(NULL);
        char line[40];
        snprintf(line, sizeof line, "time stack used %lu/512 free %lu\r\n",
                             (unsigned long)(256 - freeW1), (unsigned long)freeW1);
        log_print(line);


    }

}

void time_task_start(void)
{
	//tranfer time data
    s_inbox = xQueueCreate(8, sizeof(TimeMsg));
    configASSERT(s_inbox != NULL);

    s_snooze = xTimerCreate("snooze", pdMS_TO_TICKS(SNOOZE_MS), pdFALSE, NULL, snooze_cb);
    configASSERT(s_snooze != NULL);


    BaseType_t ok = xTaskCreate(time_task, "Time", 206, NULL, tskIDLE_PRIORITY + 2, NULL);
    configASSERT(ok == pdPASS);
}
