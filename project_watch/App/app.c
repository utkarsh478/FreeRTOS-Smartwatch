#include "app.h"

#include "main.h"
#include "log.h"
#include "i2c_bus.h"
#include "buzzer.h"
#include "ui_task.h"
#include "time_task.h"
#include "sensor_task.h"

void app_init(void)
{
    /* Cortex-M4 cycle counter: 84 counts = 1 us. Used to time real work. */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;

    /* Mutexes and timers before tasks: tasks may use them the moment they run. */
    log_init();
    i2c_bus_init();
    buzzer_init();

    ui_task_start();      /* priority 1 */
    time_task_start();    /* priority 2 */
    sensor_task_start();  /* priority 3 */
}
