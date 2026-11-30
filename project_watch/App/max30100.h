#ifndef MAX30100_H
#define MAX30100_H

#include <stdbool.h>
#include <stdint.h>

#define MAX30100_FIFO_DEPTH  16u

/* IR LED current, register LED_CONFIG low nibble:
 * 0x3 = 11 mA, 0x4 = 14.2, 0x5 = 17.4, 0x6 = 20.8, 0x7 = 24, 0x8 = 27.1 mA.
 * Raise it if the "ir" value with a finger is low; lower it if it sits near 65535 (saturated). */
#define MAX30100_IR_CURRENT  0x8u

/* Reset, check the part ID (0x11) and configure:
 * heart-rate mode (IR LED only), 100 samples/s, 1600 us pulses (16-bit), interrupts off.
 * Uses vTaskDelay: call from a task. Returns false if the sensor does not answer. */
bool max30100_init(void);

/* Reads every waiting sample (up to `max`) into ir[], returns how many.
 * *lost = samples the sensor dropped because the FIFO was full (deadline missed). */
uint8_t max30100_read_ir(uint32_t *ir, uint8_t max, uint8_t *lost);

#endif
