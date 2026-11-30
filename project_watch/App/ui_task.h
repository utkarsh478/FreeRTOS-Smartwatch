#ifndef UI_TASK_H
#define UI_TASK_H

#include <stdbool.h>
#include <stdint.h>
#include "FreeRTOS.h"
#include "time_task.h"


// address of oled  0x78 i have made the changes in @ssd1306_conf.h

//fsm for button it can have 3 states up, down or select.
// button count is for knowing that current pointer is which option on menu(4).
typedef enum {
    BTN_UP = 0,
    BTN_DOWN,
    BTN_SELECT,
    BTN_COUNT
} Button;

//Creates the UI queue and UITask.
void ui_task_start(void);

/* Everything UITask shows arrives through its queue. None of these block. */
void ui_post_button_from_isr(Button b, BaseType_t *woken);   /* from EXTI interrupt */
void ui_post_time(const WatchTime *t);                       /* from TimeTask, 1 Hz  */
void ui_post_alarm(bool ringing);                            /* from TimeTask / buzzer */
void ui_post_bpm(uint16_t bpm);                              /* from SensorTask, 0 = "--" */

#endif
