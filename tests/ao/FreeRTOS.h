#pragma once
#include <stddef.h>
#include <stdint.h>
typedef unsigned UBaseType_t;
typedef int BaseType_t;
typedef uint32_t StackType_t;
typedef StackType_t portSTACK_TYPE;
typedef uint32_t TickType_t;
typedef struct {void *pxDummy1;} StaticTask_t;
typedef StaticTask_t *TaskHandle_t;
typedef struct {unsigned uxDummy4[3];void *storage;unsigned head,tail;} StaticQueue_t;
typedef StaticQueue_t *QueueHandle_t;
#define configMAX_PRIORITIES 5
#define configTICK_RATE_HZ 1000
#define configSUPPORT_STATIC_ALLOCATION 1
#define configUSE_TICK_HOOK 1
#define configCHECK_FOR_STACK_OVERFLOW 2
#define pdPASS 1
#define pdFALSE 0
#define tskIDLE_PRIORITY 0
#define portMAX_DELAY 0xffffffffU
#define taskENTER_CRITICAL() ((void)0)
#define taskEXIT_CRITICAL() ((void)0)
#define taskDISABLE_INTERRUPTS() ((void)0)
#define taskENABLE_INTERRUPTS() ((void)0)
#define portSET_INTERRUPT_MASK_FROM_ISR() 0
#define portCLEAR_INTERRUPT_MASK_FROM_ISR(x) ((void)(x))
#define portYIELD_FROM_ISR(x) ((void)(x))
QueueHandle_t xQueueCreateStatic(unsigned,unsigned,uint8_t *,StaticQueue_t *);
int xQueueSendToBack(QueueHandle_t,const void *,unsigned);
int xQueueSendToFront(QueueHandle_t,const void *,unsigned);
int xQueueSendToBackFromISR(QueueHandle_t,const void *,int *);
int xQueueReceive(QueueHandle_t,void *,unsigned);
void vTaskSuspendAll(void);
int xTaskResumeAll(void);
void vTaskStartScheduler(void);
TaskHandle_t xTaskCreateStatic(void (*)(void *),const char *,unsigned,void *,unsigned,StackType_t *,StaticTask_t *);
