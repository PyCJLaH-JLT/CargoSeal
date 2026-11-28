#include "app.h"
#include "main.h"
#include <string.h>
#define BASE 0x08007000U
typedef struct {
    QActive super;
    QTimeEvt timer;
    cs_custody_log log;
    unsigned slot, page;
    uint32_t start, erase_at;
    uint32_t sequence[CS_LOG_QUEUE], queued_at[CS_LOG_QUEUE];
    bool underway, announced;
} History;
static History history;
QActive *const historyAO = &history.super;
static QEvtPtr queue[12];
static StackType_t stack[224];

static bool read_medium(void *ctx, unsigned off, uint8_t *dst, unsigned n) {
    (void)ctx;
    if (off > 4096 || n > 4096 - off)
        return false;
    memcpy(dst, (const void *)(uintptr_t)(BASE + off), n);
    return true;
}
/* Completion callbacks run only after the controller clears busy.
 * cs_log_step/clear independently read back the content before accepting it. */
static bool completed_word(void *ctx, unsigned off, const uint8_t *data) {
    (void)ctx;
    (void)off;
    (void)data;
    return true;
}
static bool completed_erase(void *ctx) {
    (void)ctx;
    return true;
}
static void log_status(History *me) {
    reply("LOG boot=%lu valid=%u damaged=%u next=%u capacity=%u pending=%u committed=%lu "
          "dropped=%lu failed=%u failures=%lu full=%u\r\n",
          (unsigned long)me->log.boot, me->log.valid, me->log.damaged, me->log.next_slot,
          CS_LOG_SLOTS, me->log.queued, (unsigned long)me->log.committed,
          (unsigned long)me->log.dropped, me->log.failed, (unsigned long)me->log.failures,
          me->log.full);
    cs_medium_check check = cs_log_check_medium(&me->log);
    reply("MEDIUM checked=%u non_ff=%u first=%u first_value=0x%02X\r\n", check.checked,
          check.non_ff, check.first, check.first_value);
}

