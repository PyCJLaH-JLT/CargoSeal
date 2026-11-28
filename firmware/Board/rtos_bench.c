#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "integer_format.h"
#include "diagnostics.h"
#include "rtos_support.h"
#include <stdarg.h>
extern UART_HandleTypeDef huart2;
static TaskHandle_t coordinator,high_task,medium_task,low_task;
static StaticTask_t controls[4];
static StackType_t coordinator_stack[384],high_stack[192],medium_stack[128],low_stack[192];
static StaticSemaphore_t mutex_control,binary_control;
static SemaphoreHandle_t mutex,binary,resource;
static StaticQueue_t queue_control;
static uint8_t queue_bytes[4*sizeof(uint32_t)];
static QueueHandle_t queue;
static volatile unsigned mode,held,high_done,medium_done,low_done;
static volatile uint32_t high_wait,low_count;
static volatile uint32_t released_at;
static volatile unsigned overflow_completed;
static volatile unsigned isr_armed;
void cs_bench_tick(void)
{
    if(isr_armed){
        isr_armed=0;released_at=HAL_GetTick();GPIOA->BSRR=1UL<<11;
        BaseType_t woken=pdFALSE;vTaskNotifyGiveFromISR(high_task,&woken);portYIELD_FROM_ISR(woken);
    }
}
static void print(const char *fmt,...)
{
    char line[240];va_list args;va_start(args,fmt);
    int n=cs_vformat(line,sizeof line,fmt,args);va_end(args);
    if(n>0 && (unsigned)n<sizeof line)(void)HAL_UART_Transmit(&huart2,(uint8_t *)line,(uint16_t)n,1000);
}
static void busy(uint32_t ms)
{ uint32_t start=HAL_GetTick();while((uint32_t)(HAL_GetTick()-start)<ms)__asm volatile("nop"); }
static void high(void *arg)
{
    (void)arg;
    for(;;){
        (void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if(mode==0 || mode==3){GPIOA->BSRR=1UL<<27;high_wait=HAL_GetTick()-released_at;}
        else if(mode==1){
            GPIOA->BSRR=1UL<<11;
            uint32_t start=HAL_GetTick();
            configASSERT(xSemaphoreTake(resource,pdMS_TO_TICKS(200))==pdTRUE);
            high_wait=HAL_GetTick()-start;GPIOA->BSRR=1UL<<27;
            xSemaphoreGive(resource);
        }else if(mode==2){GPIOA->BSRR=1UL<<11;busy(100);GPIOA->BSRR=1UL<<27;}
        high_done=1;xTaskNotifyGive(coordinator);
    }
}
static void medium(void *arg)
{
    (void)arg;
    for(;;){(void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);busy(30);medium_done=1;}
}
static void low(void *arg)
{
    (void)arg;
    for(;;){
        (void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if(mode==0){
            released_at=HAL_GetTick();GPIOA->BSRR=1UL<<11;
            xTaskNotifyGive(high_task);
        }else if(mode==1){
            configASSERT(xSemaphoreTake(resource,0)==pdTRUE);
            held=1;xTaskNotifyGive(coordinator);
            GPIOA->BSRR=1UL<<12;busy(20);GPIOA->BSRR=1UL<<28;
            xSemaphoreGive(resource);
        }else if(mode==2){
            uint32_t start=HAL_GetTick();
            while(HAL_GetTick()-start<100){++low_count;vTaskDelay(1);}
        }
        low_done=1;
    }
}
static void wait_high(void)
{
    uint32_t start=HAL_GetTick();
    while(!high_done && HAL_GetTick()-start<1000)(void)ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(20));
    configASSERT(high_done);
}
static uint32_t idle_runtime(void)
{
    TaskStatus_t tasks[5];uint32_t total;
    UBaseType_t n=uxTaskGetSystemState(tasks,5,&total);
    for(UBaseType_t i=0;i<n;++i)if(tasks[i].uxBasePriority==0)return tasks[i].ulRunTimeCounter;
    return 0;
}
__attribute__((noinline)) static void overflow(void)
{
    volatile uint8_t bytes[512];
    for(unsigned i=0;i<sizeof bytes;++i)bytes[i]=(uint8_t)i;
    vTaskDelay(1);
    overflow_completed=bytes[511]+1U;
}
static void overflow_task(void *arg)
{
    (void)arg;overflow();
    if(CS_BENCH==5)print("STACK_ADEQUATE free_bytes=%u allocated_bytes=1536 survived=%u\r\n",
        (unsigned)uxTaskGetStackHighWaterMark(NULL)*4U,overflow_completed);
    for(;;){print("STACK_OFF survived=%u\r\n",overflow_completed);vTaskDelay(pdMS_TO_TICKS(1000));}
}

#ifndef CS_BUILD_ID
#define CS_BUILD_ID "unversioned"
#endif
static void run(void *arg)
{
    (void)arg;vTaskDelay(pdMS_TO_TICKS(100));
    print("BOOT CargoSeal_OS build=%s\r\n",CS_BUILD_ID);
    print("BENCH START tick_hz=%u mode=%u\r\n",(unsigned)configTICK_RATE_HZ,(unsigned)CS_BENCH);
    if(CS_BENCH==4){
        print("HEAP before=%u request_task_stack_bytes=1024\r\n",(unsigned)xPortGetFreeHeapSize());
        (void)xTaskCreate(high,"heap",256,NULL,2,NULL);
        cs_rtos_fatal("heap_unexpected_success");
    }
    if(CS_BENCH==2 || CS_BENCH==3 || CS_BENCH==5){
        static StaticTask_t small_control;
        /* Guard is separate owned scratch, so the deliberate underflow cannot corrupt other task stacks. */
        static StackType_t scratch[CS_BENCH==5?512:192];
        configASSERT(xTaskCreateStatic(overflow_task,"small",CS_BENCH==5?384:64,NULL,3,scratch+128,&small_control));
        vTaskSuspend(NULL);
    }
    mode=0;
    for(unsigned i=0;i<32;++i){
        high_done=low_done=0;xTaskNotifyGive(low_task);wait_high();
        print("SWITCH i=%u wait_ms=%lu\r\n",i,(unsigned long)high_wait);
    }
    mode=3;
    for(unsigned i=0;i<32;++i){
        high_done=0;isr_armed=1;wait_high();
        print("ISR_SWITCH i=%u wait_ms=%lu\r\n",i,(unsigned long)high_wait);
    }
    for(unsigned kind=0;kind<2;++kind){
        resource=kind?binary:mutex;mode=1;
        for(unsigned i=0;i<30;++i){
            held=high_done=medium_done=low_done=0;
            xTaskNotifyGive(low_task);
            while(!held)(void)ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(20));
            xTaskNotifyGive(high_task);xTaskNotifyGive(medium_task);
            wait_high();
            while(!medium_done || !low_done)vTaskDelay(1);
            print("INVERSION binary=%u i=%u wait_ms=%lu\r\n",kind,i,(unsigned long)high_wait);
        }
    }
    mode=2;high_done=low_done=0;low_count=0;
    uint32_t idle_before=idle_runtime();
    xTaskNotifyGive(low_task);xTaskNotifyGive(high_task);wait_high();
    uint32_t during=low_count,idle_after=idle_runtime();
    while(!low_done)vTaskDelay(1);
    print("STARVE lower_during=%lu idle_delta_ms=%lu lower_recovery=%lu\r\n",
        (unsigned long)during,(unsigned long)(idle_after-idle_before),(unsigned long)low_count);
    unsigned sent=0,dropped=0,received=0;uint32_t value=0;
    for(unsigned i=0;i<64;++i){if(xQueueSend(queue,&i,0)==pdTRUE)++sent;else ++dropped;}
    while(xQueueReceive(queue,&value,0)==pdTRUE)++received;
    print("QUEUE attempts=64 sent=%u dropped=%u received=%u timeout_ticks=0\r\n",sent,dropped,received);
    print("STACK coordinator_free=%u high_free=%u medium_free=%u low_free=%u msp_used=%u heap_free=%u heap_min=%u\r\n",
        (unsigned)uxTaskGetStackHighWaterMark(coordinator)*4U,
        (unsigned)uxTaskGetStackHighWaterMark(high_task)*4U,
        (unsigned)uxTaskGetStackHighWaterMark(medium_task)*4U,
        (unsigned)uxTaskGetStackHighWaterMark(low_task)*4U,cs_stack_used(),
        (unsigned)xPortGetFreeHeapSize(),(unsigned)xPortGetMinimumEverFreeHeapSize());
    print("BENCH COMPLETE t_ms=%lu\r\n",(unsigned long)HAL_GetTick());
    for(;;)vTaskDelay(pdMS_TO_TICKS(1000));
}
void cs_bench_start(void)
{
    cs_perf_init();
    GPIO_InitTypeDef pins={0};pins.Pin=GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11|GPIO_PIN_12;
    pins.Mode=GPIO_MODE_OUTPUT_PP;pins.Pull=GPIO_NOPULL;pins.Speed=GPIO_SPEED_FREQ_HIGH;HAL_GPIO_Init(GPIOA,&pins);
    mutex=xSemaphoreCreateMutexStatic(&mutex_control);
    binary=xSemaphoreCreateBinaryStatic(&binary_control);xSemaphoreGive(binary);
    queue=xQueueCreateStatic(4,sizeof(uint32_t),queue_bytes,&queue_control);
    configASSERT(mutex && binary && queue);
    coordinator=xTaskCreateStatic(run,"control",384,NULL,4,coordinator_stack,&controls[0]);
    high_task=xTaskCreateStatic(high,"high",192,NULL,3,high_stack,&controls[1]);
    medium_task=xTaskCreateStatic(medium,"medium",128,NULL,2,medium_stack,&controls[2]);
    low_task=xTaskCreateStatic(low,"low",192,NULL,1,low_stack,&controls[3]);
    configASSERT(coordinator && high_task && medium_task && low_task);
    vTaskStartScheduler();cs_rtos_fatal("scheduler");
}
