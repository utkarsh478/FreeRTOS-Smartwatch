#include "log.h"

#include <stdio.h>
#include<string.h>

#include "main.h"
#include "FreeRTOS.h"
#include "semphr.h"

extern UART_HandleTypeDef huart2;

static SemaphoreHandle_t s_uart_mutex;

//creating mutex of uart to send over.

void log_init(void)
{
    s_uart_mutex = xSemaphoreCreateMutex();
    configASSERT(s_uart_mutex != NULL);
}

void log_print(const char *msg)
{
    size_t n = strlen(msg);
    if (n == 0) {
        return;
    }

    xSemaphoreTake(s_uart_mutex, portMAX_DELAY);
    HAL_UART_Transmit(&huart2, (uint8_t *)msg, (uint16_t)n, 100);
    xSemaphoreGive(s_uart_mutex);
}
