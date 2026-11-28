#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "Policy/container.h"
typedef struct { cs_event value; bool alarm; } delivery;
const char measured_StaticTask_t[sizeof(StaticTask_t)]={0};
const char measured_StaticQueue_t[sizeof(StaticQueue_t)]={0};
const char measured_delivery[sizeof(delivery)]={0};
