/*
 *
 * buttons (PA0, PA1, PA4) and the MAX30102 INT pin (PB5).
 *
 * Buttons: PA0 = Up, PA1 = Down, PA4 = Select
 * internal pull-up, so a press pulls the pin LOW.

 */
#include "exti.h"

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "sensor_task.h"

#define DEBOUNCE_MS  130u

static const uint16_t BUTTON_PIN[BTN_COUNT] = { GPIO_PIN_0, GPIO_PIN_1, GPIO_PIN_4 };

bool button_is_down(Button b)
{
    return HAL_GPIO_ReadPin(GPIOA, BUTTON_PIN[b]) == GPIO_PIN_RESET;
}

void HAL_GPIO_EXTI_Callback(uint16_t pin)
{

    Button b;
    switch (pin) {
    case GPIO_PIN_0: b = BTN_UP;     break;
    case GPIO_PIN_1: b = BTN_DOWN;   break;
    case GPIO_PIN_4: b = BTN_SELECT; break;
    default:         return;
    }


    static TickType_t last_edge[BTN_COUNT];
    TickType_t now   = xTaskGetTickCountFromISR();
    TickType_t quiet = now - last_edge[b];
    last_edge[b] = now;

    if (quiet < pdMS_TO_TICKS(DEBOUNCE_MS)) {
        return;                                        /* bounce */
    }
    if (!button_is_down(b)) {
        return;                                        /* pin HIGH = this was the release */
    }

    BaseType_t woken = pdFALSE;
    ui_post_button_from_isr(b, &woken);
    portYIELD_FROM_ISR(woken);     /* if UITask was woken, switch to it as this ISR exits */
}
