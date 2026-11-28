#include "app.h"
#include "main.h"
#include "integer_format.h"
#include <string.h>

typedef struct {
    QActive super;
    QTimeEvt poll, photo, timeout;
    cs_container container;
    cs_light light;
    cs_imu_sample sample;
    uint8_t bytes[14], address, operation, position;
    bool transfer, reading, configured, raw_request, adc_ok;
    uint32_t started, retry, last_commit, max_commit_ms, refused;
    cs_bus_result result;
} Sensor;
static Sensor sensor;
QActive *const sensorAO = &sensor.super;
static ADC_HandleTypeDef adc;
static StackType_t stack[288];
static QEvtPtr queue[18];
static const uint8_t regs[] = {0x75, 0x6b, 0x1a, 0x1b, 0x1c, 0x19, 0x1b, 0x3b};
static const uint8_t settings[] = {0, 1, 3, 0, 0x10, 9};
#define SAMPLE_OP 7U
#define IRQS (I2C_CR1_TXIE | I2C_CR1_RXIE | I2C_CR1_STOPIE | I2C_CR1_NACKIE | I2C_CR1_ERRIE)
static bool adc_init(void) {
    __HAL_RCC_ADC_CLK_ENABLE();
    GPIO_InitTypeDef pin = {0};
    pin.Pin = GPIO_PIN_0;
    pin.Mode = GPIO_MODE_ANALOG;
    pin.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &pin);
    adc.Instance = ADC1;
    adc.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    adc.Init.Resolution = ADC_RESOLUTION_12B;
    adc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    adc.Init.ScanConvMode = ADC_SCAN_DISABLE;
    adc.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    adc.Init.NbrOfConversion = 1;
    adc.Init.ContinuousConvMode = ENABLE;
    adc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    adc.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    adc.Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
    adc.Init.SamplingTimeCommon1 = ADC_SAMPLETIME_160CYCLES_5;
    adc.Init.SamplingTimeCommon2 = ADC_SAMPLETIME_160CYCLES_5;
    adc.Init.TriggerFrequencyMode = ADC_TRIGGER_FREQ_LOW;
    if (HAL_ADC_Init(&adc) != HAL_OK)
        return false;
    ADC_ChannelConfTypeDef channel = {0};
    channel.Channel = ADC_CHANNEL_0;
    channel.Rank = ADC_REGULAR_RANK_1;
    channel.SamplingTime = ADC_SAMPLINGTIME_COMMON_1;
    if (HAL_ADC_ConfigChannel(&adc, &channel) != HAL_OK)
        return false;
    return HAL_ADCEx_Calibration_Start(&adc) == HAL_OK && HAL_ADC_Start(&adc) == HAL_OK;
}

static void announce(void *context, const cs_event *e) {
    Sensor *me = context;
    bool alarm = me->container.alarm;
    Delivery *r = Q_NEW_X(Delivery, 0, RECORD);
    if (r) {
        r->event = *e;
        r->alarm = alarm;
        if (!QACTIVE_POST_X(historyAO, &r->super, 1, NULL))
            reply("ERR JOURNAL QUEUE\r\n");
    } else
        reply("ERR JOURNAL POOL\r\n");
    const char *source = "IMU", *unit = "mg";
    if (e->kind == CS_NEARBY) {
        source = "PIR";
        unit = "bool";
    }
    if (e->kind == CS_LIGHT_CHANGE) {
        source = "LDR";
        unit = "ADC_code";
    }
    if (e->kind == CS_SENSOR_FAULT || e->kind == CS_SENSOR_RECOVERED) {
        source = "I2C";
        unit = "result_code";
    }
    if (e->kind == CS_MODE_CHANGE) {
        reply("EVENT seq=%lu t_us=%lu time_ms=%lu mode=%s event=MODE_CHANGE source=UART "
              "previous=%s value=%s unit=mode valid=1 alarm=%u\r\n",
              (unsigned long)e->seq, (unsigned long)cs_perf_now(), (unsigned long)e->time_ms,
              cs_mode_name(e->mode), cs_mode_name((cs_mode)e->value),
              cs_mode_name((cs_mode)e->secondary), alarm);
        return;
    }
    reply("EVENT seq=%lu t_us=%lu time_ms=%lu mode=%s event=%s source=%s value=%ld unit=%s "
          "secondary=%ld secondary_unit=%s valid=%u alarm=%u\r\n",
          (unsigned long)e->seq, (unsigned long)cs_perf_now(), (unsigned long)e->time_ms,
          cs_mode_name(e->mode), cs_event_name(e->kind), source, (long)e->value, unit,
          (long)e->secondary,
          e->kind == CS_LIGHT_CHANGE
              ? "ADC_code"
              : (e->kind == CS_MOVE || e->kind == CS_DISTURBANCE || e->kind == CS_IMPACT ? "mdps"
                                                                                         : "none"),
          e->valid, alarm);
}

