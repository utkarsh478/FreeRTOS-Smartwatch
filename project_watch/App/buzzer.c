#include "buzzer.h"

#include <stdbool.h>

#include "main.h"
#include "FreeRTOS.h"
#include "timers.h"
#include "ui_task.h"

#define BUZZER_PORT  GPIOA
#define BUZZER_PIN   GPIO_PIN_6

#define BEEP_MS      500u    //every 500u
#define RING_LIMIT   (60000u / BEEP_MS)       //auto-stop after 60 s

static TimerHandle_t s_pattern;
static uint32_t      s_steps;


//pin set or reset(D11)
static void sound(bool on)
{
    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

//Timer task every 500 ms while ringing.
static void pattern_cb(TimerHandle_t t)
{
    s_steps++;
    if (s_steps >= RING_LIMIT) {
        xTimerStop(t, 0);
        sound(false);
        ui_post_alarm(false);                 /* tell the UI to close the ringing screen */
        return;
    }
    sound((s_steps & 1u) == 0u);              /* even step = on, odd = off */
}

//init the buzzer
void buzzer_init(void)
{
    sound(false);
    s_pattern = xTimerCreate("beep", pdMS_TO_TICKS(BEEP_MS), pdTRUE, NULL, pattern_cb);
    configASSERT(s_pattern != NULL);
}


//buzzer on
void buzzer_ring_start(void)
{
    s_steps = 0;
    sound(true);
    xTimerReset(s_pattern, 0);
}

//buzzer stop
void buzzer_ring_stop(void)
{
    xTimerStop(s_pattern, 0);
    sound(false);
}
