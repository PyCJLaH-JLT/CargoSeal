#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "rtos_support.h"
#include "integer_format.h"
#include <string.h>
extern UART_HandleTypeDef huart2;
extern void xPortSysTickHandler(void);
volatile unsigned cs_scheduler_running;
static volatile uint32_t switches, uart_ore, uart_other;
static TaskStatus_t tasks[3];
static StaticTask_t idle_control;
static StackType_t idle_stack[configMINIMAL_STACK_SIZE];
void vApplicationGetIdleTaskMemory(StaticTask_t **control,StackType_t **stack,uint32_t *words)
{ *control=&idle_control;*stack=idle_stack;*words=configMINIMAL_STACK_SIZE; }
static unsigned task_count, task_row;
static uint32_t runtime_total, delivery_drops;

/* HAL remains at 1 kHz. OS ticks are a divisor, including the 100-Hz test.
 * The ARM_CM0 port permits this weak timer-setup override. No DWT is used. */
void vPortSetupTimerInterrupt(void) { cs_scheduler_running=1; }
void cs_systick(void)
{
    static unsigned divider;
    GPIOA->BSRR=1UL<<9;
    HAL_IncTick();
    if(cs_scheduler_running && ++divider >= 1000U/configTICK_RATE_HZ){
        divider=0;xPortSysTickHandler();
    }
#ifdef CS_BENCH
    extern void cs_bench_tick(void);
    if(cs_scheduler_running)cs_bench_tick();
#endif
    GPIOA->BSRR=1UL<<25;
}
unsigned long cs_runtime_counter(void) { return HAL_GetTick(); }
void cs_switch_in(void *task)
{
    (void)task;
    ++switches;
    /* Toggle identifies every switch; task body pins show overlap/preemption. */
    GPIOA->ODR^=1UL<<10;
}
void cs_uart_errors(uint32_t errors)
{
    if(errors & HAL_UART_ERROR_ORE)++uart_ore;
    if(errors & ~HAL_UART_ERROR_ORE)++uart_other;
}
void cs_rtos_fatal(const char *reason)
{
    __disable_irq();
    const char prefix[]="FATAL ";
    (void)HAL_UART_Transmit(&huart2,(uint8_t *)prefix,sizeof(prefix)-1,100);
    (void)HAL_UART_Transmit(&huart2,(uint8_t *)reason,(uint16_t)strlen(reason),100);
    (void)HAL_UART_Transmit(&huart2,(uint8_t *)"\r\n",2,100);
    for(;;){}
}
void vApplicationStackOverflowHook(TaskHandle_t task,char *name)
{ (void)task;(void)name;cs_rtos_fatal("stack_overflow"); }
void vApplicationMallocFailedHook(void) { cs_rtos_fatal("malloc_failed"); }
void cs_rtos_report(uint32_t dropped)
{
    task_count=(unsigned)uxTaskGetSystemState(tasks,3,&runtime_total);
    task_row=0;delivery_drops=dropped;
}
int cs_rtos_report_step(void)
{
    char line[240];
    if(task_row<task_count){
        TaskStatus_t *t=&tasks[task_row++];
        (void)cs_format(line,sizeof line,"TASK name=%s priority=%u runtime_ms=%lu total_ms=%lu stack_free_min_bytes=%u state=%u\r\n",
            t->pcTaskName,(unsigned)t->uxCurrentPriority,(unsigned long)t->ulRunTimeCounter,
            (unsigned long)runtime_total,(unsigned)t->usStackHighWaterMark*4U,(unsigned)t->eCurrentState);
    }else if(task_row==task_count && task_count){
        ++task_row;
        (void)cs_format(line,sizeof line,"RTOS tick_hz=%u heap_total=%u heap_free=%u heap_min=%u switches=%lu event_dropped=%lu uart_ore=%lu uart_other=%lu runtime_resolution_us=1000\r\n",
            (unsigned)configTICK_RATE_HZ,0U,0U,0U,
            (unsigned long)switches,(unsigned long)delivery_drops,(unsigned long)uart_ore,(unsigned long)uart_other);
    }else return 0;
    cs_rtos_line(line);return 1;
}
