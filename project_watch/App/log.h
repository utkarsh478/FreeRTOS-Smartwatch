#ifndef LOG_H
#define LOG_H

/*
 * log_printf() - printf to the ST-LINK virtual COM port (USART2, 115200).
 */

void log_init(void);
void log_print(const char *msg);
#endif