static void next_record(History *me) {
    cs_custody_record r;
    unsigned slot = me->slot++;
    if (cs_log_get(&me->log, slot, &r))
        reply("RECORD slot=%u boot=%lu seq=%lu time_ms=%lu mode=%s event=%s value=%ld "
              "secondary=%ld valid=%u alarm=%u crc=OK\r\n",
              slot, (unsigned long)r.boot, (unsigned long)r.seq, (unsigned long)r.time_ms,
              cs_mode_name(r.mode), cs_event_name(r.kind), (long)r.value, (long)r.secondary,
              r.valid, r.alarm);
    if (me->slot == CS_LOG_SLOTS)
        reply("LOG DUMP END\r\n");
}
static QState available(History *me, QEvt const *e);
static QState writing(History *me, QEvt const *e);
static QState erasing(History *me, QEvt const *e);
static bool issue(History *me, bool erase) {
    if (FLASH->SR & (FLASH_SR_BSY1 | FLASH_SR_CFGBSY))
        return false;
    if (HAL_FLASH_Unlock() != HAL_OK)
        return false;
    FLASH->SR = FLASH_FLAG_ALL_ERRORS | FLASH_FLAG_EOP;
    if (erase) {
        MODIFY_REG(FLASH->CR, FLASH_CR_PNB | FLASH_CR_PG,
                   FLASH_CR_PER | (me->page << FLASH_CR_PNB_Pos));
        FLASH->CR |= FLASH_CR_STRT;
    } else {
        unsigned off = cs_log_offset(me->log.next_slot) + me->log.word * 8;
        uint32_t pair[2];
        memcpy(pair, me->log.pending[me->log.tail] + me->log.word * 8, 8);
        SET_BIT(FLASH->CR, FLASH_CR_PG);
        volatile uint32_t *ptr = (volatile uint32_t *)(uintptr_t)(BASE + off);
        ptr[0] = pair[0];
        __ISB();
        ptr[1] = pair[1];
    }
    me->underway = true;
    me->start = HAL_GetTick();
    return true;
}
enum Progress { WAIT, OK, FAIL };
static enum Progress poll(History *me) {
    if (FLASH->SR & (FLASH_SR_BSY1 | FLASH_SR_CFGBSY))
        return cs_elapsed(HAL_GetTick(), me->start, 100) ? FAIL : WAIT;
    bool ok = (FLASH->SR & FLASH_FLAG_ALL_ERRORS) == 0;
    CLEAR_BIT(FLASH->CR, FLASH_CR_PG | FLASH_CR_PER | FLASH_CR_PNB);
    HAL_FLASH_Lock();
    me->underway = false;
    return ok ? OK : FAIL;
}
static void receipt(uint32_t seq, uint32_t at, bool ok) {
    Receipt *r = Q_NEW(Receipt, ok ? COMMIT_OK : COMMIT_FAILED);
    r->seq = seq;
    r->elapsed = HAL_GetTick() - at;
    QACTIVE_POST(sensorAO, &r->super, NULL);
}
static void reject_pending(History *me) {
    for (unsigned i = 0; i < me->log.queued; ++i) {
        unsigned slot = (me->log.tail + i) % CS_LOG_QUEUE;
        receipt(me->sequence[slot], me->queued_at[slot], false);
    }
}
static void fault(History *me) {
    me->underway = false;
    me->log.failed = true;
    ++me->log.failures;
    if (!me->announced)
        reject_pending(me);
    if (!me->announced) {
        me->announced = true;
        reply("STORAGE_FAULT failures=%lu pending=%u\r\n", (unsigned long)me->log.failures,
              me->log.queued);
    }
}
static QState journal(History *me, QEvt const *e) {
    switch (e->sig) {
    case RECORD: {
        Delivery const *r = (Delivery const *)e;
        unsigned head = me->log.head;
        uint32_t at = HAL_GetTick();
        if (cs_log_enqueue(&me->log, &r->event, r->alarm)) {
            me->sequence[head] = r->event.seq;
            me->queued_at[head] = at;
        } else
            receipt(r->event.seq, at, false);
        break;
    }
    case COMMAND: {
        switch (((Input const *)e)->value) {
        case CS_CMD_LOG_STATUS:
            log_status(me);
            break;
        case CS_CMD_LOG_DUMP:
            me->slot = 0;
            reply("LOG DUMP BEGIN\r\n");
            break;
        case CS_CMD_LOG_ERASE:
            if (me->underway || (me->log.queued && !me->log.failed)) {
                reply("LOG ERASE ok=0 duration_us=0\r\n");
                break;
            }
            me->page = 14;
            me->erase_at = HAL_GetTick();
            if (!issue(me, true)) {
                fault(me);
                reply("LOG ERASE ok=0 duration_us=0\r\n");
                break;
            }
            return Q_TRAN(&erasing);
        default:
            break;
        }
        break;
    }
    default:
        return Q_SUPER(&QHsm_top);
    }
    return Q_HANDLED();
}
static QState available(History *me, QEvt const *e) {
    if (e->sig == STORE_STEP) {
        if (me->slot < CS_LOG_SLOTS)
            next_record(me);
        if (me->log.queued && !me->log.failed) {
            if (!issue(me, false)) {
                fault(me);
                return Q_HANDLED();
            }
            return Q_TRAN(&writing);
        }
        return Q_HANDLED();
    }
    return Q_SUPER(&journal);
}
static QState writing(History *me, QEvt const *e) {
    if (e->sig == STORE_STEP) {
        enum Progress state = poll(me);
        if (state == WAIT)
            return Q_HANDLED();
        if (state == FAIL) {
            fault(me);
            return Q_TRAN(&available);
        }
        cs_probe(8, true);
        measure_begin(5, 0);
        unsigned slot = me->log.tail;
        cs_log_step(&me->log);
        if (me->log.tail != slot)
            receipt(me->sequence[slot], me->queued_at[slot], true);
        measure_end(5);
        cs_probe(8, false);
        if (me->log.failed && !me->announced) {
            reject_pending(me);
            me->announced = true;
            reply("STORAGE_FAULT failures=%lu pending=%u\r\n", (unsigned long)me->log.failures,
                  me->log.queued);
        }
        return Q_TRAN(&available);
    }
    return Q_SUPER(&journal);
}
static QState erasing(History *me, QEvt const *e) {
    if (e->sig == RECORD) {
        ++me->log.dropped;
        receipt(((Delivery const *)e)->event.seq, HAL_GetTick(), false);
        return Q_HANDLED();
    }
    if (e->sig == STORE_STEP) {
        enum Progress state = poll(me);
        if (state == WAIT)
            return Q_HANDLED();
        if (state == OK && me->page == 14) {
            ++me->page;
            if (issue(me, true))
                return Q_HANDLED();
            state = FAIL;
        }
        bool ok = false;
        if (state == OK) {
            me->announced = false;
            ok = cs_log_clear(&me->log);
        }
        if (!ok && state == FAIL)
            fault(me);
        else if (!ok && !me->announced) {
            me->announced = true;
            reply("STORAGE_FAULT failures=%lu pending=%u\r\n", (unsigned long)me->log.failures,
                  me->log.queued);
        }
        reply("LOG ERASE ok=%u duration_us=%lu\r\n", ok,
              (unsigned long)((HAL_GetTick() - me->erase_at) * 1000U));
        log_status(me);
        return Q_TRAN(&available);
    }
    return Q_SUPER(&journal);
}
static QState initial(History *me, QEvt const *e) {
    (void)e;
    me->slot = CS_LOG_SLOTS;
    cs_log_open(&me->log, (cs_log_medium){NULL, read_medium, completed_word, completed_erase});
    QTimeEvt_armX(&me->timer, CS_MS(5), CS_MS(5));
    return Q_TRAN(&available);
}
void history_start(void) {
    QActive_ctor(historyAO, Q_STATE_CAST(&initial));
    QTimeEvt_ctorX(&history.timer, historyAO, STORE_STEP, 0);
    QActive_setAttr(historyAO, TASK_NAME_ATTR, "History");
    QActive_start(historyAO, 1, queue, Q_DIM(queue), stack, sizeof stack, NULL);
}
