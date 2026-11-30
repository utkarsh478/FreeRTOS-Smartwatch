#ifndef SENSOR_TASK_H
#define SENSOR_TASK_H

#include "FreeRTOS.h"

/* SensorTask, priority 3 (highest): reads the MAX30100 and computes BPM. */
void sensor_task_start(void);


#endif
