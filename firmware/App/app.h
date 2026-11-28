#ifndef CARGOSEAL_APP_H
#define CARGOSEAL_APP_H
#include "qpc.h"
#include "../Policy/container.h"
#include "../Policy/commands.h"
#include "../Policy/custody_log.h"
#include "diagnostics.h"
enum Signal {
    SAMPLE = Q_USER_SIG,
    LIGHT,
    RETRY_IO,
    I2C_READY,
    RX_BYTE,
    TX_DONE,
    COMMAND,
    LINE,
    RECORD,
    COMMIT_OK,
    COMMIT_FAILED,
    STORE_STEP,
    SERVICE
};
typedef struct {
    QEvt super;
    uint32_t at;
    uint8_t value;
    uint16_t rx_epoch;
} Input;
typedef struct {
    QEvt super;
    cs_event event;
    bool alarm;
} Delivery;
typedef struct {
    QEvt super;
    uint32_t seq, elapsed;
} Receipt;
typedef struct {
    QEvt super;
    char data[244];
} Line;
extern QActive *const sensorAO, *const consoleAO, *const historyAO;
void sensor_start(void);
void console_start(void);
void history_start(void);
void reply(const char *format, ...);
void forward_command(QActive *owner, cs_command cmd, uint32_t at);
void observe_queue(void *q, unsigned used);
void diagnostics_command(cs_command cmd);
void diagnostics_step(void);
void measure_begin(unsigned index, uint32_t period);
void measure_end(unsigned index);
void receive_latency(uint32_t at);
extern volatile uint32_t rx_losses;
extern uint32_t tx_losses;
#define CS_MS(ms) (((ms) * configTICK_RATE_HZ + 999U) / 1000U)
#endif