static bool is_read(unsigned op) { return op == 0 || op >= 6; }
static unsigned read_len(unsigned op) { return op == 0 ? 1U : op == 6 ? 2U : 14U; }
static void bus_reset(Sensor *me) {
    NVIC_DisableIRQ(I2C1_IRQn);
    I2C1->CR1 &= ~(IRQS | I2C_CR1_PE);
    I2C1->CR2 = 0;
    I2C1->CR1 |= I2C_CR1_PE;
    I2C1->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF | I2C_ICR_ARLOCF | I2C_ICR_BERRCF | I2C_ICR_OVRCF;
    NVIC_ClearPendingIRQ(I2C1_IRQn);
    me->transfer = false;
    QTimeEvt_disarm(&me->timeout);
}
static void begin(Sensor *me, unsigned op) {
    me->transfer = true;
    me->operation = op;
    me->reading = false;
    me->position = 0;
    me->started = HAL_GetTick();
    I2C1->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
    I2C1->CR2 = ((uint32_t)me->address << 1) | ((is_read(op) ? 1U : 2U) << I2C_CR2_NBYTES_Pos) |
                I2C_CR2_AUTOEND | I2C_CR2_START;
    I2C1->CR1 |= IRQS;
    NVIC_EnableIRQ(I2C1_IRQn);
    QTimeEvt_rearm(&me->timeout, CS_MS(10));
}
static void failed(Sensor *me, cs_bus_result why) {
    bus_reset(me);
    me->configured = false;
    me->result = why;
    me->retry = HAL_GetTick() + 1000;
    cs_container_imu(&me->container, &me->sample, why, HAL_GetTick());
    if (me->raw_request) {
        me->raw_request = false;
        reply("READ_IMU time_ms=%lu valid=0 result=%u\r\n", (unsigned long)HAL_GetTick(), why);
    }
}
static void raw_line(Sensor *me) {
    char hex[43];
    for (unsigned i = 0; i < 14; ++i)
        cs_format(hex + 3 * i, 4, "%02X ", me->bytes[i]);
    float *a = me->sample.acceleration_g, *g = me->sample.rotation_dps;
    reply("READ_IMU time_ms=%lu valid=1 id=0x68 raw=%sax_mg=%ld ay_mg=%ld az_mg=%ld gx_mdps=%ld "
          "gy_mdps=%ld gz_mdps=%ld\r\n",
          (unsigned long)HAL_GetTick(), hex, (long)(1000 * a[0]), (long)(1000 * a[1]),
          (long)(1000 * a[2]), (long)(1000 * g[0]), (long)(1000 * g[1]), (long)(1000 * g[2]));
}
static void bus_event(Sensor *me) {
    if (!me->transfer)
        return;
    uint32_t flags = I2C1->ISR;
    unsigned op = me->operation, n = read_len(op);
    if (flags & (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR)) {
        failed(me, flags & I2C_ISR_NACKF ? CS_BUS_NACK : CS_BUS_CONFIG);
        return;
    }
    if (!me->reading && (flags & I2C_ISR_TXIS)) {
        if (me->position >= (is_read(op) ? 1U : 2U)) {
            failed(me, CS_BUS_CONFIG);
            return;
        }
        I2C1->TXDR = me->position++ ? settings[op] : regs[op];
    }
    if (me->reading && (flags & I2C_ISR_RXNE)) {
        if (me->position >= n) {
            failed(me, CS_BUS_CONFIG);
            return;
        }
        me->bytes[me->position++] = (uint8_t)I2C1->RXDR;
    }
    if (flags & I2C_ISR_STOPF) {
        I2C1->ICR = I2C_ICR_STOPCF;
        if (!me->reading && is_read(op) && me->position == 1) {
            me->reading = true;
            me->position = 0;
            I2C1->CR2 = ((uint32_t)me->address << 1) | (n << I2C_CR2_NBYTES_Pos) | I2C_CR2_RD_WRN |
                        I2C_CR2_AUTOEND | I2C_CR2_START;
        } else {
            if (me->position != (is_read(op) ? n : 2U)) {
                failed(me, CS_BUS_CONFIG);
                return;
            }
            if (op == 0 && me->bytes[0] != 0x68) {
                failed(me, CS_BUS_BAD_ID);
                return;
            }
            if (op == 6 && ((me->bytes[0] & 0x18) != 0 || (me->bytes[1] & 0x18) != 0x10)) {
                failed(me, CS_BUS_CONFIG);
                return;
            }
            if (op < SAMPLE_OP) {
                begin(me, op + 1);
                return;
            }
            bus_reset(me);
            me->configured = true;
            me->result = CS_BUS_OK;
            cs_mpu_decode(me->bytes, &me->sample);
            cs_container_imu(&me->container, &me->sample, CS_BUS_OK, HAL_GetTick());
            if (me->raw_request) {
                me->raw_request = false;
                raw_line(me);
            }
            return;
        }
    }
    NVIC_EnableIRQ(I2C1_IRQn);
}
static void read_light(Sensor *me) {
    bool valid = me->adc_ok && (adc.Instance->ISR & ADC_ISR_EOC);
    bool ready = me->light.ready;
    cs_light_measure(&me->light, valid ? (uint16_t)adc.Instance->DR : me->light.raw, valid);
    cs_container_light(&me->container, &me->light, HAL_GetTick());
    if (!ready && me->light.ready)
        reply("CALIBRATION time_ms=%lu samples=20 E0=%u unit=ADC_code ready=1\r\n",
              (unsigned long)HAL_GetTick(), me->light.baseline);
}
static QState installed(Sensor *me, QEvt const *e);
static QState transport(Sensor *me, QEvt const *e);
static QState monitoring(Sensor *me, QEvt const *e) {
    uint32_t now = HAL_GetTick();
    cs_container *c = &me->container;
    cs_light *l = &me->light;
    switch (e->sig) {
    case SAMPLE:
        measure_begin(2, 20000);
        cs_probe(7, true);
        cs_container_pir(c, HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_SET, now);
        if (!me->transfer && (me->configured || (int32_t)(now - me->retry) >= 0))
            begin(me, me->configured ? SAMPLE_OP : 0);
        HAL_GPIO_WritePin(Led_GPIO_Port, Led_Pin,
                          (c->alarm || (now / 1000U) % 2U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        cs_probe(7, false);
        measure_end(2);
        break;
    case LIGHT:
        measure_begin(3, 50000);
        cs_probe(4, true);
        read_light(me);
        cs_probe(4, false);
        measure_end(3);
        break;
    case I2C_READY:
        bus_event(me);
        break;
    case RETRY_IO:
        if (me->transfer) {
            uint32_t elapsed = now - me->started;
            if (elapsed >= 10U)
                failed(me, CS_BUS_TIMEOUT);
            else
                QTimeEvt_rearm(&me->timeout, CS_MS(10U - elapsed));
        }
        break;
    case COMMIT_OK: {
        Receipt const *r = (Receipt const *)e;
        me->last_commit = r->seq;
        if (r->elapsed > me->max_commit_ms)
            me->max_commit_ms = r->elapsed;
        break;
    }
    case COMMIT_FAILED:
        ++me->refused;
        break;
    case COMMAND:
        switch (((Input const *)e)->value) {
        case CS_CMD_STATUS:
            reply("STATUS mode=%s alarm=%u imu_valid=%u adc_raw=%u adc_valid=%u light_ready=%u "
                  "E0=%u E=%u pir=%u uptime_ms=%lu tx_dropped=%lu rx_dropped=%lu\r\n",
                  cs_mode_name(c->mode), c->alarm, c->imu_valid, l->raw, l->valid, l->ready,
                  l->baseline, l->average, c->pir.high, (unsigned long)now,
                  (unsigned long)tx_losses, (unsigned long)rx_losses);
            break;
        case CS_CMD_ACK:
            reply(cs_container_ack(c) ? "OK ACK\r\n" : "ERR ACTIVE\r\n");
            break;
        case CS_CMD_INSTALLED:
        case CS_CMD_TRANSPORT: {
            cs_mode next =
                ((Input const *)e)->value == CS_CMD_INSTALLED ? CS_INSTALLED : CS_TRANSPORT;
            cs_mode old = c->mode;
            cs_container_mode(c, next, now);
            reply("OK MODE %s\r\n", cs_mode_name(next));
            if (old != next) {
                if (next == CS_TRANSPORT)
                    return Q_TRAN(&transport);
                return Q_TRAN(&installed);
            }
            break;
        }
        case CS_CMD_SELFTEST:
            reply("CUSTODY last_seq=%lu max_commit_ms=%lu refused=%lu\r\n",
                  (unsigned long)me->last_commit, (unsigned long)me->max_commit_ms,
                  (unsigned long)me->refused);
            reply("SELFTEST device=MPU6050 valid=%u result=%u address=0x%02X accel_range_g=8 "
                  "gyro_range_dps=250\r\n",
                  c->imu_valid, me->result, me->address);
            reply("SELFTEST device=PIR gpio_readable=1 high=%u\r\n", c->pir.high);
            reply("SELFTEST device=LDR adc_valid=%u raw=%u baseline_ready=%u\r\n", l->valid, l->raw,
                  l->ready);
            break;
        case CS_CMD_ADDRESS_68:
        case CS_CMD_ADDRESS_69:
            bus_reset(me);
            me->address = ((Input const *)e)->value == CS_CMD_ADDRESS_68 ? 0x68 : 0x69;
            me->configured = false;
            me->retry = now;
            reply("OK IMU ADDRESS 0x%02X\r\n", me->address);
            break;
        case CS_CMD_READ_IMU:
            if (me->raw_request) {
                reply("ERR BUSY\r\n");
                break;
            }
            me->raw_request = true;
            if (!me->transfer)
                begin(me, me->configured ? SAMPLE_OP : 0);
            break;
        default:
            break;
        }
        break;
    default:
        return Q_SUPER(&QHsm_top);
    }
    return Q_HANDLED();
}
static QState installed(Sensor *me, QEvt const *e) {
    (void)e;
    return Q_SUPER(&monitoring);
}
static QState transport(Sensor *me, QEvt const *e) {
    (void)e;
    return Q_SUPER(&monitoring);
}
static QState initial(Sensor *me, QEvt const *e) {
    (void)e;
    me->address = 0x68;
    cs_container_init(&me->container, announce, me);
    QTimeEvt_armX(&me->poll, CS_MS(20), CS_MS(20));
    QTimeEvt_armX(&me->photo, CS_MS(50), CS_MS(50));
    return Q_TRAN(&installed);
}
void sensor_start(void) {
    GPIO_InitTypeDef pin = {0};
    pin.Pin = GPIO_PIN_1;
    pin.Mode = GPIO_MODE_INPUT;
    pin.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOA, &pin);
    pin.Pin = GPIO_PIN_4;
    pin.Mode = GPIO_MODE_OUTPUT_PP;
    pin.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &pin);
    sensor.adc_ok = adc_init();
    HAL_NVIC_SetPriority(I2C1_IRQn, 3, 0);
    QActive_ctor(sensorAO, Q_STATE_CAST(&initial));
    QTimeEvt_ctorX(&sensor.poll, sensorAO, SAMPLE, 0);
    QTimeEvt_ctorX(&sensor.photo, sensorAO, LIGHT, 0);
    QTimeEvt_ctorX(&sensor.timeout, sensorAO, RETRY_IO, 0);
    QActive_setAttr(sensorAO, TASK_NAME_ATTR, "Container");
    QActive_start(sensorAO, 3, queue, Q_DIM(queue), stack, sizeof stack, NULL);
}
