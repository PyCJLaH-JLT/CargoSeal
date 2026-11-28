#include "app.h"
#include "main.h"
#include <string.h>
extern UART_HandleTypeDef huart2;
void enable_uart_input(void);
typedef struct {
    QActive super;
    QTimeEvt clock;
    cs_line_reader reader;
    uint8_t buffer[960];
    unsigned head, tail, flight;
    uint32_t tick_at, seen_losses;
    bool armed, discard;
} Console;
static Console output;
QActive *const consoleAO = &output.super;
static QEvtPtr queue[32];
static StackType_t stack[224];
static QState available(Console *me, QEvt const *e);
static QState sending(Console *me, QEvt const *e);
static QState online(Console *me, QEvt const *e);
static QState initial(Console *me, QEvt const *e) {
    (void)e;
    QTimeEvt_armX(&me->clock, CS_MS(10), CS_MS(10));
    return Q_TRAN(&available);
}
static void append(Console *me, const char *s) {
    size_t n = strlen(s), capacity = sizeof me->buffer;
    unsigned free = (me->tail + capacity - me->head - 1) % capacity;
    extern unsigned tx_peak_bytes;
    if (n > free) {
        ++tx_losses;
        return;
    }
    unsigned used = capacity - 1 - free + n;
    if (used > tx_peak_bytes)
        tx_peak_bytes = used;
    while (*s) {
        me->buffer[me->head] = (uint8_t)*s++;
        me->head = (me->head + 1) % capacity;
    }
}
static bool send_block(Console *me) {
    unsigned n = me->head >= me->tail ? me->head - me->tail : sizeof me->buffer - me->tail;
    if (!n)
        return false;
    if (n > 128)
        n = 128;
    if (HAL_UART_Transmit_IT(&huart2, me->buffer + me->tail, (uint16_t)n) != HAL_OK)
        return false;
    me->flight = n;
    return true;
}
static void byte_arrived(Console *me, Input const *b) {
    if (me->seen_losses != b->rx_epoch) {
        me->seen_losses = b->rx_epoch;
        me->discard = true;
        memset(&me->reader, 0, sizeof me->reader);
    }
    if (me->discard) {
        if (b->value == '\r' || b->value == '\n') {
            me->discard = false;
            append(me, "ERR RX LOSS\r\n");
        }
        return;
    }
    cs_command cmd;
    if (!cs_line_byte(&me->reader, b->value, &cmd))
        return;
    receive_latency(b->at);
    if (cmd >= CS_CMD_LOG_STATUS && cmd <= CS_CMD_LOG_ERASE)
        forward_command(historyAO, cmd, b->at);
    else if (cmd == CS_CMD_STATS || cmd >= CS_CMD_TASKS)
        diagnostics_command(cmd);
    else if (cmd == CS_CMD_ERROR)
        append(me, "ERR COMMAND\r\n");
    else
        forward_command(sensorAO, cmd, b->at);
}
static QState online(Console *me, QEvt const *e) {
    switch (e->sig) {
    case SERVICE:
        measure_begin(0, 0);
        cs_probe(6, true);
        if (!me->armed) {
            me->armed = true;
            enable_uart_input();
            reply("STM32C031C6 ready\r\nBOOT CargoSeal build=%s mode=INSTALLED imu_period_ms=20 "
                  "adc_period_ms=50 timer=SysTick clock_resolution_us=1000 journal=internal_flash "
                  "scheduler=QP-FreeRTOS\r\n",
                  CS_BUILD_ID);
            forward_command(historyAO, CS_CMD_LOG_STATUS, HAL_GetTick());
        }
        if (cs_elapsed(HAL_GetTick(), me->tick_at, 1000)) {
            me->tick_at = HAL_GetTick();
            reply("tick %lu\r\n", (unsigned long)(me->tick_at / 1000));
        }
        diagnostics_step();
        cs_probe(6, false);
        measure_end(0);
        break;
    case RX_BYTE:
        measure_begin(4, 0);
        byte_arrived(me, (Input const *)e);
        measure_end(4);
        break;
    case LINE:
        append(me, ((Line const *)e)->data);
        break;
    default:
        return Q_SUPER(&QHsm_top);
    }
    if (!me->flight) {
        measure_begin(7, 0);
        bool sent = send_block(me);
        measure_end(7);
        if (sent)
            return Q_TRAN(&sending);
    }
    return Q_HANDLED();
}
static QState available(Console *me, QEvt const *e) {
    (void)e;
    return Q_SUPER(&online);
}
static QState sending(Console *me, QEvt const *e) {
    if (e->sig == TX_DONE) {
        me->tail = (me->tail + me->flight) % sizeof me->buffer;
        me->flight = 0;
        if (!send_block(me))
            return Q_TRAN(&available);
        return Q_HANDLED();
    }
    return Q_SUPER(&online);
}
void console_start(void) {
    QActive_ctor(consoleAO, Q_STATE_CAST(&initial));
    QTimeEvt_ctorX(&output.clock, consoleAO, SERVICE, 0);
    QActive_setAttr(consoleAO, TASK_NAME_ATTR, "Console");
    QActive_start(consoleAO, 2, queue, Q_DIM(queue), stack, sizeof stack, NULL);
}
