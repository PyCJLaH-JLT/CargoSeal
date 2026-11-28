#include "app.h"
#include "main.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "rtos_support.h"

static unsigned now, irq_enabled, names, uart_bytes;
static bool pir, tx_pending, stuck, nack, bright, impact, motion;
static uint8_t *rx_ptr;
static char uart[150000];
FakeADC fake_adc;
FakeBus bus;
FakeFlash flash;
UART_HandleTypeDef huart2;
static unsigned bus_phase, raw_index, write_index;
static uint8_t reg;
static unsigned dispatches[4], max_depth[4];

void cs_rtos_fatal(const char *s) {
    fprintf(stderr, "FATAL %s\n", s);
    fflush(stderr);
    exit(77);
}
void cs_uart_errors(uint32_t errors) { (void)errors; }
void cs_perf_init(void) {}
uint32_t cs_perf_now(void) { return now * 1000; }
void cs_probe(unsigned pin, bool on) {
    (void)pin;
    (void)on;
}
unsigned cs_stack_used(void) { return 0; }
unsigned cs_heap_peak(void) { return 0; }
void cs_rtos_report(uint32_t lost) { (void)lost; }
int cs_rtos_report_step(void) { return 0; }
QueueHandle_t xQueueCreateStatic(unsigned n, unsigned size, uint8_t *data, StaticQueue_t *q) {
    assert(size == sizeof(void *));
    q->uxDummy4[1] = n;
    q->storage = data;
    return q;
}
int xQueueSendToBack(QueueHandle_t q, const void *e, unsigned t) {
    (void)t;
    if (q->uxDummy4[0] == q->uxDummy4[1])
        return 0;
    memcpy((char *)q->storage + q->head * sizeof(void *), e, sizeof(void *));
    q->head = (q->head + 1) % q->uxDummy4[1];
    ++q->uxDummy4[0];
    observe_queue(q, q->uxDummy4[0]);
    return 1;
}
int xQueueSendToFront(QueueHandle_t q, const void *e, unsigned t) {
    (void)t;
    if (q->uxDummy4[0] == q->uxDummy4[1])
        return 0;
    q->tail = (q->tail + q->uxDummy4[1] - 1) % q->uxDummy4[1];
    memcpy((char *)q->storage + q->tail * sizeof(void *), e, sizeof(void *));
    ++q->uxDummy4[0];
    return 1;
}
int xQueueSendToBackFromISR(QueueHandle_t q, const void *e, int *wake) {
    (void)wake;
    return xQueueSendToBack(q, e, 0);
}
int xQueueReceive(QueueHandle_t q, void *e, unsigned t) {
    (void)t;
    if (!q->uxDummy4[0])
        return 0;
    memcpy(e, (char *)q->storage + q->tail * sizeof(void *), sizeof(void *));
    q->tail = (q->tail + 1) % q->uxDummy4[1];
    --q->uxDummy4[0];
    return 1;
}
TaskHandle_t xTaskCreateStatic(void (*fn)(void *), const char *name, unsigned depth, void *args,
                               unsigned prio, StackType_t *stack, StaticTask_t *task) {
    (void)fn;
    (void)args;
    assert(prio > 0 && prio <= 3 && depth >= 100 && stack);
    ++names;
    printf("register %s prio=%u stackWords=%u\n", name, prio, depth);
    return task;
}
void vTaskStartScheduler(void) {}
void vTaskSuspendAll(void) {}
int xTaskResumeAll(void) { return 0; }
uint32_t HAL_GetTick(void) { return now; }
void HAL_GPIO_Init(void *port, GPIO_InitTypeDef *p) {
    (void)p;
    (void)port;
}
void HAL_GPIO_WritePin(void *port, uint16_t pin, GPIO_PinState s) {
    (void)port;
    (void)pin;
    (void)s;
}
GPIO_PinState HAL_GPIO_ReadPin(void *port, uint16_t pin) {
    (void)port;
    (void)pin;
    return pir ? GPIO_PIN_SET : GPIO_PIN_RESET;
}
void HAL_NVIC_SetPriority(unsigned irq, unsigned p, unsigned sub) {
    (void)irq;
    (void)p;
    (void)sub;
}
void HAL_NVIC_EnableIRQ(unsigned irq) { (void)irq; }
void NVIC_EnableIRQ(unsigned irq) {
    (void)irq;
    irq_enabled = 1;
}
void NVIC_DisableIRQ(unsigned irq) {
    (void)irq;
    irq_enabled = 0;
}
void NVIC_ClearPendingIRQ(unsigned irq) { (void)irq; }
HAL_StatusTypeDef HAL_FLASH_Unlock(void) { return HAL_OK; }
HAL_StatusTypeDef HAL_FLASH_Lock(void) { return HAL_OK; }
HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *a) {
    (void)a;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef *a, ADC_ChannelConfTypeDef *c) {
    (void)a;
    (void)c;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *a) {
    (void)a;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_ADCEx_Calibration_Start(ADC_HandleTypeDef *a) {
    (void)a;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *u, uint8_t *dest, uint16_t len) {
    (void)u;
    assert(len == 1);
    rx_ptr = dest;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *u, uint8_t *src, uint16_t len) {
    (void)u;
    assert(!tx_pending && uart_bytes + len < sizeof uart);
    memcpy(uart + uart_bytes, src, len);
    uart_bytes += len;
    tx_pending = true;
    return HAL_OK;
}
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *);
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *);
void I2C1_IRQHandler(void);
static void bus_irq(void) {
    if (stuck)
        return;
    if (bus.CR2 & I2C_CR2_START) {
        bus.CR2 &= ~I2C_CR2_START;
        raw_index = write_index = 0;
        bus_phase = 0;
    }
    if (nack || ((bus.CR2 >> 1) & 127) != 0x68) {
        bus.ISR = I2C_ISR_NACKF;
    } else {
        unsigned n = (bus.CR2 >> 16) & 255U;
        if (bus.CR2 & I2C_CR2_RD_WRN) {
            uint8_t frame[14] = {0};
            frame[4] = impact ? 0x30 : motion ? 0x15 : 0x10;
            bus.ISR = raw_index < n ? I2C_ISR_RXNE : I2C_ISR_STOPF;
            if (raw_index < n) {
                bus.RXDR = reg == 0x75   ? 0x68
                           : reg == 0x1b ? (raw_index ? 0x10 : 0)
                                         : frame[raw_index];
                ++raw_index;
            }
        } else {
            bus.ISR = write_index++ < n ? I2C_ISR_TXIS : I2C_ISR_STOPF;
            bus_phase = write_index;
        }
    }
    I2C1_IRQHandler();
}
static void drain(void) {
    QActive *owners[] = {sensorAO, consoleAO, historyAO};
    for (unsigned steps = 0; steps < 3000; ++steps) {
        if (tx_pending) {
            tx_pending = false;
            HAL_UART_TxCpltCallback(&huart2);
        }
        QActive *next = NULL;
        for (unsigned i = 0; i < 3; ++i) {
            unsigned count = owners[i]->eQueue->uxDummy4[0];
            if (count > max_depth[owners[i]->prio])
                max_depth[owners[i]->prio] = count;
            if (!next && count)
                next = owners[i];
        }
        if (!next) {
            if (irq_enabled && !stuck) {
                bus_irq();
                continue;
            }
            return;
        }
        const QEvt *e = QActive_get_(next);
        ++dispatches[next->prio];
        QASM_DISPATCH(next, e, next->prio);
        QF_gc(e);
        if (next == sensorAO && bus_phase == 1 && bus.ISR == I2C_ISR_TXIS)
            reg = bus.TXDR;
    }
    assert(!"event loop did not quiesce");
}
static void advance(unsigned milliseconds) {
    while (milliseconds--) {
        ++now;
        fake_adc.ISR = ADC_ISR_EOC;
        fake_adc.DR = bright ? 1200 : 4090;
        if (flash.CR & FLASH_CR_STRT) {
            memset((void *)(uintptr_t)(0x08000000 +
                                       ((flash.CR & FLASH_CR_PNB) >> FLASH_CR_PNB_Pos) * 2048),
                   255, 2048);
            flash.CR &= ~FLASH_CR_STRT;
        }
        flash.SR = 0;
        vApplicationTickHook();
        drain();
    }
}
static void command(const char *s) {
    while (*s) {
        assert(rx_ptr);
        *rx_ptr = *s++;
        HAL_UART_RxCpltCallback(&huart2);
        drain();
    }
}
static void require(const char *from, const char *s) {
    if (!strstr(from, s)) {
        fprintf(stderr, "Missing %s after:\n%s\n", s, from);
        exit(2);
    }
}
static void absent(const char *from, const char *s) { assert(!strstr(from, s)); }
int main(int argc, char **argv) {
    void *base = mmap((void *)0x08007000, 4096, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    assert(base == (void *)0x08007000);
    memset(base, 255, 4096);
    if(argc>1 && !strcmp(argv[1],"reboot")){
        FILE *image=fopen("/tmp/cs5-nvm","rb");assert(image && fread(base,1,4096,image)==4096);fclose(image);
    }
    cs_rtos_start();
    assert(names == 3);
    advance(1300);
    require(uart, "STM32C031C6 ready");
    require(uart, "CALIBRATION");
    require(uart, "tick 1");
    command("STATUS\r\n");
    require(uart, "mode=INSTALLED alarm=0 imu_valid=1");
    if (argc > 1) {
        if(!strcmp(argv[1],"cut")){
            command("MODE TRANSPORT\n");advance(60);
            command("MODE INSTALLED\n");advance(11);
            FILE *image=fopen("/tmp/cs5-nvm","wb");assert(image && fwrite(base,1,4096,image)==4096);fclose(image);
            puts("power cut image saved after 1 committed record + partial second slot");return 0;
        }
        if(!strcmp(argv[1],"reboot")){
            command("LOG STATUS\nLOG DUMP\n");advance(550);
            require(uart,"boot=2 valid=1 damaged=1 next=2");require(uart,"RECORD slot=0");absent(uart,"RECORD slot=1 ");
            puts("reboot: boot=2 valid=1 damaged=1 next=2; only committed slot returned");return 0;
        }
        if(!strcmp(argv[1],"motion")){
            command("MODE TRANSPORT\n");motion=true;advance(260);
            require(uart,"event=MOVE");command("STATUS\n");require(uart,"mode=TRANSPORT alarm=0");
            motion=false;advance(600);command("MODE INSTALLED\n");motion=true;advance(260);
            require(uart,"event=DISTURBANCE");command("STATUS\n");require(uart,"mode=INSTALLED alarm=1");
            puts("same 1.3125g stimulus: TRANSPORT MOVE alarm=0; INSTALLED DISTURBANCE alarm=1");return 0;
        }
        if(!strcmp(argv[1],"full")){
            for(unsigned i=0;i<105;++i){pir=false;advance(40);pir=true;advance(80);}
            command("LOG STATUS\nSELFTEST\n");require(uart,"valid=102 damaged=0 next=102");require(uart,"dropped=3");require(uart,"refused=3");
            puts("capacity 102; 105 PIR events; 102 commits, 3 explicit failures, confirmed at requester");return 0;
        }
        BaseType_t wake = 0;
        static const QEvt flood = QEVT_INITIALIZER(SERVICE);
        if (!strcmp(argv[1], "queue-strict")) {
            for (unsigned i = 0; i < 40; ++i)
                QACTIVE_POST_FROM_ISR(consoleAO, &flood, &wake, NULL);
            return 3;
        }
        if (!strcmp(argv[1], "pool-strict")) {
            for (unsigned i = 0; i < 40; ++i)
                (void)Q_NEW(Input, COMMAND);
            return 3;
        }
        if (!strcmp(argv[1], "queue-margin")) {
            unsigned lost = 0;
            for (unsigned i = 0; i < 50; ++i)
                if (!QACTIVE_POST_X_FROM_ISR(consoleAO, &flood, 4, &wake, NULL))
                    ++lost;
            printf("burst=50 capacity=32 margin=4 dropped=%u\n", lost);
            assert(lost == 22);
            return 0;
        }
        if (!strcmp(argv[1], "pool-margin")) {
            Input *p[32];
            unsigned n = 0;
            for (; n < 32; ++n) {
                Q_NEW_X_FROM_ISR(p[n], Input, 2, RX_BYTE);
                if (!p[n])
                    break;
            }
            assert(n == 30);
            printf("pool=32 margin=2 acquired=%u refused=1\n", n);
            while (n)
                QF_gcFromISR(&p[--n]->super);
            assert(QF_getPoolFree(1) == 32);
            return 0;
        }
    }
    char *since = uart + uart_bytes;
    command("MODE TRANSPORT\n");
    pir = true;
    advance(60);
    require(since, "OK MODE TRANSPORT");
    absent(since, "event=NEARBY");
    command("MODE INSTALLED\n");
    require(since, "event=NEARBY");
    since = uart + uart_bytes;
    command("MODE INSTALLED\n");
    absent(since, "event=NEARBY");
    pir = false;
    advance(80);
    since = uart + uart_bytes;
    pir = impact = bright = true;
    advance(600);
    require(since, "event=IMPACT");
    require(since, "event=NEARBY");
    require(since, "event=LIGHT_CHANGE");
    command("ACK\n");
    require(since, "ERR ACTIVE");
    pir = impact = bright = false;
    advance(800);
    command("ACK\n");
    require(since, "OK ACK");
    since = uart + uart_bytes;
    command("IMU ADDRESS 0x69\n");
    advance(30);
    require(since, "event=SENSOR_FAULT");
    pir = true;
    advance(50);
    require(since, "event=NEARBY");
    command("IMU ADDRESS 0x68\n");
    advance(60);
    require(since, "event=SENSOR_RECOVERED");
    since = uart + uart_bytes;
    stuck = true;
    advance(50);
    require(since, "event=SENSOR_FAULT");
    stuck = false;
    advance(1050);
    require(since, "event=SENSOR_RECOVERED");
    command("READ IMU\nSELFTEST\nBAD\n");
    require(since, "valid=1 id=0x68");
    require(since, "ERR COMMAND");
    command("LOG STATUS\nLOG DUMP\n");
    advance(600);
    require(since, "crc=OK");
    require(since, "LOG DUMP END");
    command("LOG ERASE\n");
    advance(30);
    require(since, "LOG ERASE ok=1");
    command("STATS\nQSTAT\n");
    advance(150);
    require(since, "STAT name=imu_pir");
    require(since, "POOL 1 min_free=");
    QEvt late = QEVT_INITIALIZER(RETRY_IO);
    QASM_DISPATCH(sensorAO, &late, sensorAO->prio);
    since = uart + uart_bytes;
    command("STATUS\n");
    require(since, "imu_valid=1");
    for (unsigned i = 0; i < 32; i++) {
        pir = false;
        advance(40);
        pir = true;
        advance(80);
    }
    advance(65000);
    assert(dispatches[3] > 3000);
    printf("PASS application HSMs, both modes, compound event, ACK, NACK, timeout/retry, journal "
           "readback, dump/erase, late timeout; simulated host clock=%u ms\n",
           now);
    printf("dispatch History=%u Console=%u Container=%u peak queues=%u/%u/%u\n", dispatches[1],
           dispatches[2], dispatches[3], max_depth[1], max_depth[2], max_depth[3]);
    FILE *log = fopen("host-uart.raw", "w");
    assert(log);
    fwrite(uart, 1, uart_bytes, log);
    fclose(log);
    return 0;
}
