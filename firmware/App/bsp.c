#include "app.h"
#include "main.h"
#include "rtos_support.h"
#include "integer_format.h"
#include <stdarg.h>

static QF_MPOOL_EL(Input) inputs[32];
static QF_MPOOL_EL(Delivery) records[12];
static QF_MPOOL_EL(Line) lines[5];
volatile uint32_t rx_losses;
uint32_t tx_losses;
static const QEvt tx_done = QEVT_INITIALIZER(TX_DONE);
static const QEvt bus_ready = QEVT_INITIALIZER(I2C_READY);
extern UART_HandleTypeDef huart2;
static uint8_t incoming;

void reply(const char *format, ...) {
    Line *line = Q_NEW_X(Line, 0, LINE);
    if (!line) {
        ++tx_losses;
        return;
    }
    va_list args;
    va_start(args, format);
    int n = cs_vformat(line->data, sizeof line->data, format, args);
    va_end(args);
    if (n < 0 || (unsigned)n >= sizeof line->data) {
        QF_gc(&line->super);
        ++tx_losses;
        return;
    }
    if (!QACTIVE_POST_X(consoleAO, &line->super, 2, NULL))
        ++tx_losses;
}
void forward_command(QActive *owner, cs_command cmd, uint32_t at) {
    Input *req = Q_NEW_X(Input, 1, COMMAND);
    if (!req) {
        reply("ERR BUSY\r\n");
        return;
    }
    req->at = at;
    req->value = (uint8_t)cmd;
    if (!QACTIVE_POST_X(owner, &req->super, 2, NULL))
        reply("ERR BUSY\r\n");
}
void cs_rtos_line(const char *s) { reply("%s", s); }
void enable_uart_input(void) {
    HAL_NVIC_SetPriority(USART2_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    HAL_UART_Receive_IT(&huart2, &incoming, 1);
}
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *uart) {
    if (uart != &huart2)
        return;
    BaseType_t wake = pdFALSE;
    Input *byte;
    Q_NEW_X_FROM_ISR(byte, Input, 2, RX_BYTE);
    if (byte) {
        byte->at = HAL_GetTick();
        byte->value = incoming;
        byte->rx_epoch = (uint16_t)rx_losses;
        if (!QACTIVE_POST_X_FROM_ISR(consoleAO, &byte->super, 4, &wake, NULL))
            ++rx_losses;
    } else
        ++rx_losses;
    HAL_UART_Receive_IT(uart, &incoming, 1);
    portYIELD_FROM_ISR(wake);
}
void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart) {
    if (uart != &huart2)
        return;
    ++rx_losses;
    cs_uart_errors(uart->ErrorCode);
    __HAL_UART_CLEAR_OREFLAG(uart);
    HAL_UART_Receive_IT(uart, &incoming, 1);
}
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *uart) {
    if (uart != &huart2)
        return;
    BaseType_t wake = pdFALSE;
    QACTIVE_POST_FROM_ISR(consoleAO, &tx_done, &wake, NULL);
    portYIELD_FROM_ISR(wake);
}
void I2C1_IRQHandler(void) {
    NVIC_DisableIRQ(I2C1_IRQn);
    BaseType_t wake = pdFALSE;
    QACTIVE_POST_FROM_ISR(sensorAO, &bus_ready, &wake, NULL);
    portYIELD_FROM_ISR(wake);
}
void vApplicationTickHook(void) {
    BaseType_t wake = pdFALSE;
    QF_TICK_FROM_ISR(&wake, NULL);
    portYIELD_FROM_ISR(wake);
}
Q_NORETURN Q_onError(char const *const module, int_t const id) {
    char cause[58];
    cs_format(cause, sizeof cause, "QP %s %d", module, id);
    cs_rtos_fatal(cause);
    for (;;) {
    }
}
void QF_onStartup(void) {}
void QF_onCleanup(void) {}
void cs_runtime_poll(void) {}
void cs_rtos_start(void) {
    cs_perf_init();
    QF_init();
    QF_poolInit(inputs, sizeof inputs, sizeof(Input));
    QF_poolInit(records, sizeof records, sizeof(Delivery));
    QF_poolInit(lines, sizeof lines, sizeof(Line));
    console_start();
    history_start();
    sensor_start();
    QF_run();
}
