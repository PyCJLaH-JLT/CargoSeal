#ifndef CS_RTOS_SUPPORT_H
#define CS_RTOS_SUPPORT_H
#include <stdint.h>
extern volatile unsigned cs_scheduler_running;
void cs_rtos_start(void);
void cs_rtos_fatal(const char *reason);
void cs_rtos_report(uint32_t dropped);
int cs_rtos_report_step(void);
void cs_rtos_line(const char *line);
void cs_uart_errors(uint32_t errors);
#endif
