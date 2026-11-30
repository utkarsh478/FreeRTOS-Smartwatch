#ifndef TIME_TASK_H
#define TIME_TASK_H

#include <stdbool.h>
#include <stdint.h>

/* Written to RTC backup register 0 once the user has set the time.
 * MX_RTC_Init() checks it so a reset does not overwrite the running clock. */
#define TIME_SET_MAGIC  0x32F2u


//Time and Date
typedef struct {
    uint8_t hour, min, sec;      /* 24 h */
    uint8_t day, month, year;    /* year = 0..99 -> 2000..2099 */
    uint8_t weekday;             /* 1 = Monday ... 7 = Sunday (RTC convention) */
} WatchTime;

//Alarm time
typedef struct {
    uint8_t hour, min;			//every day
    bool    on;					// on / off
} AlarmSetting;

/* TimeTask is the only code that touches the RTC. Other tasks send it requests. */
void time_task_start(void);

void time_request_set(const WatchTime *t);        /* from UITask: write time + date */
void time_request_alarm(const AlarmSetting *a);   /* from UITask: write Alarm A     */
void time_request_snooze(void);                    /* from UITask: ring again in 5 min */

/* Safe from any task: reads the alarm saved in backup register 1. */
AlarmSetting time_get_alarm(void);

#endif
